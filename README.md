# Twin Core

UE5 기반 Physical AI 트윈 프로젝트들이 함께 쓰는 공통 플러그인과 Python 클라이언트입니다.
각 프로젝트 저장소의 `Plugins/TwinCore`에 git submodule로 연결해 사용합니다.

## 구성

| 구성 | 역할 |
| :--- | :--- |
| `TwinSensors` | 보정 카메라, RGB·정답 레이블 동시 캡처, 디스크 export |
| `TwinBridge` | UE ↔ 외부 Python 프로세스 연결 (lockstep / 실시간) |
| `TwinVehicle` | 운동학 차량 모델 (Bicycle, Differential Drive), 수동·외부 제어 |
| `TwinScenario` | 시나리오 정의, Domain Randomization, 심판·채점, 배치 평가 |
| `python/` (`twin_common`) | 브릿지 클라이언트, 레이블 유틸 (Python 측) |

브릿지 프로토콜의 UE 쪽(`TwinBridge`)과 Python 쪽(`twin_common`)을 한 저장소에서 같이 관리해, 양쪽 버전이 항상 함께 움직이게 합니다.

## 요구 사항

- Unreal Engine 5.8
- Python 3.10 이상 (프로젝트에서는 3.12 사용)

## 프로젝트에 연결하기

같은 GitLab 그룹 안에서는 **상대 URL**로 연결합니다. 프로젝트를 SSH로 받든 HTTP로 받든 같은 방식으로 따라옵니다.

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
- 프로젝트 MVP마다 태그를 붙입니다: `v0.1.0` (MiniCar Twin), `v0.2.0` (AMR Fleet Twin), `v0.3.0` (Humanoid Pick Twin).
