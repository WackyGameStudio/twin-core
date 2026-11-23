"""Relay gateway: connects the twin's Relay service (Twin Bridge gRPC) to an MQTT broker.

    twin (UE, Relay service) <--gRPC--> RelayGateway <--MQTT (paho)--> broker <--> other systems

- The twin owns the subscription list. The gateway mirrors it on the broker and pushes every matching MQTT
  message to the twin (in order, batched).
- Everything the twin publishes is forwarded to the broker with the QoS / retain it asked for.
- MQTT -> twin uses one long-lived client stream (Relay.Push); messages that arrive while no twin session is
  open are dropped (counted in stats.push_failed).
- Either side may come and go: MQTT reconnects inside paho, the twin stream is reopened after `retry_delay`.
  A reopened stream starts from the twin's current subscription set.
- The relay is a live link, not a store: messages that cannot be delivered while a side is down are dropped
  and counted. Delivery guarantees belong to the application protocol (ids, acks, retries).

Usage:
    python -m twin_common.relay --bridge 127.0.0.1:50051 --mqtt 127.0.0.1:1883 --name amr \
        --status-topic amrtwin/v1/gateway/status

Requires the `mqtt` extra (paho-mqtt).
"""

from __future__ import annotations

import argparse
import logging
import queue
import threading
import time
from dataclasses import dataclass, field

import grpc

from twin.bridge.v1 import relay_pb2, relay_pb2_grpc
from twin_common.bridge import DEFAULT_ADDRESS

try:
    import paho.mqtt.client as mqtt
except ImportError as error:  # pragma: no cover - exercised only without the extra
    raise ImportError("twin_common.relay needs paho-mqtt: install twin-common[mqtt]") from error

log = logging.getLogger("twin_common.relay")


@dataclass
class GatewayStats:
    to_mqtt: int = 0
    to_twin: int = 0
    push_failed: int = 0
    twin_sessions: int = 0
    mqtt_connects: int = 0
    subscriptions: dict[str, int] = field(default_factory=dict)


class RelayGateway:
    def __init__(
        self,
        bridge_address: str = DEFAULT_ADDRESS,
        mqtt_host: str = "127.0.0.1",
        mqtt_port: int = 1883,
        name: str = "relay",
        status_topic: str | None = None,
        client_id: str | None = None,
        retry_delay: float = 1.0,
    ) -> None:
        self.name = name
        self.retry_delay = retry_delay
        self.status_topic = status_topic
        self.stats = GatewayStats()

        self._bridge_address = bridge_address
        self._mqtt_host = mqtt_host
        self._mqtt_port = mqtt_port
        self._stop = threading.Event()
        self._lock = threading.Lock()
        self._filters: dict[str, int] = {}
        self._inbound: queue.Queue[relay_pb2.RelayMessage] = queue.Queue()
        self._seq = 0
        self._call = None
        self._threads: list[threading.Thread] = []
        self.mqtt_connected = threading.Event()
        self.twin_connected = threading.Event()

        # Short reconnect backoff: the twin is restarted often during development, and gRPC's default backoff
        # grows to tens of seconds while it is down.
        self._channel = grpc.insecure_channel(
            bridge_address,
            options=[
                ("grpc.initial_reconnect_backoff_ms", 200),
                ("grpc.min_reconnect_backoff_ms", 200),
                ("grpc.max_reconnect_backoff_ms", 1000),
            ],
        )
        self._stub = relay_pb2_grpc.RelayStub(self._channel)

        self._mqtt = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=client_id or f"twin-relay-{name}")
        self._mqtt.on_connect = self._on_connect
        self._mqtt.on_disconnect = self._on_disconnect
        self._mqtt.on_message = self._on_message
        self._mqtt.reconnect_delay_set(min_delay=1, max_delay=5)
        if status_topic:
            self._mqtt.will_set(status_topic, b"offline", qos=1, retain=True)

    # ------------------------------------------------------------------ lifecycle
    def start(self) -> None:
        self._mqtt.connect_async(self._mqtt_host, self._mqtt_port)
        self._mqtt.loop_start()
        for target, label in ((self._stream_loop, "stream"), (self._push_loop, "push")):
            thread = threading.Thread(target=target, name=f"relay-{self.name}-{label}", daemon=True)
            thread.start()
            self._threads.append(thread)

    def stop(self, timeout: float = 3.0) -> None:
        self._stop.set()
        call = self._call
        if call is not None:
            call.cancel()
        for thread in self._threads:
            thread.join(timeout)
        if self.status_topic and self.mqtt_connected.is_set():
            self._mqtt.publish(self.status_topic, b"offline", qos=1, retain=True).wait_for_publish(timeout)
        self._mqtt.disconnect()
        self._mqtt.loop_stop()
        self._channel.close()

    def __enter__(self) -> RelayGateway:
        self.start()
        return self

    def __exit__(self, *exc_info: object) -> None:
        self.stop()

    # ------------------------------------------------------------------ MQTT side (paho network thread)
    def _on_connect(self, client: mqtt.Client, _userdata, _flags, reason_code, _properties) -> None:
        if reason_code.is_failure:
            log.warning("MQTT connect refused: %s", reason_code)
            return
        self.stats.mqtt_connects += 1
        with self._lock:
            filters = list(self._filters.items())
        for topic_filter, qos in filters:
            client.subscribe(topic_filter, qos)
        if self.status_topic:
            client.publish(self.status_topic, b"online", qos=1, retain=True)
        self.mqtt_connected.set()
        log.info("MQTT connected to %s:%d (%d subscriptions)", self._mqtt_host, self._mqtt_port, len(filters))

    def _on_disconnect(self, _client, _userdata, _flags, reason_code, _properties) -> None:
        self.mqtt_connected.clear()
        if not self._stop.is_set():
            log.warning("MQTT disconnected: %s", reason_code)

    def _on_message(self, _client, _userdata, message: mqtt.MQTTMessage) -> None:
        if not self.twin_connected.is_set():
            self.stats.push_failed += 1
            return
        self._seq += 1  # single paho network thread: no lock needed
        self._inbound.put(
            relay_pb2.RelayMessage(
                topic=message.topic,
                payload=message.payload,
                qos=message.qos,
                retain=bool(message.retain),
                seq=self._seq,
            )
        )

    # ------------------------------------------------------------------ twin -> MQTT
    def _stream_loop(self) -> None:
        announced_down = False
        while not self._stop.is_set():
            try:
                self._call = self._stub.Open(relay_pb2.RelayOpenRequest(gateway_name=self.name))
                first = True
                for envelope in self._call:
                    if first:
                        first = False
                        announced_down = False
                        self._begin_session()
                    self._handle_envelope(envelope)
            except grpc.RpcError as error:
                if self._stop.is_set():
                    break
                if not announced_down:
                    log.warning("twin relay stream unavailable (%s), retrying every %.1f s", error.code().name, self.retry_delay)
                    announced_down = True
            finally:
                self._call = None
                self.twin_connected.clear()
            self._stop.wait(self.retry_delay)

    def _begin_session(self) -> None:
        """New twin session: forget the previous subscription set (the twin resends its current one)."""
        with self._lock:
            old = list(self._filters)
            self._filters.clear()
        for topic_filter in old:
            self._mqtt.unsubscribe(topic_filter)
        self.stats.twin_sessions += 1
        self.twin_connected.set()
        log.info("twin relay stream open (session %d)", self.stats.twin_sessions)

    def _handle_envelope(self, envelope: relay_pb2.RelayEnvelope) -> None:
        kind = envelope.WhichOneof("kind")
        if kind == "publish":
            message = envelope.publish
            self._mqtt.publish(message.topic, message.payload, qos=min(message.qos, 2), retain=message.retain)
            self.stats.to_mqtt += 1
        elif kind == "subscribe":
            topic_filter = envelope.subscribe.topic_filter
            if not topic_filter:
                return  # empty snapshot: marks the session start only
            qos = min(envelope.subscribe.qos, 2)
            with self._lock:
                self._filters[topic_filter] = qos
                self.stats.subscriptions = dict(self._filters)
            self._mqtt.subscribe(topic_filter, qos)
            log.info("subscribed %s (qos %d)", topic_filter, qos)
        # Unknown kinds are ignored (newer twin).

    # ------------------------------------------------------------------ MQTT -> twin
    def _push_loop(self) -> None:
        """Keeps one Relay.Push stream open while a twin session exists."""
        while not self._stop.is_set():
            if not self.twin_connected.wait(0.1):
                continue
            try:
                self._stub.Push(self._outgoing())
            except grpc.RpcError as error:
                if not self._stop.is_set():
                    log.warning("twin push stream ended (%s)", error.code().name)
            self._stop.wait(self.retry_delay if not self._stop.is_set() else 0)

    def _outgoing(self):
        while not self._stop.is_set() and self.twin_connected.is_set():
            try:
                message = self._inbound.get(timeout=0.1)
            except queue.Empty:
                continue
            self.stats.to_twin += 1
            yield message


def main() -> None:
    parser = argparse.ArgumentParser(description="Relay gateway between Twin Bridge (gRPC) and an MQTT broker")
    parser.add_argument("--bridge", default=DEFAULT_ADDRESS, help="Twin Bridge address (host:port)")
    parser.add_argument("--mqtt", default="127.0.0.1:1883", help="MQTT broker (host:port)")
    parser.add_argument("--name", default="relay", help="gateway name (also MQTT client id suffix)")
    parser.add_argument("--status-topic", default=None, help="retained online/offline topic (LWT)")
    parser.add_argument("--stats-interval", type=float, default=10.0, help="seconds between stats lines (0 = off)")
    parser.add_argument("-v", "--verbose", action="store_true")
    args = parser.parse_args()

    logging.basicConfig(level=logging.DEBUG if args.verbose else logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    host, _, port = args.mqtt.rpartition(":")
    gateway = RelayGateway(args.bridge, host or "127.0.0.1", int(port or 1883), args.name, args.status_topic)
    gateway.start()
    print(f"READY relay gateway '{args.name}' bridge={args.bridge} mqtt={args.mqtt}", flush=True)
    last = None
    try:
        while True:
            time.sleep(args.stats_interval or 3600)
            snapshot = (gateway.stats.to_mqtt, gateway.stats.to_twin, gateway.stats.push_failed)
            if args.stats_interval and snapshot != last:
                log.info("stats to_mqtt=%d to_twin=%d push_failed=%d sessions=%d", *snapshot, gateway.stats.twin_sessions)
                last = snapshot
    except KeyboardInterrupt:
        pass
    finally:
        gateway.stop()


if __name__ == "__main__":
    main()
