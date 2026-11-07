"""Twin Bridge client tests against an in-process fake server (no Unreal needed)."""

import re
from concurrent import futures
from pathlib import Path

import grpc
import pytest

from twin.bridge.v1 import sim_control_pb2, sim_control_pb2_grpc
from twin_common.bridge import PROTOCOL_VERSION, ProtocolMismatchError, TwinBridgeClient

REPO_ROOT = Path(__file__).resolve().parents[2]
PROTOCOL_HEADER = REPO_ROOT / "TwinBridge" / "Source" / "TwinBridge" / "Public" / "TwinBridgeProtocol.h"


class FakeSimControl(sim_control_pb2_grpc.SimControlServicer):
    def __init__(self, protocol_version: int) -> None:
        self.protocol_version = protocol_version

    def GetInfo(self, request, context):
        return sim_control_pb2.GetInfoResponse(
            protocol_version=self.protocol_version,
            engine_version="5.8.4-test",
            project_name="FakeProject",
            twin_core_version="0.1.0",
        )


@pytest.fixture
def fake_server():
    servers = []

    def start(protocol_version: int) -> str:
        server = grpc.server(futures.ThreadPoolExecutor(max_workers=2))
        sim_control_pb2_grpc.add_SimControlServicer_to_server(FakeSimControl(protocol_version), server)
        port = server.add_insecure_port("127.0.0.1:0")
        server.start()
        servers.append(server)
        return f"127.0.0.1:{port}"

    yield start
    for server in servers:
        server.stop(grace=None)


def test_handshake_returns_server_info(fake_server):
    address = fake_server(PROTOCOL_VERSION)
    with TwinBridgeClient(address) as client:
        client.wait_until_ready(timeout=5)
        info = client.handshake()
    assert info.protocol_version == PROTOCOL_VERSION
    assert info.project_name == "FakeProject"


def test_handshake_rejects_other_protocol_version(fake_server):
    address = fake_server(PROTOCOL_VERSION + 1)
    with TwinBridgeClient(address) as client:
        client.wait_until_ready(timeout=5)
        with pytest.raises(ProtocolMismatchError):
            client.handshake()


def test_cpp_and_python_protocol_versions_match():
    match = re.search(r"ProtocolVersion\s*=\s*(\d+)", PROTOCOL_HEADER.read_text(encoding="utf-8"))
    assert match, f"ProtocolVersion not found in {PROTOCOL_HEADER}"
    assert int(match.group(1)) == PROTOCOL_VERSION
