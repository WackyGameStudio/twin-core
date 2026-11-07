"""Python client for the Twin Bridge gRPC server hosted by Unreal Engine (TwinBridge plugin)."""

from __future__ import annotations

from dataclasses import dataclass

import grpc

from twin.bridge.v1 import sim_control_pb2, sim_control_pb2_grpc

# Must match TwinBridge::ProtocolVersion in TwinBridge/Source/TwinBridge/Public/TwinBridgeProtocol.h.
PROTOCOL_VERSION = 1
DEFAULT_ADDRESS = "127.0.0.1:50051"


class ProtocolMismatchError(RuntimeError):
    """The server speaks a different Twin Bridge protocol version."""


@dataclass(frozen=True)
class BridgeInfo:
    protocol_version: int
    engine_version: str
    project_name: str
    twin_core_version: str


class TwinBridgeClient:
    """Thin wrapper over the generated stubs. Use as a context manager to close the channel."""

    def __init__(self, address: str = DEFAULT_ADDRESS, timeout: float = 5.0) -> None:
        self._channel = grpc.insecure_channel(address)
        self._sim_control = sim_control_pb2_grpc.SimControlStub(self._channel)
        self._timeout = timeout

    def wait_until_ready(self, timeout: float) -> None:
        """Block until the channel connects, or raise grpc.FutureTimeoutError."""
        grpc.channel_ready_future(self._channel).result(timeout=timeout)

    def get_info(self) -> BridgeInfo:
        response = self._sim_control.GetInfo(sim_control_pb2.GetInfoRequest(), timeout=self._timeout)
        return BridgeInfo(
            protocol_version=response.protocol_version,
            engine_version=response.engine_version,
            project_name=response.project_name,
            twin_core_version=response.twin_core_version,
        )

    def handshake(self) -> BridgeInfo:
        """GetInfo plus a protocol version check."""
        info = self.get_info()
        if info.protocol_version != PROTOCOL_VERSION:
            raise ProtocolMismatchError(
                f"server protocol v{info.protocol_version}, client protocol v{PROTOCOL_VERSION}"
            )
        return info

    def close(self) -> None:
        self._channel.close()

    def __enter__(self) -> TwinBridgeClient:
        return self

    def __exit__(self, *exc_info: object) -> None:
        self.close()
