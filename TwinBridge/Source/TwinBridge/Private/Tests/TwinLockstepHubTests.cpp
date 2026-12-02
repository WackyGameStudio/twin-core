#include "HAL/Runnable.h"
#include "HAL/RunnableThread.h"
#include "Misc/AutomationTest.h"
#include "TwinLockstepHub.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinLockstepHubTest, "TwinCore.TwinBridge.LockstepHub.EnqueueDrainAndComplete",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinLockstepHubTest::RunTest(const FString& Parameters)
{
	FTwinLockstepHub Hub;
	TSharedRef<FTwinLockstepRequest, ESPMode::ThreadSafe> Req = MakeShared<FTwinLockstepRequest, ESPMode::ThreadSafe>();
	Req->bIsReset = false;
	Req->StepArgs.SpeedMps = 0.8;
	Req->StepArgs.SteerRad = 0.12;
	Req->StepArgs.NumSteps = 10;

	struct FResponder : public FRunnable
	{
		FTwinLockstepHub* HubPtr = nullptr;
		uint32 Run() override
		{
			TArray<TSharedRef<FTwinLockstepRequest, ESPMode::ThreadSafe>> Pending;
			for (int32 Try = 0; Try < 100 && HubPtr->Drain(Pending) == 0; ++Try)
			{
				FPlatformProcess::Sleep(0.005f);
			}
			for (const auto& Item : Pending)
			{
				Item->Observation.SimTime = 0.05;
				Item->Observation.Speed = Item->StepArgs.SpeedMps;
				Item->Observation.Status = TEXT("ok");
				Item->bHandled = true;
				Item->DoneEvent->Trigger();
			}
			return 0;
		}
	};

	FResponder Responder;
	Responder.HubPtr = &Hub;
	FRunnableThread* Thread = FRunnableThread::Create(&Responder, TEXT("LockstepTestResponder"));
	const bool bOk = Hub.EnqueueAndWait(Req, 2.0);
	Thread->WaitForCompletion();
	delete Thread;

	TestTrue(TEXT("EnqueueAndWait succeeded"), bOk);
	TestEqual(TEXT("SimTime"), Req->Observation.SimTime, 0.05, 1e-6);
	TestEqual(TEXT("Speed"), Req->Observation.Speed, 0.8, 1e-6);
	TestEqual(TEXT("Status"), Req->Observation.Status, FString(TEXT("ok")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
