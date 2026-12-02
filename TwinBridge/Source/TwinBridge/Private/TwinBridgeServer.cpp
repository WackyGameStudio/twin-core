#include "TwinBridgeServer.h"

#include "TwinBridgeModule.h"
#include "TwinBridgeProtocol.h"

#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include <atomic>

THIRD_PARTY_INCLUDES_START
#include <grpcpp/grpcpp.h>
#include "twin/bridge/v1/lockstep.grpc.pb.h"
#include "twin/bridge/v1/relay.grpc.pb.h"
#include "twin/bridge/v1/sim_control.grpc.pb.h"
THIRD_PARTY_INCLUDES_END

namespace
{
	std::string ToStdString(const FString& Value)
	{
		return std::string(TCHAR_TO_UTF8(*Value));
	}

	/** SimControl service. Handlers run on gRPC threads, so they only read data captured at startup. */
	class FSimControlService final : public twin::bridge::v1::SimControl::Service
	{
	public:
		explicit FSimControlService(const FTwinBridgeInfo& Info)
			: EngineVersion(ToStdString(Info.EngineVersion))
			, ProjectName(ToStdString(Info.ProjectName))
			, TwinCoreVersion(ToStdString(Info.TwinCoreVersion))
		{
		}

		grpc::Status GetInfo(
			grpc::ServerContext* Context,
			const twin::bridge::v1::GetInfoRequest* Request,
			twin::bridge::v1::GetInfoResponse* Response) override
		{
			Response->set_protocol_version(TwinBridge::ProtocolVersion);
			Response->set_engine_version(EngineVersion);
			Response->set_project_name(ProjectName);
			Response->set_twin_core_version(TwinCoreVersion);
			// The bundled gRPC build has no exported Status::OK; a default Status is OK.
			return grpc::Status();
		}

	private:
		const std::string EngineVersion;
		const std::string ProjectName;
		const std::string TwinCoreVersion;
	};

	FString FromUtf8(const std::string& Value)
	{
		const FUTF8ToTCHAR Converted(Value.data(), static_cast<int32>(Value.size()));
		return FString::ConstructFromPtrSize(Converted.Get(), Converted.Length());
	}

	/**
	 * Relay service. Open() and Push() each hold one gRPC thread per connected gateway for the life of their
	 * stream. Neither touches game objects: everything goes through the hub's queues.
	 *
	 * Heap rule (prebuilt protobuf DLL vs. Unreal's per-module operator new/delete): strings are set with
	 * (pointer, size) so the DLL allocates and later frees them; messages are created and destroyed here.
	 */
	class FRelayService final : public twin::bridge::v1::Relay::Service
	{
	public:
		explicit FRelayService(TSharedRef<FTwinRelayHub, ESPMode::ThreadSafe> InHub)
			: Hub(MoveTemp(InHub))
		{
		}

		void BeginShutdown()
		{
			bStopping.store(true);
			Hub->WakeAll();
		}

		grpc::Status Open(
			grpc::ServerContext* Context,
			const twin::bridge::v1::RelayOpenRequest* Request,
			grpc::ServerWriter<twin::bridge::v1::RelayEnvelope>* Writer) override
		{
			const TSharedRef<FTwinRelayStream, ESPMode::ThreadSafe> Stream = Hub->OpenStream(FromUtf8(Request->gateway_name()));
			TArray<FTwinRelayOutbound> Items;
			// std::vector, not TArray: TArray relocates elements bitwise, protobuf messages need real moves.
			std::vector<twin::bridge::v1::RelayEnvelope> Envelopes;
			bool bWriterOk = true;
			while (bWriterOk && !bStopping.load() && !Context->IsCancelled())
			{
				Items.Reset();
				Envelopes.clear();
				Stream->WaitAndDrain(Items, 0.05);
				for (const FTwinRelayOutbound& Item : Items)
				{
					if (Item.Kind == FTwinRelayOutbound::EKind::Publish)
					{
						twin::bridge::v1::RelayMessage* Message = Envelopes.emplace_back().mutable_publish();
						const FTCHARToUTF8 Topic(*Item.Message.Topic);
						Message->set_topic(Topic.Get(), Topic.Length());
						Message->set_payload(reinterpret_cast<const char*>(Item.Message.Payload.GetData()), Item.Message.Payload.Num());
						Message->set_qos(Item.Message.QoS);
						Message->set_retain(Item.Message.bRetain);
						Message->set_seq(Item.Message.Seq);
					}
					else
					{
						// One envelope per filter (no repeated fields, see relay.proto). An empty item still sends one
						// envelope so the gateway sees the session start.
						const TArray<FString> Filters = Item.TopicFilters.Num() > 0 ? Item.TopicFilters : TArray<FString>{FString()};
						for (const FString& Filter : Filters)
						{
							twin::bridge::v1::RelaySubscribe* Subscribe = Envelopes.emplace_back().mutable_subscribe();
							const FTCHARToUTF8 Utf8(*Filter);
							Subscribe->set_topic_filter(Utf8.Get(), Utf8.Length());
							Subscribe->set_qos(Item.SubscribeQoS);
						}
					}
				}
				// Plain writes: with buffer_hint the bundled gRPC held the batch until the stream ended (11/18).
				for (size_t Index = 0; Index < Envelopes.size() && bWriterOk; ++Index)
				{
					bWriterOk = Writer->Write(Envelopes[Index]);
				}
			}
			Hub->CloseStream(Stream);
			return grpc::Status();
		}

		grpc::Status Push(
			grpc::ServerContext* Context,
			grpc::ServerReader<twin::bridge::v1::RelayMessage>* Reader,
			twin::bridge::v1::RelayPushResponse* Response) override
		{
			uint64 Accepted = 0;
			twin::bridge::v1::RelayMessage In;
			while (!bStopping.load() && Reader->Read(&In))
			{
				TArray<FTwinRelayMessage> One;
				FTwinRelayMessage& Message = One.AddDefaulted_GetRef();
				Message.Topic = FromUtf8(In.topic());
				Message.Payload.Append(reinterpret_cast<const uint8*>(In.payload().data()), static_cast<int32>(In.payload().size()));
				Message.QoS = static_cast<uint8>(FMath::Min<uint32>(In.qos(), 2));
				Message.bRetain = In.retain();
				Message.Seq = In.seq();
				Hub->PushInbound(MoveTemp(One));
				++Accepted;
			}
			Response->set_accepted(Accepted);
			return grpc::Status();
		}

	private:
		TSharedRef<FTwinRelayHub, ESPMode::ThreadSafe> Hub;
		std::atomic<bool> bStopping{false};
	};

	void WriteObservation(const FTwinLockstepObservation& Src, twin::bridge::v1::LockstepObservation* Dst)
	{
		Dst->set_sim_time(Src.SimTime);
		Dst->set_x(Src.X);
		Dst->set_y(Src.Y);
		Dst->set_yaw(Src.Yaw);
		Dst->set_speed(Src.Speed);
		Dst->set_steer_angle(Src.SteerAngle);
		Dst->set_station_m(Src.StationM);
		Dst->set_lateral_offset_m(Src.LateralOffsetM);
		Dst->set_progress_m(Src.ProgressM);
		Dst->set_lap_count(Src.LapCount);
		Dst->set_off_track(Src.bOffTrack);
		Dst->set_red_light_violation(Src.bRedLightViolation);
		Dst->set_stop_sign_violation(Src.bStopSignViolation);
		Dst->set_collision(Src.bCollision);
		Dst->set_finished(Src.bFinished);
		const FTCHARToUTF8 LightUtf8(*Src.TrafficLightState);
		Dst->set_traffic_light_state(LightUtf8.Get(), LightUtf8.Length());
		Dst->set_img_width(Src.ImgWidth);
		Dst->set_img_height(Src.ImgHeight);
		if (Src.ImgRgb.Num() > 0)
		{
			Dst->set_img_rgb(reinterpret_cast<const char*>(Src.ImgRgb.GetData()), Src.ImgRgb.Num());
		}
		const FTCHARToUTF8 StatusUtf8(*Src.Status);
		Dst->set_status(StatusUtf8.Get(), StatusUtf8.Length());
		Dst->set_scan_count(Src.ScanCount);
		if (Src.ScanRangesF32.Num() > 0)
		{
			Dst->set_scan_ranges_f32(reinterpret_cast<const char*>(Src.ScanRangesF32.GetData()), Src.ScanRangesF32.Num());
		}
		if (Src.ImgDepthU16.Num() > 0)
		{
			Dst->set_img_depth_u16(reinterpret_cast<const char*>(Src.ImgDepthU16.GetData()), Src.ImgDepthU16.Num());
		}
		if (!Src.MetricsJson.IsEmpty())
		{
			const FTCHARToUTF8 MetricsUtf8(*Src.MetricsJson);
			Dst->set_metrics_json(MetricsUtf8.Get(), MetricsUtf8.Length());
		}
	}

	class FLockstepService final : public twin::bridge::v1::Lockstep::Service
	{
	public:
		explicit FLockstepService(TSharedRef<FTwinLockstepHub, ESPMode::ThreadSafe> InHub)
			: Hub(MoveTemp(InHub))
		{
		}

		grpc::Status ResetEpisode(
			grpc::ServerContext* Context,
			const twin::bridge::v1::LockstepResetRequest* Request,
			twin::bridge::v1::LockstepObservation* Response) override
		{
			const TSharedRef<FTwinLockstepRequest, ESPMode::ThreadSafe> Req = MakeShared<FTwinLockstepRequest, ESPMode::ThreadSafe>();
			Req->bIsReset = true;
			Req->ResetArgs.Seed = Request->seed();
			Req->ResetArgs.LayoutId = FromUtf8(Request->layout_id());
			Req->ResetArgs.StyleId = FromUtf8(Request->style_id());
			Req->ResetArgs.TrafficLightState = FromUtf8(Request->traffic_light_state());
			Req->ResetArgs.bHazardEnabled = Request->hazard_enabled();
			Req->ResetArgs.HazardStationM = Request->hazard_s();
			Req->ResetArgs.StartStationM = Request->start_s();
			Req->ResetArgs.LateralOffsetM = Request->lateral_offset_m();
			Req->ResetArgs.YawOffsetRad = Request->yaw_offset_rad();
			Req->ResetArgs.DrSunPitchDeg = Request->dr_sun_pitch_deg();
			Req->ResetArgs.DrSunYawDeg = Request->dr_sun_yaw_deg();
			Req->ResetArgs.DrExposureEv = Request->dr_exposure_ev();
			Req->ResetArgs.DrCamPitchDeg = Request->dr_cam_pitch_deg();
			Req->ResetArgs.ScenarioJson = FromUtf8(Request->scenario_json());

			if (!Hub->EnqueueAndWait(Req, 10.0))
			{
				Response->set_status("timeout", 7);
				return grpc::Status(grpc::StatusCode::DEADLINE_EXCEEDED, "Game thread did not handle ResetEpisode");
			}
			WriteObservation(Req->Observation, Response);
			return grpc::Status();
		}

		grpc::Status StepAndObserve(
			grpc::ServerContext* Context,
			const twin::bridge::v1::LockstepStepRequest* Request,
			twin::bridge::v1::LockstepObservation* Response) override
		{
			const TSharedRef<FTwinLockstepRequest, ESPMode::ThreadSafe> Req = MakeShared<FTwinLockstepRequest, ESPMode::ThreadSafe>();
			Req->bIsReset = false;
			Req->StepArgs.SpeedMps = Request->speed_mps();
			Req->StepArgs.SteerRad = Request->steer_rad();
			Req->StepArgs.NumSteps = FMath::Max(1, Request->num_steps());
			Req->StepArgs.bCaptureCamera = Request->capture_camera();
			Req->StepArgs.bCaptureDepth = Request->capture_depth();
			Req->StepArgs.bCaptureScan = Request->capture_scan();

			if (!Hub->EnqueueAndWait(Req, 10.0))
			{
				Response->set_status("timeout", 7);
				return grpc::Status(grpc::StatusCode::DEADLINE_EXCEEDED, "Game thread did not handle StepAndObserve");
			}
			WriteObservation(Req->Observation, Response);
			return grpc::Status();
		}

	private:
		TSharedRef<FTwinLockstepHub, ESPMode::ThreadSafe> Hub;
	};
}

struct FTwinBridgeServer::FImpl
{
	std::unique_ptr<FSimControlService> SimControl;
	std::unique_ptr<FRelayService> Relay;
	std::unique_ptr<FLockstepService> Lockstep;
	std::unique_ptr<grpc::Server> Server;
};

FTwinBridgeServer::FTwinBridgeServer()
	: Relay(MakeShared<FTwinRelayHub, ESPMode::ThreadSafe>())
	, Lockstep(MakeShared<FTwinLockstepHub, ESPMode::ThreadSafe>())
{
}

FTwinBridgeServer::~FTwinBridgeServer()
{
	Stop();
}

bool FTwinBridgeServer::Start(const FString& Address, int32 Port, const FTwinBridgeInfo& Info)
{
	Stop();

	TUniquePtr<FImpl> NewImpl = MakeUnique<FImpl>();
	NewImpl->SimControl = std::make_unique<FSimControlService>(Info);
	NewImpl->Relay = std::make_unique<FRelayService>(Relay);
	NewImpl->Lockstep = std::make_unique<FLockstepService>(Lockstep);

	const std::string Endpoint = ToStdString(FString::Printf(TEXT("%s:%d"), *Address, Port));
	int SelectedPort = 0;

	grpc::ServerBuilder Builder;
	Builder.AddListeningPort(Endpoint, grpc::InsecureServerCredentials(), &SelectedPort);
	Builder.RegisterService(NewImpl->SimControl.get());
	Builder.RegisterService(NewImpl->Relay.get());
	Builder.RegisterService(NewImpl->Lockstep.get());
	NewImpl->Server = Builder.BuildAndStart();

	if (!NewImpl->Server || SelectedPort == 0)
	{
		UE_LOG(LogTwinBridge, Error, TEXT("Twin Bridge gRPC server failed to listen on %s:%d"), *Address, Port);
		return false;
	}

	Impl = MoveTemp(NewImpl);
	BoundPort = SelectedPort;
	UE_LOG(LogTwinBridge, Display, TEXT("Twin Bridge gRPC server listening on %s:%d (protocol v%u)"),
		*Address, BoundPort, TwinBridge::ProtocolVersion);
	return true;
}

void FTwinBridgeServer::Stop()
{
	if (Impl && Impl->Server)
	{
		// Long-lived Relay.Open streams leave their loop first, so Shutdown does not wait for the deadline.
		Impl->Relay->BeginShutdown();
		Lockstep->CancelPending();
		Impl->Server->Shutdown(std::chrono::system_clock::now() + std::chrono::milliseconds(500));
		Impl->Server->Wait();
		UE_LOG(LogTwinBridge, Display, TEXT("Twin Bridge gRPC server stopped"));
	}
	Impl.Reset();
	BoundPort = 0;
}
