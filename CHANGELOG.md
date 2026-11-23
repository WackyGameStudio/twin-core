# Changelog

## 0.2.0 (진행 중, amr-fleet-twin)

- **TwinBridge Relay 서비스** (`twin/bridge/v1/relay.proto`): 트윈 ↔ 외부 게이트웨이 범용 메시지 중계
  - `Relay.Open` (server stream): 트윈의 구독 목록 스냅샷 → 이후 발행·구독 변경. `Relay.Push` (client stream): 게이트웨이 → 트윈 수신
  - `FTwinRelayHub`: 게임 스레드용 `Subscribe` / `Publish` / `Drain`, 게이트웨이별 송신 큐, 통계. 게이트웨이가 없으면 발행은 버리고 집계
  - `FTwinBridgeServer`를 Public으로 옮김 (커맨드릿 등 도구에서 직접 호스팅), `UTwinBridgeSubsystem::GetRelay()`
  - proto에 repeated 필드를 두지 않음: 사전 빌드 protobuf DLL과 UE 모듈의 힙이 달라 repeated 필드 해제 시 크래시
  - 스트림 Write에 `buffer_hint`를 쓰지 않음 (묶음이 스트림 끝까지 보류됨)
  - Automation Test 2개 (구독 스냅샷·팬아웃, 수신 순서)
- **TwinVehicle DiffDrive**: `TwinDiffDrive::Step` (선속도·각속도 가감속 제한, 평균 속도 기반 정확한 원호 적분, 제자리 회전, 결정론), `FTwinDiffDriveParams::ReadJson` (`"model": "diff_drive"`), 정지 거리. Automation Test 3개 (직진 가속 한계, 제자리 회전·원 궤적, 결정론·설정 읽기)
- **TwinSensors `TwinScan2D`**: 평면 레이저 스캐너 (회전 사각형·원 장애물에 대한 해석적 레이캐스트, ROS LaserScan 배치 + 빔별 대상 id, 장착 위치·시야·해상도·거리·주기 설정, 평가 거리 컬링, 결정론). Automation Test 1개 (거리·가림·자기 무시·장착 오프셋·설정 오류)
- **`twin_common.relay`**: Relay ↔ MQTT 게이트웨이 (paho-mqtt, `twin-common[mqtt]` extra). 구독 미러링, 양방향 중계, 재접속, LWT 상태 토픽. 가짜 Relay 서버 + amqtt 종단 테스트 2개 (amqtt가 있을 때만 실행)

## 0.1.0 (진행 중)

- 플러그인 골격 4개: TwinSensors, TwinBridge, TwinVehicle, TwinScenario (모듈 로드 Automation Test 포함)
- `twin_common` Python 패키지 골격, 플러그인·패키지 버전 일치 테스트
- **TwinBridge gRPC**
  - `UTwinBridgeSubsystem`이 gRPC 서버를 호스팅
  - `SimControl.GetInfo` (프로토콜 v1 핸드셰이크)
  - `TwinGrpc` External 모듈: TempoThirdParty v0.18 사전 빌드, gRPC 1.62.0 / Protobuf 25.1
  - 스크립트: `Scripts/sync_third_party.py` (SHA-256 검증 설치), `Scripts/generate_protos.py` (C++·Python 코드 생성)
  - Python 클라이언트 `twin_common.bridge.TwinBridgeClient`와 가짜 서버 테스트, C++/Python 프로토콜 버전 일치 테스트
- **TwinCommon** (새 플러그인): ROS ↔ UE 좌표·단위 변환 `TwinFrames`, JSON 설정 리더 `FTwinJsonReader` (모든 오류를 위치와 함께 보고), 프로젝트 경로 헬퍼. 회전 규약 테스트 (245개 회전 × 4개 벡터, 최대 차이 1.2e-5 cm)
- **TwinVehicle**: 운동학 Bicycle 모델 `TwinBicycle::Step` (변화율 제한, 정확한 원호 적분, 결정론), 고정 스텝 이동 컴포넌트 `UTwinVehicleMovementComponent` (실시간 / 외부 스텝, 기하 제약 콜백), 직선·원 궤적·한계·결정론·설정 읽기 테스트
- **TwinSensors**: OpenCV 보정 형식 카메라 모델 `FTwinCameraModel` (FOV 계산, 장착 포즈 변환, 설정 읽기) 및 테스트
