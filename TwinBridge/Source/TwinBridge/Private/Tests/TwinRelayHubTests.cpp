#include "Misc/AutomationTest.h"
#include "TwinRelayHub.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	TArray<FTwinRelayOutbound> DrainNow(FTwinRelayStream& Stream)
	{
		TArray<FTwinRelayOutbound> Items;
		Stream.WaitAndDrain(Items, 0.0);
		return Items;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinRelayHubStreamsTest, "TwinCore.TwinBridge.Relay.SubscriptionsAndFanOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinRelayHubStreamsTest::RunTest(const FString& Parameters)
{
	FTwinRelayHub Hub;

	Hub.Publish(TEXT("a/state"), TEXT("lost"));
	TestEqual(TEXT("publish without gateway is dropped"), static_cast<int64>(Hub.GetStats().DroppedNoGateway), int64(1));

	Hub.Subscribe({TEXT("a/orders/#"), TEXT("a/plc/+/reply")}, 1);
	Hub.Subscribe({TEXT("a/orders/#")}, 1); // duplicate: no change

	// A new stream starts with the full subscription set.
	const TSharedRef<FTwinRelayStream, ESPMode::ThreadSafe> First = Hub.OpenStream(TEXT("first"));
	TArray<FTwinRelayOutbound> Items = DrainNow(*First);
	if (TestEqual(TEXT("snapshot items"), Items.Num(), 1))
	{
		TestTrue(TEXT("snapshot is a subscribe"), Items[0].Kind == FTwinRelayOutbound::EKind::Subscribe);
		TestEqual(TEXT("snapshot filters"), Items[0].TopicFilters.Num(), 2);
		TestEqual(TEXT("snapshot qos"), static_cast<int32>(Items[0].SubscribeQoS), 1);
	}

	// Later subscriptions reach open streams incrementally.
	Hub.Subscribe({TEXT("a/time")}, 0);
	Items = DrainNow(*First);
	if (TestEqual(TEXT("incremental items"), Items.Num(), 1))
	{
		TestTrue(TEXT("incremental filter"), Items[0].TopicFilters.Num() == 1 && Items[0].TopicFilters[0] == TEXT("a/time"));
	}

	// Fan-out to every gateway, increasing sequence numbers, UTF-8 payload.
	const TSharedRef<FTwinRelayStream, ESPMode::ThreadSafe> Second = Hub.OpenStream(TEXT("second"));
	DrainNow(*Second);
	const FString Text = TEXT("AMR-07 \uB3C4\uCC29"); // Hangul, escaped
	Hub.Publish(TEXT("a/state"), Text, 1, false);
	Hub.Publish(TEXT("a/state"), TEXT("next"));
	for (const TSharedRef<FTwinRelayStream, ESPMode::ThreadSafe>& Stream : {First, Second})
	{
		Items = DrainNow(*Stream);
		if (TestEqual(TEXT("published items per gateway"), Items.Num(), 2))
		{
			TestEqual(TEXT("payload round trip"), Items[0].Message.PayloadAsString(), Text);
			TestEqual(TEXT("qos kept"), static_cast<int32>(Items[0].Message.QoS), 1);
			TestTrue(TEXT("sequence increases"), Items[1].Message.Seq > Items[0].Message.Seq);
		}
	}
	TestEqual(TEXT("published count"), static_cast<int64>(Hub.GetStats().Published), int64(2));

	Hub.CloseStream(First);
	Hub.CloseStream(Second);
	TestEqual(TEXT("no gateways after close"), Hub.GetGatewayCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinRelayHubInboundTest, "TwinCore.TwinBridge.Relay.InboundOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinRelayHubInboundTest::RunTest(const FString& Parameters)
{
	FTwinRelayHub Hub;
	TArray<FTwinRelayMessage> Batch;
	for (int32 Index = 0; Index < 5; ++Index)
	{
		FTwinRelayMessage& Message = Batch.AddDefaulted_GetRef();
		Message.Topic = TEXT("a/orders/submit");
		Message.Payload = FTwinRelayMessage::ToUtf8(FString::FromInt(Index));
		Message.Seq = Index + 1;
		Message.bRetain = Index == 0;
	}
	Hub.PushInbound(MoveTemp(Batch));

	TArray<FTwinRelayMessage> Out;
	TestEqual(TEXT("drained"), Hub.Drain(Out), 5);
	for (int32 Index = 0; Index < Out.Num(); ++Index)
	{
		TestEqual(TEXT("arrival order"), Out[Index].PayloadAsString(), FString::FromInt(Index));
		TestTrue(TEXT("accepted time set"), Out[Index].AcceptedSeconds > 0.0);
	}
	TestTrue(TEXT("retain flag kept"), Out.Num() > 0 && Out[0].bRetain);
	TestEqual(TEXT("received count"), static_cast<int64>(Hub.GetStats().Received), int64(5));
	TestEqual(TEXT("queue empty afterwards"), Hub.Drain(Out), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
