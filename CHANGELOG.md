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
