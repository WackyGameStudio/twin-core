"""Relay gateway end to end against a fake Relay server (stands in for Unreal) and a local amqtt broker.

Needs the `mqtt` extra and amqtt (installed in projects that use the relay, e.g. amr-fleet-twin).
"""

from __future__ import annotations

import asyncio
import queue
import socket
import threading
import time
from concurrent import futures

import grpc
import pytest

amqtt_broker = pytest.importorskip("amqtt.broker")
mqtt = pytest.importorskip("paho.mqtt.client")

from twin.bridge.v1 import relay_pb2, relay_pb2_grpc  # noqa: E402
from twin_common.relay import RelayGateway  # noqa: E402


def free_port() -> int:
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def wait_until(predicate, timeout: float = 10.0) -> bool:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if predicate():
            return True
        time.sleep(0.01)
    return False


class FakeRelay(relay_pb2_grpc.RelayServicer):
    """Twin side: fixed subscriptions, publishes whatever the test queues, records pushes."""

    def __init__(self, filters: list[str]) -> None:
        self.filters = filters
        self.outbound: queue.Queue[relay_pb2.RelayMessage] = queue.Queue()
        self.pushed: list[relay_pb2.RelayMessage] = []
        self.opened = threading.Event()

    def Open(self, request, context):
        for topic_filter in self.filters:
            yield relay_pb2.RelayEnvelope(subscribe=relay_pb2.RelaySubscribe(topic_filter=topic_filter, qos=1))
        self.opened.set()
        while context.is_active():
            try:
                message = self.outbound.get(timeout=0.05)
            except queue.Empty:
                continue
            yield relay_pb2.RelayEnvelope(publish=message)

    def Push(self, request_iterator, context):
        count = 0
        for message in request_iterator:
            self.pushed.append(message)
            count += 1
        return relay_pb2.RelayPushResponse(accepted=count)


@pytest.fixture
def broker_port():
    port = free_port()
    loop = asyncio.new_event_loop()
    stop = asyncio.Event()
    started = threading.Event()

    async def serve():
        broker = amqtt_broker.Broker(
            {
                "listeners": {"default": {"type": "tcp", "bind": f"127.0.0.1:{port}"}},
                "plugins": {"amqtt.plugins.authentication.AnonymousAuthPlugin": {"allow_anonymous": True}},
            }
        )
        await broker.start()
        started.set()
        await stop.wait()
        await broker.shutdown()

    thread = threading.Thread(target=loop.run_until_complete, args=(serve(),), daemon=True)
    thread.start()
    assert started.wait(10)
    yield port
    loop.call_soon_threadsafe(stop.set)
    thread.join(10)


@pytest.fixture
def fake_twin():
    relay = FakeRelay(["t/in/#"])
    server = grpc.server(futures.ThreadPoolExecutor(max_workers=4))
    relay_pb2_grpc.add_RelayServicer_to_server(relay, server)
    port = server.add_insecure_port("127.0.0.1:0")
    server.start()
    yield relay, f"127.0.0.1:{port}"
    server.stop(grace=None)


def external_client(port: int, on_message=None) -> mqtt.Client:
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=f"ext-{time.monotonic_ns()}")
    if on_message:
        client.on_message = on_message
    client.connect("127.0.0.1", port)
    client.loop_start()
    return client


def test_gateway_relays_both_ways(broker_port, fake_twin):
    relay, bridge = fake_twin

    # Retained message published before the gateway exists: delivered on subscribe with retain=1.
    seed = external_client(broker_port)
    seed.publish("t/in/retained", b"seed", qos=1, retain=True).wait_for_publish(5)

    received: list[mqtt.MQTTMessage] = []
    ext = external_client(broker_port, on_message=lambda _c, _u, m: received.append(m))
    ext.subscribe("t/out/#", qos=1)
    ext.subscribe("gw/status", qos=1)

    gateway = RelayGateway(bridge, "127.0.0.1", broker_port, name="test", status_topic="gw/status", retry_delay=0.2)
    gateway.start()
    try:
        assert relay.opened.wait(10)
        assert wait_until(lambda: "t/in/#" in gateway.stats.subscriptions)
        assert wait_until(lambda: any(m.topic == "t/in/retained" for m in relay.pushed))

        # twin -> MQTT (QoS and retain as requested, UTF-8 payload untouched)
        text = "AMR-07 도착".encode()
        relay.outbound.put(relay_pb2.RelayMessage(topic="t/out/state", payload=text, qos=1, seq=1))
        assert wait_until(lambda: any(m.topic == "t/out/state" for m in received))
        state = next(m for m in received if m.topic == "t/out/state")
        assert state.payload == text

        # MQTT -> twin, in order
        for index in range(50):
            ext.publish("t/in/orders", str(index).encode(), qos=1)
        assert wait_until(lambda: sum(m.topic == "t/in/orders" for m in relay.pushed) == 50)
        orders = [int(m.payload) for m in relay.pushed if m.topic == "t/in/orders"]
        assert orders == list(range(50))

        retained = next(m for m in relay.pushed if m.topic == "t/in/retained")
        assert retained.retain and retained.payload == b"seed"
        assert wait_until(lambda: any(m.topic == "gw/status" and m.payload == b"online" for m in received))
    finally:
        gateway.stop()
        seed.publish("t/in/retained", b"", qos=1, retain=True).wait_for_publish(5)
        for client in (seed, ext):
            client.loop_stop()
            client.disconnect()


def test_gateway_waits_for_twin(broker_port):
    """No twin yet: the gateway keeps retrying and attaches once the server appears."""
    port = free_port()
    gateway = RelayGateway(f"127.0.0.1:{port}", "127.0.0.1", broker_port, name="late", retry_delay=0.1)
    gateway.start()
    server = None
    try:
        time.sleep(0.5)
        assert not gateway.twin_connected.is_set()
        relay = FakeRelay(["t/late"])
        server = grpc.server(futures.ThreadPoolExecutor(max_workers=4))
        relay_pb2_grpc.add_RelayServicer_to_server(relay, server)
        server.add_insecure_port(f"127.0.0.1:{port}")
        server.start()
        assert wait_until(lambda: gateway.twin_connected.is_set(), timeout=10)
        assert wait_until(lambda: "t/late" in gateway.stats.subscriptions)
    finally:
        gateway.stop()
        if server:
            server.stop(grace=None)
