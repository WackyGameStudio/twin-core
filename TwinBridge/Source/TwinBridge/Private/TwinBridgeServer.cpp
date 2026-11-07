#include "TwinBridgeServer.h"

#include "TwinBridgeModule.h"
#include "TwinBridgeProtocol.h"

#include <chrono>
#include <memory>
#include <string>

THIRD_PARTY_INCLUDES_START
#include <grpcpp/grpcpp.h>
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
}

struct FTwinBridgeServer::FImpl
{
	std::unique_ptr<FSimControlService> SimControl;
	std::unique_ptr<grpc::Server> Server;
};

FTwinBridgeServer::FTwinBridgeServer() = default;

FTwinBridgeServer::~FTwinBridgeServer()
{
	Stop();
}

bool FTwinBridgeServer::Start(const FString& Address, int32 Port, const FTwinBridgeInfo& Info)
{
	Stop();

	TUniquePtr<FImpl> NewImpl = MakeUnique<FImpl>();
	NewImpl->SimControl = std::make_unique<FSimControlService>(Info);

	const std::string Endpoint = ToStdString(FString::Printf(TEXT("%s:%d"), *Address, Port));
	int SelectedPort = 0;

	grpc::ServerBuilder Builder;
	Builder.AddListeningPort(Endpoint, grpc::InsecureServerCredentials(), &SelectedPort);
	Builder.RegisterService(NewImpl->SimControl.get());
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
		Impl->Server->Shutdown(std::chrono::system_clock::now() + std::chrono::milliseconds(500));
		Impl->Server->Wait();
		UE_LOG(LogTwinBridge, Display, TEXT("Twin Bridge gRPC server stopped"));
	}
	Impl.Reset();
	BoundPort = 0;
}
