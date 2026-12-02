#include "TwinLockstepHub.h"

bool FTwinLockstepHub::EnqueueAndWait(const TSharedRef<FTwinLockstepRequest, ESPMode::ThreadSafe>& Request, double TimeoutSeconds)
{
	Request->DoneEvent->Reset();
	Inbox.Enqueue(Request);
	const uint32 WaitMs = static_cast<uint32>(FMath::Max(1.0, TimeoutSeconds * 1000.0));
	return Request->DoneEvent->Wait(WaitMs) && Request->bHandled;
}

int32 FTwinLockstepHub::Drain(TArray<TSharedRef<FTwinLockstepRequest, ESPMode::ThreadSafe>>& Out)
{
	int32 Count = 0;
	TSharedPtr<FTwinLockstepRequest, ESPMode::ThreadSafe> Item;
	while (Inbox.Dequeue(Item))
	{
		if (Item.IsValid())
		{
			Out.Add(Item.ToSharedRef());
			++Count;
		}
	}
	return Count;
}

void FTwinLockstepHub::CancelPending()
{
	TSharedPtr<FTwinLockstepRequest, ESPMode::ThreadSafe> Item;
	while (Inbox.Dequeue(Item))
	{
		if (Item.IsValid())
		{
			Item->bHandled = false;
			Item->Observation.Status = TEXT("cancelled");
			Item->DoneEvent->Trigger();
		}
	}
}
