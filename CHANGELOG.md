# Changelog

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
