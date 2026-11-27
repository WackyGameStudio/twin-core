# Twin Core

[![ci](https://github.com/WackyGameStudio/twin-core/actions/workflows/ci.yml/badge.svg)](https://github.com/WackyGameStudio/twin-core/actions/workflows/ci.yml)
[![license: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

[한국어](README.md) | English

Shared Unreal Engine 5 plugins and Python client for simulation digital-twin projects. Each project adds this
repository as a git submodule at `Plugins/TwinCore`. Used by [amr-fleet-twin](https://github.com/WackyGameStudio/amr-fleet-twin)
(AMR fleet validation testbed), which takes its differential-drive model, 2D laser scanner and MQTT gateway from here.

```
UE5 project ─ Plugins/TwinCore (submodule)
               ├ TwinCommon   frame and unit conversion, JSON config, paths
               ├ TwinVehicle  bicycle and differential-drive kinematic models
               ├ TwinSensors  calibrated camera model, 2D laser scanner
               └ TwinBridge   gRPC server: SimControl (handshake), Relay (streams) ──┐
                                                                                   │ gRPC
python/twin_common ─ TwinBridgeClient, relay gateway (paho) ◀──────────────────────┘ ⇄ MQTT broker
```

## Modules

| Module | Role | Status |
| :--- | :--- | :--- |
| `TwinCommon` | ROS ↔ UE frame and unit conversion (`TwinFrames`, the only place conversions happen), JSON config reader with located error messages (`FTwinJsonReader`), project paths | done |
| `TwinSensors` | Calibrated camera model (`FTwinCameraModel`, OpenCV calibration format), 2D laser scanner (`TwinScan2D`) | done; synchronized RGB + label capture and export planned |
| `TwinBridge` | UE ↔ external Python process: handshake (`SimControl`) and bidirectional message streams (`Relay`, for the MQTT gateway) | done; lockstep step control planned |
| `TwinVehicle` | Kinematic vehicle models (bicycle, differential drive), fixed-step movement component | done |
| `TwinScenario` | Scenario definition, domain randomization, referee and batch evaluation | module skeleton only (scenarios live in each project) |
| `python/` (`twin_common`) | Bridge client, Relay ⇄ MQTT gateway (`python -m twin_common.relay`) | done |

The UE side (`TwinBridge`) and the Python side (`twin_common`) of the bridge protocol live in one repository so their
versions always move together. 18 UE Automation Tests (per module), 7 pytest tests; CI (GitHub Actions) checks the
Python side.

## Conventions

| | ROS (REP 103) | Unreal |
| :--- | :--- | :--- |
| Axes | right-handed: x forward, y left, z up | left-handed: X forward, Y right, Z up |
| Units | m, rad | cm, deg |
| Rotation | roll, pitch, yaw (+pitch down) | FRotator (+Pitch up) |

Position (x, y, z) m → (100x, −100y, 100z) cm; rotation → `FRotator(Pitch = −pitch, Yaw = −yaw, Roll = roll)`.
An automation test compares ROS matrix math with UE rotations over 245 rotations × 4 vectors.

## Highlights

- `TwinBicycle::Step`, `TwinDiffDrive::Step`: pure functions of their inputs (deterministic). Speed and yaw rate move
  toward the command within acceleration limits; the pose follows the exact arc for the step.
- `TwinScan2D`: analytic ray casts against boxes and circles (no engine line traces, so it runs headless and is
  deterministic), `sensor_msgs/LaserScan` layout (no return = +inf) plus the id of the obstacle each beam hit.
- Relay gateway: UE only opens gRPC streams (`FTwinRelayHub`: register subscriptions, publish, drain on the game
  thread); `python -m twin_common.relay` mirrors the subscriptions on the broker and moves messages both ways,
  reconnecting when either side restarts. Measured in amr-fleet-twin: round trip p50 0.7 ms, 5,000 consecutive
  messages with no loss, duplicates or reordering. The engine's built-in MQTT plugin was not used (receive-path
  crashes found in a spike).
- Pitfall documented: the prebuilt protobuf DLL and UE modules use different heaps, so messages avoid repeated fields.

## Setup

```bash
python Plugins/TwinCore/Scripts/sync_third_party.py   # prebuilt gRPC 1.62 / Protobuf 25.1 for UE 5.8 (TempoThirdParty v0.18), SHA-256 checked
cd Plugins/TwinCore/python
uv run --locked --python 3.12 --with pytest --with amqtt==0.12.2 --extra mqtt pytest -q tests
```

Add to a project with a relative URL, so it follows the host the project was cloned from:

```bash
git submodule add ../twin-core.git Plugins/TwinCore
```

## License

MIT ([LICENSE](LICENSE)). Files adapted from third-party projects keep their original license
([THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).
