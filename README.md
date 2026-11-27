# Twin Core

[![ci](https://github.com/WackyGameStudio/twin-core/actions/workflows/ci.yml/badge.svg)](https://github.com/WackyGameStudio/twin-core/actions/workflows/ci.yml)
[![license: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

> Shared Unreal Engine 5 plugins (coordinate frames, sensors, gRPC bridge and MQTT relay, vehicle models) and the Python client for simulation digital-twin projects

한국어 | [English](README.en.md)

UE5 기반 Physical AI 트윈 프로젝트들이 함께 쓰는 공통 플러그인과 Python 클라이언트입니다.
각 프로젝트 저장소의 `Plugins/TwinCore`에 git submodule로 연결해 사용합니다. 사용 예: [amr-fleet-twin](https://github.com/WackyGameStudio/amr-fleet-twin) (AMR 플릿 검증 테스트베드: 차동 구동 모델, 2D 레이저 스캐너, MQTT 게이트웨이를 여기서 가져다 씀).

```
UE5 프로젝트 ─ Plugins/TwinCore (submodule)
                ├ TwinCommon   좌표·단위 변환, JSON 설정, 경로
                ├ TwinVehicle  Bicycle · Differential Drive 운동학 모델
                ├ TwinSensors  보정 카메라 모델 · 2D 레이저 스캐너
                └ TwinBridge   gRPC 서버: SimControl(핸드셰이크) · Relay(스트림) ──┐
                                                                                 │ gRPC
python/twin_common ─ TwinBridgeClient · relay 게이트웨이 (paho) ◀────────────────┘ ⇄ MQTT 브로커
```

## 구성

| 구성 | 역할 | 상태 |
| :--- | :--- | :--- |
| `TwinCommon` | ROS ↔ UE 좌표·단위 변환 (`TwinFrames`, 변환은 여기 한 곳에서만), JSON 설정 읽기 (`FTwinJsonReader`, 위치 포함 오류 메시지), 프로젝트 경로 | 구현 |
| `TwinSensors` | 보정 카메라 모델 (`FTwinCameraModel`), 2D 레이저 스캐너 (`TwinScan2D`) | 구현. RGB·정답 레이블 동시 캡처·디스크 export는 예정 |
| `TwinBridge` | UE ↔ 외부 Python 프로세스 연결: 핸드셰이크(`SimControl`), 양방향 메시지 스트림(`Relay`, MQTT 게이트웨이용) | 구현. lockstep 스텝 제어는 예정 |
| `TwinVehicle` | 운동학 차량 모델 (Bicycle, Differential Drive), 고정 스텝 이동 컴포넌트 | 구현 |
| `TwinScenario` | 시나리오 정의, Domain Randomization, 심판·채점, 배치 평가 | 모듈 골격만 (프로젝트별 시나리오는 각 저장소에 있음) |
| `python/` (`twin_common`) | 브릿지 클라이언트, Relay ⇄ MQTT 게이트웨이 (`python -m twin_common.relay`) | 구현 |

브릿지 프로토콜의 UE 쪽(`TwinBridge`)과 Python 쪽(`twin_common`)을 한 저장소에서 같이 관리해, 양쪽 버전이 항상 함께 움직이게 합니다. UE Automation Test 18개(모듈별), pytest 7개. CI(GitHub Actions)는 Python 쪽을 검사합니다.

## 요구 사항

- Unreal Engine 5.8, Windows (Win64)
- Python 3.10 이상 (프로젝트에서는 3.12 사용)

## 좌표·단위 규약

| | ROS (REP 103) | Unreal |
| :--- | :--- | :--- |
| 축 | 오른손: x 앞, y 왼쪽, z 위 | 왼손: X 앞, Y 오른쪽, Z 위 |
| 단위 | m, rad | cm, deg |
| 회전 | roll·pitch·yaw (+pitch는 아래로) | FRotator (+Pitch는 위로) |

변환은 y축 반전과 단위 변환입니다: 위치 (x, y, z) m → (100x, −100y, 100z) cm, 회전 → `FRotator(Pitch = −pitch, Yaw = −yaw, Roll = roll)`. 자동화 테스트가 245개 회전 × 4개 벡터에서 ROS 행렬 계산과 UE 회전 결과를 비교합니다.

## TwinVehicle

- `TwinBicycle::Step`: 운동학 Bicycle 모델 (뒤 차축 기준). 조향·속도는 목표값을 향해 변화율 제한, 위치는 한 스텝의 정확한 원호 적분. 숨은 상태가 없는 순수 함수라 같은 입력이면 같은 결과
- `TwinDiffDrive::Step`: 차동 구동 운동학 모델 (선속도·각속도 변화율 제한, 정확한 원호 적분). AMR 플릿 트윈의 로봇 모델
- `UTwinVehicleMovementComponent`: 고정 스텝(기본 200 Hz)으로 소유 액터를 움직임. 물리 엔진 미사용. 실시간 모드와 외부 스텝 모드(`StepFixed`, lockstep용), 벽 같은 기하 제약 콜백
- 설정: 차량 JSON의 `dynamics` 블록 (`FTwinBicycleParams::ReadJson`)

## TwinSensors

- `FTwinCameraModel`: OpenCV 보정 형식 (이미지 크기, fx·fy·cx·cy, `plumb_bob` 왜곡 계수, ROS 규약 장착 포즈). 실카메라 보정값으로 바꿔 끼울 수 있게 설계
- `TwinScan2D`: 2D 레이저 스캐너. 박스·원 장애물에 대한 해석적 레이캐스트(엔진 line trace 미사용 → 헤드리스·결정론), ROS `sensor_msgs/LaserScan`과 같은 배치(각도 범위·간격, range min/max, 반사 없음 = +inf)와 빔마다 맞은 장애물 id
- 렌더러는 이상적인 핀홀 이미지를 그리고, 왜곡은 Python에서 같은 계수로 적용 (예정)

## TwinBridge (gRPC)

UE가 **gRPC 서버**, Python이 **클라이언트**입니다.

- **서버:** `UTwinBridgeSubsystem`(GameInstance 서브시스템)이 게임 시작 시 `127.0.0.1:50051`에서 대기합니다.
- **서비스 정의:** `TwinBridge/Proto/twin/bridge/v1/*.proto`
- **프로토콜 버전:** C++ `TwinBridge::ProtocolVersion`과 Python `twin_common.bridge.PROTOCOL_VERSION`이 같아야 합니다. 테스트로 검사합니다.

### 처음 한 번: 서드파티 설치

gRPC 1.62.0 / Protobuf 25.1을 UE 5.8용으로 미리 빌드한 파일(TempoThirdParty v0.18, 약 68MB)을 내려받고, SHA-256을 확인한 뒤 `TwinBridge/Source/ThirdParty/TwinGrpc/`에 설치합니다. 이 파일은 git에 넣지 않습니다.

```bash
python Plugins/TwinCore/Scripts/sync_third_party.py
```

### `.proto`를 바꿨을 때: 코드 재생성

C++(UE)와 Python 코드를 함께 다시 만듭니다.
- C++: 서드파티에 포함된 `protoc`·`grpc_cpp_plugin`으로 생성해 링크되는 런타임과 버전을 맞춥니다.
- Python: grpcio-tools로 생성합니다.

```bash
cd python
uv run --with grpcio-tools python ../Plugins/TwinCore/Scripts/generate_protos.py
```

### 실행 옵션

| 옵션 | 기본값 | 설명 |
| :--- | :--- | :--- |
| `-TwinBridgePort=<port>` | 50051 | 대기 포트 |
| `-TwinBridgeAddress=<address>` | 127.0.0.1 | 바인드 주소 (기본은 로컬 전용) |
| `-NoTwinBridge` | — | 서버를 띄우지 않음 |

### Python 사용 예

```python
from twin_common.bridge import TwinBridgeClient

with TwinBridgeClient("127.0.0.1:50051") as client:
    client.wait_until_ready(timeout=60)
    print(client.handshake())  # 프로토콜 버전이 다르면 ProtocolMismatchError
```

### Relay: MQTT 게이트웨이

UE 엔진 내장 MQTT 플러그인 대신, UE는 gRPC 스트림만 열고 Python 게이트웨이가 브로커와 메시지를 주고받습니다.

```
UE (FTwinRelayHub: 토픽 구독 등록·발행, 게임 스레드에서 Drain) ⇄ Relay gRPC (Open = 서버 스트림, Push = 클라이언트 스트림)
  ⇄ python -m twin_common.relay (paho) ⇄ MQTT 브로커
```

- 게이트웨이는 UE가 등록한 구독을 브로커에 그대로 걸고 양방향으로 옮깁니다. UE나 브로커가 재시작돼도 다시 붙습니다.
- 측정(amr-fleet-twin): 왕복 p50 0.7 ms, 연속 5,000개 손실·중복·순서 뒤바뀜 0
- 주의: 사전 빌드 protobuf DLL과 UE 모듈은 힙이 달라 메시지에 repeated 필드를 쓰지 않습니다 (모듈 쪽 인라인 소멸자가 DLL 할당 메모리를 해제하면 크래시)

```bash
python -m twin_common.relay --bridge 127.0.0.1:50051 --mqtt 127.0.0.1:1883 --name amr
```

서드파티 라이선스: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)

## 프로젝트에 연결하기

**상대 URL**로 연결합니다. 프로젝트를 GitHub·GitLab 어디서, SSH·HTTPS 어느 방식으로 받든 같은 호스트의 twin-core를 따라옵니다.

```bash
git submodule add ../twin-core.git Plugins/TwinCore
```

프로젝트를 받을 때:

```bash
git clone --recurse-submodules <프로젝트 URL>
```

## 변경 규칙

1. 프로젝트 안의 `Plugins/TwinCore`에서 수정·커밋
2. **twin-core를 먼저 push**
3. 프로젝트 저장소에서 submodule 포인터 변경을 커밋·push

순서가 바뀌면 프로젝트를 받는 쪽에서 twin-core 커밋을 찾지 못합니다.

## 버전

- 플러그인 `VersionName`과 `twin_common.__version__`을 같이 올립니다. 일치 여부는 `python/tests`에서 검사합니다.
- 프로젝트 MVP마다 태그를 붙입니다. `v0.2.0`: AMR Fleet Twin v1이 쓰는 상태 (Relay 게이트웨이, 차동 구동, 2D 스캐너).

## 테스트

```bash
cd python
uv run --locked --python 3.12 --with pytest --with amqtt==0.12.2 --extra mqtt pytest -q tests   # 7개
```

UE 쪽은 이 플러그인을 쓰는 프로젝트에서 `Automation RunTests TwinCore`로 실행합니다 (18개).

## 라이선스

MIT ([LICENSE](LICENSE)). 서드파티에서 가져와 고친 파일은 원래 라이선스를 따릅니다 ([THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).
