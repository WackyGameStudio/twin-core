#include "TwinRelayHub.h"

#include "HAL/Event.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/ScopeLock.h"
#include "TwinBridgeModule.h"

FString FTwinRelayMessage::PayloadAsString() const
{
	const FUTF8ToTCHAR Converted(reinterpret_cast<const UTF8CHAR*>(Payload.GetData()), Payload.Num());
	return FString::ConstructFromPtrSize(Converted.Get(), Converted.Length());
}

TArray<uint8> FTwinRelayMessage::ToUtf8(const FString& Text)
{
	const FTCHARToUTF8 Utf8(*Text);
	return TArray<uint8>(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
}

FTwinRelayStream::FTwinRelayStream(FString InGatewayName)
	: GatewayName(MoveTemp(InGatewayName))
	, Event(FPlatformProcess::GetSynchEventFromPool(/*bIsManualReset*/ false))
{
}

FTwinRelayStream::~FTwinRelayStream()
{
	FPlatformProcess::ReturnSynchEventToPool(Event);
}

void FTwinRelayStream::Enqueue(FTwinRelayOutbound&& Item)
{
	Queue.Enqueue(MoveTemp(Item));
	Event->Trigger();
}

void FTwinRelayStream::Wake()
{
	Event->Trigger();
}

int32 FTwinRelayStream::WaitAndDrain(TArray<FTwinRelayOutbound>& Out, double TimeoutSeconds)
{
	if (Queue.IsEmpty())
	{
		Event->Wait(FTimespan::FromSeconds(TimeoutSeconds));
	}
	int32 Count = 0;
	FTwinRelayOutbound Item;
	while (Queue.Dequeue(Item))
	{
		Out.Add(MoveTemp(Item));
		++Count;
	}
	return Count;
}

void FTwinRelayHub::Subscribe(const TArray<FString>& TopicFilters, uint8 QoS)
{
	FScopeLock Guard(&Lock);
	TArray<FString> Added;
	for (const FString& Filter : TopicFilters)
	{
		const uint8* Existing = Subscriptions.Find(Filter);
		if (!Existing || *Existing != QoS)
		{
			Subscriptions.Add(Filter, QoS);
			Added.Add(Filter);
		}
	}
	if (Added.Num() == 0)
	{
		return;
	}
	for (const TSharedRef<FTwinRelayStream, ESPMode::ThreadSafe>& Stream : Streams)
	{
		FTwinRelayOutbound Item;
		Item.Kind = FTwinRelayOutbound::EKind::Subscribe;
		Item.TopicFilters = Added;
		Item.SubscribeQoS = QoS;
		Stream->Enqueue(MoveTemp(Item));
	}
}

void FTwinRelayHub::Publish(const FString& Topic, TArray<uint8> Payload, uint8 QoS, bool bRetain)
{
	FScopeLock Guard(&Lock);
	FTwinRelayMessage Message;
	Message.Topic = Topic;
	Message.Payload = MoveTemp(Payload);
	Message.QoS = QoS;
	Message.bRetain = bRetain;
	Message.Seq = NextSeq++;
	Message.AcceptedSeconds = FPlatformTime::Seconds();

	if (Streams.Num() == 0)
	{
		++Stats.DroppedNoGateway;
		return;
	}
	++Stats.Published;
	for (int32 Index = 0; Index < Streams.Num(); ++Index)
	{
		FTwinRelayOutbound Item;
		Item.Kind = FTwinRelayOutbound::EKind::Publish;
		// Move into the last stream, copy into the others.
		Item.Message = (Index == Streams.Num() - 1) ? MoveTemp(Message) : Message;
		Streams[Index]->Enqueue(MoveTemp(Item));
	}
}

void FTwinRelayHub::Publish(const FString& Topic, const FString& Payload, uint8 QoS, bool bRetain)
{
	Publish(Topic, FTwinRelayMessage::ToUtf8(Payload), QoS, bRetain);
}

int32 FTwinRelayHub::Drain(TArray<FTwinRelayMessage>& Out)
{
	int32 Count = 0;
	FTwinRelayMessage Message;
	while (Inbox.Dequeue(Message))
	{
		Out.Add(MoveTemp(Message));
		++Count;
	}
	return Count;
}

int32 FTwinRelayHub::GetGatewayCount() const
{
	FScopeLock Guard(&Lock);
	return Streams.Num();
}

FTwinRelayHub::FStats FTwinRelayHub::GetStats() const
{
	FScopeLock Guard(&Lock);
	return Stats;
}

TMap<FString, uint8> FTwinRelayHub::GetSubscriptions() const
{
	FScopeLock Guard(&Lock);
	return Subscriptions;
}

TSharedRef<FTwinRelayStream, ESPMode::ThreadSafe> FTwinRelayHub::OpenStream(const FString& GatewayName)
{
	TSharedRef<FTwinRelayStream, ESPMode::ThreadSafe> Stream = MakeShared<FTwinRelayStream, ESPMode::ThreadSafe>(GatewayName);

	FScopeLock Guard(&Lock);
	// Snapshot: one Subscribe item per QoS level, or one empty item, so the first envelope of every session
	// tells the gateway that a new session started.
	TMap<uint8, TArray<FString>> ByQoS;
	for (const TPair<FString, uint8>& Pair : Subscriptions)
	{
		ByQoS.FindOrAdd(Pair.Value).Add(Pair.Key);
	}
	if (ByQoS.Num() == 0)
	{
		ByQoS.Add(0);
	}
	for (TPair<uint8, TArray<FString>>& Pair : ByQoS)
	{
		FTwinRelayOutbound Item;
		Item.Kind = FTwinRelayOutbound::EKind::Subscribe;
		Item.TopicFilters = MoveTemp(Pair.Value);
		Item.SubscribeQoS = Pair.Key;
		Stream->Enqueue(MoveTemp(Item));
	}
	Streams.Add(Stream);
	++Stats.GatewaySessions;
	UE_LOG(LogTwinBridge, Display, TEXT("Relay gateway '%s' connected (%d subscriptions, %d gateways)"),
		*GatewayName, Subscriptions.Num(), Streams.Num());
	return Stream;
}

void FTwinRelayHub::CloseStream(const TSharedRef<FTwinRelayStream, ESPMode::ThreadSafe>& Stream)
{
	FScopeLock Guard(&Lock);
	Streams.Remove(Stream);
	UE_LOG(LogTwinBridge, Display, TEXT("Relay gateway '%s' disconnected (%d gateways)"), *Stream->GetGatewayName(), Streams.Num());
}

void FTwinRelayHub::PushInbound(TArray<FTwinRelayMessage>&& Messages)
{
	const double Now = FPlatformTime::Seconds();
	// One lock for the batch keeps batches from concurrent Push calls from interleaving.
	FScopeLock Guard(&Lock);
	for (FTwinRelayMessage& Message : Messages)
	{
		Message.AcceptedSeconds = Now;
		Inbox.Enqueue(MoveTemp(Message));
	}
	Stats.Received += Messages.Num();
}

void FTwinRelayHub::WakeAll()
{
	FScopeLock Guard(&Lock);
	for (const TSharedRef<FTwinRelayStream, ESPMode::ThreadSafe>& Stream : Streams)
	{
		Stream->Wake();
	}
}
