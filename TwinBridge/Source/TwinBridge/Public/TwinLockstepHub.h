#pragma once

#include "CoreMinimal.h"
#include "Containers/Queue.h"
#include "HAL/Event.h"
#include "HAL/PlatformProcess.h"

struct TWINBRIDGE_API FTwinLockstepResetArgs
{
	int32 Seed = 0;
	FString LayoutId;
	FString StyleId;
	FString TrafficLightState = TEXT("green");
	bool bHazardEnabled = false;
	double HazardStationM = 0.0;
	double StartStationM = 0.0;
	double LateralOffsetM = 0.0;
	double YawOffsetRad = 0.0;
	double DrSunPitchDeg = -50.0;
	double DrSunYawDeg = 35.0;
	double DrExposureEv = 12.5;
	double DrCamPitchDeg = 20.0;
	FString ScenarioJson;
};

struct TWINBRIDGE_API FTwinLockstepStepArgs
{
	double SpeedMps = 0.0;
	double SteerRad = 0.0;
	int32 NumSteps = 1;
	bool bCaptureCamera = false;
	bool bCaptureDepth = false;
	bool bCaptureScan = false;
};

struct TWINBRIDGE_API FTwinLockstepObservation
{
	double SimTime = 0.0;
	double X = 0.0;
	double Y = 0.0;
	double Yaw = 0.0;
	double Speed = 0.0;
	double SteerAngle = 0.0;
	double StationM = 0.0;
	double LateralOffsetM = 0.0;
	double ProgressM = 0.0;
	int32 LapCount = 0;
	bool bOffTrack = false;
	bool bRedLightViolation = false;
	bool bStopSignViolation = false;
	bool bCollision = false;
	bool bFinished = false;
	FString TrafficLightState = TEXT("green");
	int32 ImgWidth = 0;
	int32 ImgHeight = 0;
	TArray<uint8> ImgRgb;
	FString Status;
	TArray<uint8> ScanRangesF32;
	int32 ScanCount = 0;
	TArray<uint8> ImgDepthU16;
	FString MetricsJson;
};

struct TWINBRIDGE_API FTwinLockstepRequest
{
	FTwinLockstepRequest()
		: DoneEvent(FPlatformProcess::GetSynchEventFromPool(true))
	{
	}

	~FTwinLockstepRequest()
	{
		if (DoneEvent)
		{
			FPlatformProcess::ReturnSynchEventToPool(DoneEvent);
			DoneEvent = nullptr;
		}
	}

	FTwinLockstepRequest(const FTwinLockstepRequest&) = delete;
	FTwinLockstepRequest& operator=(const FTwinLockstepRequest&) = delete;

	bool bIsReset = false;
	FTwinLockstepResetArgs ResetArgs;
	FTwinLockstepStepArgs StepArgs;
	FTwinLockstepObservation Observation;
	bool bHandled = false;
	FEvent* DoneEvent = nullptr;
};

/**
 * Thread-safe bridge between gRPC Lockstep RPC threads and the UE game thread.
 * gRPC threads enqueue a request and wait on DoneEvent; the game thread drains requests in Tick()
 * and triggers DoneEvent once simulation step and optional camera readback complete.
 */
class TWINBRIDGE_API FTwinLockstepHub
{
public:
	bool EnqueueAndWait(const TSharedRef<FTwinLockstepRequest, ESPMode::ThreadSafe>& Request, double TimeoutSeconds = 10.0);
	int32 Drain(TArray<TSharedRef<FTwinLockstepRequest, ESPMode::ThreadSafe>>& Out);
	void CancelPending();

private:
	TQueue<TSharedPtr<FTwinLockstepRequest, ESPMode::ThreadSafe>, EQueueMode::Mpsc> Inbox;
};
