#pragma once

#include "CoreMinimal.h"
#include "Containers/Queue.h"
#include "HAL/CriticalSection.h"

class FEvent;

/** One relayed message (either direction). Payload bytes are opaque; text payloads are UTF-8. */
struct TWINBRIDGE_API FTwinRelayMessage
{
	FString Topic;
	TArray<uint8> Payload;
	/** Delivery hint for the external bus (MQTT QoS 0/1/2). */
	uint8 QoS = 0;
	bool bRetain = false;
	/** Sender-assigned sequence number. Outbound: assigned by the hub. Inbound: as sent by the gateway. */
	uint64 Seq = 0;
	/** FPlatformTime::Seconds() when the hub accepted the message. */
	double AcceptedSeconds = 0.0;

	FString PayloadAsString() const;
	static TArray<uint8> ToUtf8(const FString& Text);
};

/** One item on a gateway's outbound stream. */
struct TWINBRIDGE_API FTwinRelayOutbound
{
	enum class EKind : uint8
	{
		Publish,
		Subscribe
	};

	EKind Kind = EKind::Publish;
	FTwinRelayMessage Message;     // Publish
	TArray<FString> TopicFilters;  // Subscribe
	uint8 SubscribeQoS = 0;        // Subscribe
};

/** Outbound queue of one connected gateway. Filled by the hub, emptied by that gateway's stream handler. */
class TWINBRIDGE_API FTwinRelayStream
{
public:
	explicit FTwinRelayStream(FString InGatewayName);
	~FTwinRelayStream();

	FTwinRelayStream(const FTwinRelayStream&) = delete;
	FTwinRelayStream& operator=(const FTwinRelayStream&) = delete;

	const FString& GetGatewayName() const { return GatewayName; }

	void Enqueue(FTwinRelayOutbound&& Item);
	/** Wakes a handler blocked in WaitAndDrain (shutdown). */
	void Wake();
	/** Waits up to TimeoutSeconds for items, then moves everything queued into Out (appends). */
	int32 WaitAndDrain(TArray<FTwinRelayOutbound>& Out, double TimeoutSeconds);

private:
	FString GatewayName;
	TQueue<FTwinRelayOutbound, EQueueMode::Mpsc> Queue;
	FEvent* Event = nullptr;
};

/**
 * Message relay between twin code and external gateways connected over Twin Bridge (Relay service).
 *
 * Twin side (any thread; fleet logic calls it from the game thread):
 *   Subscribe() registers topic filters the twin wants delivered, Publish() sends a message to every connected
 *   gateway, Drain() returns messages the gateways pushed in, in arrival order.
 * Server side (gRPC threads): OpenStream / CloseStream / PushInbound.
 *
 * Publishing while no gateway is connected drops the message (counted in FStats::DroppedNoGateway): the relay is
 * a live link, not a store. Reliability belongs to the application protocol (ids, acks, retries).
 */
class TWINBRIDGE_API FTwinRelayHub
{
public:
	struct FStats
	{
		uint64 Published = 0;
		uint64 DroppedNoGateway = 0;
		uint64 Received = 0;
		uint64 GatewaySessions = 0;
	};

	// ---- twin side
	void Subscribe(const TArray<FString>& TopicFilters, uint8 QoS = 0);
	void Publish(const FString& Topic, TArray<uint8> Payload, uint8 QoS = 0, bool bRetain = false);
	void Publish(const FString& Topic, const FString& Payload, uint8 QoS = 0, bool bRetain = false);
	int32 Drain(TArray<FTwinRelayMessage>& Out);
	int32 GetGatewayCount() const;
	FStats GetStats() const;
	TMap<FString, uint8> GetSubscriptions() const;

	// ---- server side
	/** Registers a gateway stream and queues the current subscription set on it (at least one, possibly empty, item). */
	TSharedRef<FTwinRelayStream, ESPMode::ThreadSafe> OpenStream(const FString& GatewayName);
	void CloseStream(const TSharedRef<FTwinRelayStream, ESPMode::ThreadSafe>& Stream);
	void PushInbound(TArray<FTwinRelayMessage>&& Messages);
	void WakeAll();

private:
	mutable FCriticalSection Lock;
	TArray<TSharedRef<FTwinRelayStream, ESPMode::ThreadSafe>> Streams;
	TMap<FString, uint8> Subscriptions;
	uint64 NextSeq = 1;
	FStats Stats;
	TQueue<FTwinRelayMessage, EQueueMode::Mpsc> Inbox;
};
