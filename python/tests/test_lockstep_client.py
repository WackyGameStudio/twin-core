from __future__ import annotations

from concurrent import futures
import struct

import grpc

from twin.bridge.v1 import lockstep_pb2, lockstep_pb2_grpc
from twin_common.lockstep import TwinLockstepClient, unpack_depth_mm, unpack_scan_ranges


class _DummyLockstep(lockstep_pb2_grpc.LockstepServicer):
    def ResetEpisode(self, request, context):
        return lockstep_pb2.LockstepObservation(
            sim_time=0.0,
            x=1.0,
            y=-0.2,
            traffic_light_state=request.traffic_light_state or "green",
            metrics_json=request.scenario_json,
            status="reset",
        )

    def StepAndObserve(self, request, context):
        scan_bytes = struct.pack("<3f", 1.25, 2.5, float("inf")) if request.capture_scan else b""
        depth_bytes = struct.pack("<4H", 500, 1000, 1500, 2000) if request.capture_depth else b""
        return lockstep_pb2.LockstepObservation(
            sim_time=0.05,
            speed=request.speed_mps,
            steer_angle=request.steer_rad,
            img_width=2,
            img_height=2,
            img_rgb=b"\x01\x02\x03" * 4,
            scan_ranges_f32=scan_bytes,
            scan_count=3 if request.capture_scan else 0,
            img_depth_u16=depth_bytes,
            metrics_json='{"driving_score": 0.95}',
            status="ok",
        )


def test_lockstep_client_roundtrip() -> None:
    server = grpc.server(futures.ThreadPoolExecutor(max_workers=2))
    lockstep_pb2_grpc.add_LockstepServicer_to_server(_DummyLockstep(), server)
    port = server.add_insecure_port("127.0.0.1:0")
    server.start()
    try:
        with TwinLockstepClient(f"127.0.0.1:{port}") as client:
            obs0 = client.reset_episode(traffic_light_state="red", scenario_json='{"tag": "v04"}')
            assert obs0.status == "reset"
            assert obs0.traffic_light_state == "red"
            assert obs0.metrics_json == '{"tag": "v04"}'

            obs1 = client.step_and_observe(
                0.6,
                -0.1,
                num_steps=10,
                capture_camera=True,
                capture_depth=True,
                capture_scan=True,
            )
            assert obs1.status == "ok"
            assert abs(obs1.speed - 0.6) < 1e-6
            assert obs1.img_width == 2 and len(obs1.img_rgb) == 12
            assert obs1.scan_count == 3
            ranges = unpack_scan_ranges(obs1)
            assert len(ranges) == 3
            assert abs(ranges[0] - 1.25) < 1e-5
            assert unpack_depth_mm(obs1) == (500, 1000, 1500, 2000)
            assert obs1.metrics_json == '{"driving_score": 0.95}'
    finally:
        server.stop(0)
