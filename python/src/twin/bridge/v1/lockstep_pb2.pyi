from google.protobuf import descriptor as _descriptor
from google.protobuf import message as _message
from typing import ClassVar as _ClassVar, Optional as _Optional

DESCRIPTOR: _descriptor.FileDescriptor

class LockstepResetRequest(_message.Message):
    __slots__ = ("seed", "layout_id", "style_id", "traffic_light_state", "hazard_enabled", "hazard_s", "start_s", "lateral_offset_m", "yaw_offset_rad", "dr_sun_pitch_deg", "dr_sun_yaw_deg", "dr_exposure_ev", "dr_cam_pitch_deg", "scenario_json")
    SEED_FIELD_NUMBER: _ClassVar[int]
    LAYOUT_ID_FIELD_NUMBER: _ClassVar[int]
    STYLE_ID_FIELD_NUMBER: _ClassVar[int]
    TRAFFIC_LIGHT_STATE_FIELD_NUMBER: _ClassVar[int]
    HAZARD_ENABLED_FIELD_NUMBER: _ClassVar[int]
    HAZARD_S_FIELD_NUMBER: _ClassVar[int]
    START_S_FIELD_NUMBER: _ClassVar[int]
    LATERAL_OFFSET_M_FIELD_NUMBER: _ClassVar[int]
    YAW_OFFSET_RAD_FIELD_NUMBER: _ClassVar[int]
    DR_SUN_PITCH_DEG_FIELD_NUMBER: _ClassVar[int]
    DR_SUN_YAW_DEG_FIELD_NUMBER: _ClassVar[int]
    DR_EXPOSURE_EV_FIELD_NUMBER: _ClassVar[int]
    DR_CAM_PITCH_DEG_FIELD_NUMBER: _ClassVar[int]
    SCENARIO_JSON_FIELD_NUMBER: _ClassVar[int]
    seed: int
    layout_id: str
    style_id: str
    traffic_light_state: str
    hazard_enabled: bool
    hazard_s: float
    start_s: float
    lateral_offset_m: float
    yaw_offset_rad: float
    dr_sun_pitch_deg: float
    dr_sun_yaw_deg: float
    dr_exposure_ev: float
    dr_cam_pitch_deg: float
    scenario_json: str
    def __init__(self, seed: _Optional[int] = ..., layout_id: _Optional[str] = ..., style_id: _Optional[str] = ..., traffic_light_state: _Optional[str] = ..., hazard_enabled: _Optional[bool] = ..., hazard_s: _Optional[float] = ..., start_s: _Optional[float] = ..., lateral_offset_m: _Optional[float] = ..., yaw_offset_rad: _Optional[float] = ..., dr_sun_pitch_deg: _Optional[float] = ..., dr_sun_yaw_deg: _Optional[float] = ..., dr_exposure_ev: _Optional[float] = ..., dr_cam_pitch_deg: _Optional[float] = ..., scenario_json: _Optional[str] = ...) -> None: ...

class LockstepStepRequest(_message.Message):
    __slots__ = ("speed_mps", "steer_rad", "num_steps", "capture_camera", "capture_depth", "capture_scan")
    SPEED_MPS_FIELD_NUMBER: _ClassVar[int]
    STEER_RAD_FIELD_NUMBER: _ClassVar[int]
    NUM_STEPS_FIELD_NUMBER: _ClassVar[int]
    CAPTURE_CAMERA_FIELD_NUMBER: _ClassVar[int]
    CAPTURE_DEPTH_FIELD_NUMBER: _ClassVar[int]
    CAPTURE_SCAN_FIELD_NUMBER: _ClassVar[int]
    speed_mps: float
    steer_rad: float
    num_steps: int
    capture_camera: bool
    capture_depth: bool
    capture_scan: bool
    def __init__(self, speed_mps: _Optional[float] = ..., steer_rad: _Optional[float] = ..., num_steps: _Optional[int] = ..., capture_camera: _Optional[bool] = ..., capture_depth: _Optional[bool] = ..., capture_scan: _Optional[bool] = ...) -> None: ...

class LockstepObservation(_message.Message):
    __slots__ = ("sim_time", "x", "y", "yaw", "speed", "steer_angle", "station_m", "lateral_offset_m", "progress_m", "lap_count", "off_track", "red_light_violation", "stop_sign_violation", "collision", "finished", "traffic_light_state", "img_width", "img_height", "img_rgb", "status", "scan_ranges_f32", "scan_count", "img_depth_u16", "metrics_json")
    SIM_TIME_FIELD_NUMBER: _ClassVar[int]
    X_FIELD_NUMBER: _ClassVar[int]
    Y_FIELD_NUMBER: _ClassVar[int]
    YAW_FIELD_NUMBER: _ClassVar[int]
    SPEED_FIELD_NUMBER: _ClassVar[int]
    STEER_ANGLE_FIELD_NUMBER: _ClassVar[int]
    STATION_M_FIELD_NUMBER: _ClassVar[int]
    LATERAL_OFFSET_M_FIELD_NUMBER: _ClassVar[int]
    PROGRESS_M_FIELD_NUMBER: _ClassVar[int]
    LAP_COUNT_FIELD_NUMBER: _ClassVar[int]
    OFF_TRACK_FIELD_NUMBER: _ClassVar[int]
    RED_LIGHT_VIOLATION_FIELD_NUMBER: _ClassVar[int]
    STOP_SIGN_VIOLATION_FIELD_NUMBER: _ClassVar[int]
    COLLISION_FIELD_NUMBER: _ClassVar[int]
    FINISHED_FIELD_NUMBER: _ClassVar[int]
    TRAFFIC_LIGHT_STATE_FIELD_NUMBER: _ClassVar[int]
    IMG_WIDTH_FIELD_NUMBER: _ClassVar[int]
    IMG_HEIGHT_FIELD_NUMBER: _ClassVar[int]
    IMG_RGB_FIELD_NUMBER: _ClassVar[int]
    STATUS_FIELD_NUMBER: _ClassVar[int]
    SCAN_RANGES_F32_FIELD_NUMBER: _ClassVar[int]
    SCAN_COUNT_FIELD_NUMBER: _ClassVar[int]
    IMG_DEPTH_U16_FIELD_NUMBER: _ClassVar[int]
    METRICS_JSON_FIELD_NUMBER: _ClassVar[int]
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
    scan_ranges_f32: bytes
    scan_count: int
    img_depth_u16: bytes
    metrics_json: str
    def __init__(self, sim_time: _Optional[float] = ..., x: _Optional[float] = ..., y: _Optional[float] = ..., yaw: _Optional[float] = ..., speed: _Optional[float] = ..., steer_angle: _Optional[float] = ..., station_m: _Optional[float] = ..., lateral_offset_m: _Optional[float] = ..., progress_m: _Optional[float] = ..., lap_count: _Optional[int] = ..., off_track: _Optional[bool] = ..., red_light_violation: _Optional[bool] = ..., stop_sign_violation: _Optional[bool] = ..., collision: _Optional[bool] = ..., finished: _Optional[bool] = ..., traffic_light_state: _Optional[str] = ..., img_width: _Optional[int] = ..., img_height: _Optional[int] = ..., img_rgb: _Optional[bytes] = ..., status: _Optional[str] = ..., scan_ranges_f32: _Optional[bytes] = ..., scan_count: _Optional[int] = ..., img_depth_u16: _Optional[bytes] = ..., metrics_json: _Optional[str] = ...) -> None: ...
