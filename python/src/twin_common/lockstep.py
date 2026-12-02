"""Python client for TwinBridge Lockstep gRPC service."""

from __future__ import annotations

from array import array
from dataclasses import dataclass
import sys

import grpc

from twin.bridge.v1 import lockstep_pb2, lockstep_pb2_grpc
from twin_common.bridge import DEFAULT_ADDRESS


@dataclass(frozen=True)
class LockstepObs:
    sim_time: float
    x: float
    y: float
    yaw: float
    speed: float
    steer_angle: float
    station_m: float
    lateral_offset_m: float
    progress_m: float
    lap_count: int
    off_track: bool
    red_light_violation: bool
    stop_sign_violation: bool
    collision: bool
    finished: bool
    traffic_light_state: str
    img_width: int
    img_height: int
    img_rgb: bytes
    status: str
    scan_ranges_f32: bytes = b""
    scan_count: int = 0
    img_depth_u16: bytes = b""
    metrics_json: str = ""


def unpack_scan_ranges(obs: LockstepObs) -> tuple[float, ...]:
    """Unpack little-endian float32 2D LiDAR ranges from a LockstepObs."""
    if not obs.scan_ranges_f32:
        return ()
    arr = array("f")
    arr.frombytes(obs.scan_ranges_f32)
    if sys.byteorder != "little":
        arr.byteswap()
    if obs.scan_count > 0 and len(arr) > obs.scan_count:
        return tuple(arr[: obs.scan_count])
    return tuple(arr)


def unpack_depth_mm(obs: LockstepObs) -> tuple[int, ...]:
    """Unpack little-endian uint16 depth (millimetres) from a LockstepObs."""
    if not obs.img_depth_u16:
        return ()
    arr = array("H")
    arr.frombytes(obs.img_depth_u16)
    if sys.byteorder != "little":
        arr.byteswap()
    return tuple(arr)


def _obs_from_pb(pb: lockstep_pb2.LockstepObservation) -> LockstepObs:
    return LockstepObs(
        sim_time=pb.sim_time,
        x=pb.x,
        y=pb.y,
        yaw=pb.yaw,
        speed=pb.speed,
        steer_angle=pb.steer_angle,
        station_m=pb.station_m,
        lateral_offset_m=pb.lateral_offset_m,
        progress_m=pb.progress_m,
        lap_count=pb.lap_count,
        off_track=pb.off_track,
        red_light_violation=pb.red_light_violation,
        stop_sign_violation=pb.stop_sign_violation,
        collision=pb.collision,
        finished=pb.finished,
        traffic_light_state=pb.traffic_light_state,
        img_width=pb.img_width,
        img_height=pb.img_height,
        img_rgb=pb.img_rgb,
        status=pb.status,
        scan_ranges_f32=pb.scan_ranges_f32,
        scan_count=pb.scan_count,
        img_depth_u16=pb.img_depth_u16,
        metrics_json=pb.metrics_json,
    )


class TwinLockstepClient:
    def __init__(self, address: str = DEFAULT_ADDRESS, timeout: float = 10.0) -> None:
        self._channel = grpc.insecure_channel(
            address,
            options=[("grpc.max_receive_message_length", 16 * 1024 * 1024)],
        )
        self._stub = lockstep_pb2_grpc.LockstepStub(self._channel)
        self._timeout = timeout

    def wait_until_ready(self, timeout: float = 30.0) -> None:
        grpc.channel_ready_future(self._channel).result(timeout=timeout)

    def reset_episode(
        self,
        *,
        seed: int = 0,
        layout_id: str = "",
        style_id: str = "",
        traffic_light_state: str = "green",
        hazard_enabled: bool = False,
        hazard_s: float = 0.0,
        start_s: float = 0.0,
        lateral_offset_m: float = 0.0,
        yaw_offset_rad: float = 0.0,
        dr_sun_pitch_deg: float = -50.0,
        dr_sun_yaw_deg: float = 35.0,
        dr_exposure_ev: float = 12.5,
        dr_cam_pitch_deg: float = 20.0,
        scenario_json: str = "",
    ) -> LockstepObs:
        req = lockstep_pb2.LockstepResetRequest(
            seed=seed,
            layout_id=layout_id,
            style_id=style_id,
            traffic_light_state=traffic_light_state,
            hazard_enabled=hazard_enabled,
            hazard_s=hazard_s,
            start_s=start_s,
            lateral_offset_m=lateral_offset_m,
            yaw_offset_rad=yaw_offset_rad,
            dr_sun_pitch_deg=dr_sun_pitch_deg,
            dr_sun_yaw_deg=dr_sun_yaw_deg,
            dr_exposure_ev=dr_exposure_ev,
            dr_cam_pitch_deg=dr_cam_pitch_deg,
            scenario_json=scenario_json,
        )
        return _obs_from_pb(self._stub.ResetEpisode(req, timeout=self._timeout))

    def step_and_observe(
        self,
        speed_mps: float,
        steer_rad: float,
        num_steps: int = 10,
        capture_camera: bool = True,
        capture_depth: bool = False,
        capture_scan: bool = False,
    ) -> LockstepObs:
        req = lockstep_pb2.LockstepStepRequest(
            speed_mps=speed_mps,
            steer_rad=steer_rad,
            num_steps=num_steps,
            capture_camera=capture_camera,
            capture_depth=capture_depth,
            capture_scan=capture_scan,
        )
        return _obs_from_pb(self._stub.StepAndObserve(req, timeout=self._timeout))

    def close(self) -> None:
        self._channel.close()

    def __enter__(self) -> TwinLockstepClient:
        return self

    def __exit__(self, *exc_info: object) -> None:
        self.close()
