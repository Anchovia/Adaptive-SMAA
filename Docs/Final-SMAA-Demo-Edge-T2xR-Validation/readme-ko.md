# 최종 SMAA 데모 기준선 검증 (Edge T2x-R 교체)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. Adaptive SMAA와 temporal 구성의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

브랜치

- `validation/final-smaa-demo-edge-t2xr` (이 문서, `baseline/final-smaa-demo` 16d597d 위)
- `baseline/final-smaa-demo` 16d597d (검증 대상, `SMAA Adaptive + Temporal`을 A-ERSP-OV로 바꾼 커밋)
- `experiment/edge-t2xr-object-velocity` 197a4b5 (비교 캡처 c45를 만든 연구 브랜치, A-ERSP-OV)
- `experiment/edge-t2xr-selection-cost` bbeed56 (비교 캡처 c48을 만든 연구 브랜치, A-ERSP)
- `validation/final-smaa-demo-equivalence` 978d7e0 (바꾸기 전 기준선 d5b6396의 검증, 비교 캡처 c39)

2026-12-14에 기준선의 temporal을 선택 경로 + Cross5 + 정지 구간 처리에서 A-ERSP-OV로 바꾼 뒤 출력이 연구 브랜치와 같은지 확인했다. 시간 측정(Smoke, Benchmark)은 하지 않았다.

## 확인한 것

| 항목 | 방법 | 결과 |
|---|---|---|
| Release x64 빌드 | MSBuild `CMAA2.sln`, Release x64 | 기준선 16d597d와 검증 커밋 32d79cf 모두 빌드 성공 |
| 셰이더 바이트 | `Tools/Validation/audit_final_smaa_demo_edge_shaders.py`, FXC 10.0.26100.0, 데모와 같은 매크로 | 286개 중 285개 같음(`fxc-audit.json`). 아래 |
| 원본 SMAA 1x 출력 | 프리셋 네 개 240프레임 PNG를 이전 기준선 검증 캡처 c39와 SHA-256 비교 | Bistro, Minecraft 모두 4 × 240/240 같음 |
| `SMAA Adaptive` 출력 | 프리셋 네 개 240프레임을 c39의 A-1X, A-High, A-Medium, A-Low와 비교 | 두 장면 모두 4 × 240/240 같음 |
| `SMAA Adaptive + Temporal` 출력(Ultra) | 240프레임을 c45의 A-ERSP-OV와 비교 | Bistro, Minecraft, Bistro 스쿠터(카메라 정지), Bistro 카메라+스쿠터 네 장면 모두 240/240 같음 |
| 같은 출력, 물체 velocity가 없는 경로 | 카메라 경로 두 장면 240프레임을 c48의 A-ERSP와 비교 | 두 장면 모두 240/240 같음. 움직이는 물체가 없으면 물체 velocity 패스가 출력을 바꾸지 않았다 |
| 원본 SMAA S2x | 프리셋 네 개 240프레임을 c39 `s2x-m`과 비교 | Minecraft 4 × 240/240 같음 |
| 프레임별 상태 | harness가 프레임마다 velocity 생략, jitter, 같은 위상 비교, 다시 그린 물체 수를 기록 | 다섯 보고서 모두 FAIL 행 0. 아래 |
| 실제 데모 화면 | 일반 실행에서 AA 목록과 temporal 항목 선택 확인 | 아래 |

비교는 `Tools/Validation/verify_edge_demo_captures.py`로 했고 결과는 `verify-captures.json`이다. 26개 비교가 모두 240/240 같았다. GPU는 RTX 3060 Ti, 드라이버는 621.24였다.

Bistro S2x는 같은 빌드를 두 번 찍어도 프레임이 달라(이전 검증 978d7e0) 이번에도 비교하지 않았다.

셰이더 감사에서 원본 SMAA 진입점 88개와 Adaptive 1x 진입점 88개는 d5b6396과 같은 DXBC였다. temporal 항목이 쓰는 재투영 매크로 진입점 88개, 경계 선택 resolve 16개(선택 규칙 4와 5, 같은 위상 비교 켬과 끔), 물체 velocity 셰이더 두 개는 197a4b5와 같았다. 다른 하나는 카메라 velocity 픽셀 셰이더였다. 연구 브랜치의 상수 버퍼에는 선택 규칙 6, 7, 9만 읽는 `PreviousViewProj2`가 더 있어 반사 정보가 달랐다. 반사 정보를 뺀 `/Qstrip_reflect` 컴파일에서는 velocity 셰이더 세 개가 모두 같았다.

## 캡처 조건

검증 harness(`Projects/CMAA2/EdgeT2xrDemoValidation.inl`)는 연구 브랜치 197a4b5의 캡처와 같은 타임라인을 쓴다. 고정 60 Hz, 1920×1061 숨김 창, 자동 노출 즉시 적응, UI 숨김이다. mode마다 SMAA 자원과 history를 새로 만들고 flythrough play time 2.0에서 60프레임 warm-up을 한다. 그다음 240프레임 동안 정지 60, 이동 120(play time 2.0→4.0), 정지 60이고 0프레임에서 history를 다시 시작한다. 스쿠터 장면은 같은 구간에 스쿠터가 연구 캡처와 같은 경로로 움직인다. mode는 O-1X, O-High, O-Medium, O-Low, A-1X, A-High, A-Medium, A-Low, AT-Ultra이고 스쿠터 두 장면은 AT-Ultra만 찍었다.

| 실행 | 장면 | 보고서 | 결과 |
|---|---|---|---|
| capture-bistro-try1 | Bistro 캡처 | `20261214_025722` | PASS |
| capture-minecraft-try1 | Minecraft 캡처 | `20261214_030101` | PASS |
| capture-bistro-object-try1 | Bistro 스쿠터(카메라 정지) | `20261214_030521` | PASS |
| capture-bistro-object-cam-try1 | Bistro 카메라+스쿠터 | `20261214_030552` | PASS |
| s2x-minecraft-try1 | Minecraft S2x | `20261214_030633` | PASS |

다섯 실행 모두 32d79cf 작업 트리 변경 없이, 같은 실행 파일로 한 번에 통과했다. 각 실행은 `Tools/Validation/run_edge_demo_validation.ps1`로 CMAA2 프로세스 0개를 확인한 뒤 독립 프로세스 하나로 돌렸고 끝난 뒤 남은 CMAA2 프로세스는 0개였다. 캡처는 `D:/SMAAResearchCaptures/c49/`에 있다. 같은 폴더의 `mask-*` 실행은 다른 작업에서 만든 것이고 이 검증에 쓰지 않았다.

프레임별 상태는 다음과 같았다. AT-Ultra는 네 장면 모두 240프레임에 jitter가 걸렸다. 카메라가 움직이는 세 장면은 velocity 생략 119프레임, 같은 위상 비교 117프레임이었고 카메라가 서 있는 스쿠터 장면은 각각 239, 238프레임이었다. 다시 그린 물체는 스쿠터 두 장면에서 61~180프레임에 4개(스쿠터 메시 네 개), 그 밖의 프레임과 카메라 경로 장면에서 0개였다. 다른 mode는 네 값이 모두 0이었다. 실행별 집계는 `runs.json`이다.

## 원본 프레임 확인

카메라+스쿠터 장면 AT-Ultra의 100~105프레임(이동 중)과 180~185프레임(스쿠터가 멈추는 구간)을 원본 PNG에서 x=1000~1320, y=520~720으로 잘라 nearest 2배로 나란히 봤다(`D:/SMAAResearchCaptures/c49/analysis/oc_scooter_zoom.png`). 스쿠터 테두리가 두 겹으로 남거나 깨진 화소는 없었다. 출력이 c45와 바이트 단위로 같으므로 화질 판단은 연구 브랜치의 결과를 따른다.

## 실제 데모 화면

기준선 실행 파일을 일반 창으로 열었다. AA option 목록에 `SMAA Adaptive`와 `SMAA Adaptive + Temporal`이 있었다. 이 데모의 UI는 실제 마우스 입력만 받아 자동 클릭을 할 수 없었으므로, 설정 파일 `ApplicationSettings.xml`의 `CurrentAAOption`을 13(`SMAA Adaptive + Temporal`)으로 바꿔 시작했다. 목록에서 그 항목이 선택되었고 SMAA 패널에 Quality preset HIGH가 보였다. 장면은 정상으로 그려졌고 약 1분 동안 문제없이 돌았다. GPU Profiling 패널의 SMAA 줄은 정지 카메라에서 약 0.115 ms였다. 실시간 표시이며 측정 결과가 아니다. 확인 뒤 설정 파일은 원래 값으로 되돌렸다.

이 확인 중에 데모가 세 번 접근 위반(0xC0000005)으로 꺼졌다. 세 번 모두 같은 위치였고 PDB로 찾은 위치는 `vaASSAOLite::UpdateTextures`(`Modules/Rendering/Effects/vaASSAOLite.cpp` 345행)다. 최소화 상태로 시작한 실행은 1.8초 만에 꺼졌다. 이전 데모 기준선에서 만든 실행 파일(`experiment/improved-smaa-demo-t2x-r` b675a96)도 최소화 상태로 시작하자 2.3초 만에 같은 함수, 같은 행에서 꺼졌다. ASSAO 코드는 원본 데모(ee0020d) 이후 바뀌지 않았으므로 창 크기가 0이 될 때 생기는 원본 엔진의 문제로 판단했다. 앞의 두 번은 일반 창으로 시작했는데 실행 중에 창이 최소화되었는지는 확인하지 못했다. 고치지 않았다.

## 커밋

- 32d79cf test(validation): capture harness for the Edge T2x-R demo baseline
- 이 문서와 비교 결과를 더한 커밋
