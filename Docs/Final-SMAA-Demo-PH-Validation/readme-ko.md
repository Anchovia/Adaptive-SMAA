# 최종 SMAA 데모 기준선 검증 (이전 선택 flag, PH)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. Adaptive SMAA와 temporal 구성의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

브랜치

- `validation/final-smaa-demo-ph` (이 문서. `validation/final-smaa-demo-edge-t2xr` b99234e 위에 기준선의 PH 커밋을 cherry-pick한 ba5de0e)
- `baseline/final-smaa-demo` 8faba00 (검증 대상. Edge T2x-R이 직전 프레임의 선택을 R8 flag에서 읽는다)
- `experiment/aersp-ov-ph` 87529f2 (같은 변경의 연구 브랜치. A-ERSP-OV-PH의 화면과 시간)
- `validation/final-smaa-demo-edge-t2xr` b99234e (PH 이전 기준선 16d597d의 검증. harness와 비교 스크립트를 그대로 썼다)

2026-12-18에 사용자가 PH를 논문 구성과 최종 데모 기준선에 넣기로 했다. 기준선의 `SMAA Adaptive + Temporal`에 PH를 넣은 뒤 출력이 바뀌지 않았는지 확인했다. 시간 측정(Smoke, Benchmark)은 하지 않았다. 시간은 연구 브랜치 87529f2의 측정(`Docs/AERSP-OV-PH/readme-ko.md`)을 따른다.

## 바꾼 것 (8faba00)

- `EdgeT2xReprojection.hlsl`: neighborhood 패스가 현재 경계 검사 결과를 R8 flag(SV_TARGET2)에 쓴다. `EDGE_PREVIOUS_FLAG 1`이면 재투영 위치의 직전 flag 1곳을 읽고(t10), 0이면 예전처럼 직전 원시 경계 3곳을 읽는다.
- `SMAA.cpp`, `SMAA.h`: flag target 두 장(번갈아 씀)과 유효 여부를 더했다. 직전 프레임이 Edge T2x-R로 flag를 썼으면 flag를 읽는 technique, 아니면(리셋 뒤 첫 Edge T2x-R 프레임, 다른 AA 프레임 뒤) 원시 경계를 읽는 technique을 쓴다. `resetFrame()`도 유효 여부를 끈다. 원시 경계 두 장을 번갈아 쓰는 것은 그대로다.
- 줄 수는 16d597d 대비 +47/−15다(`git diff -w --ignore-blank-lines`).

## 확인한 것

| 항목 | 방법 | 결과 |
|---|---|---|
| Release x64 빌드 | MSBuild `CMAA2.sln`, Release x64 | 기준선 8faba00과 검증 커밋 ba5de0e 모두 빌드 성공 |
| 셰이더 바이트 | `Tools/Validation/audit_final_smaa_demo_ph_shaders.py`, FXC 10.0.26100.0, 데모와 같은 매크로 | 302개 중 301개 같음(`fxc-audit.json`). 아래 |
| 원본 SMAA 1x 출력 | 프리셋 네 개 240프레임 PNG를 c39와 SHA-256 비교 | Bistro, Minecraft 모두 4 × 240/240 같음 |
| `SMAA Adaptive` 출력 | 프리셋 네 개 240프레임을 c39의 A-1X, A-High, A-Medium, A-Low와 비교 | 두 장면 모두 4 × 240/240 같음 |
| `SMAA Adaptive + Temporal` 출력(Ultra) | 240프레임을 c45의 A-ERSP-OV와 비교 | Bistro, Minecraft, Bistro 스쿠터(카메라 정지), Bistro 카메라+스쿠터 네 장면 모두 240/240 같음 |
| 같은 출력, 물체 velocity가 없는 경로 | 카메라 경로 두 장면을 c48의 A-ERSP와 비교 | 두 장면 모두 240/240 같음 |
| 원본 SMAA S2x | 프리셋 네 개 240프레임을 c39 `s2x-m`과 비교 | Minecraft 4 × 240/240 같음 |
| 프레임별 상태 | harness가 프레임마다 velocity 생략, jitter, 같은 위상 비교, 다시 그린 물체 수를 기록 | 다섯 보고서 모두 FAIL 행 0. 값은 PH 이전 검증(b99234e)과 같음 |

비교는 `Tools/Validation/verify_edge_demo_captures.py --head ba5de0e`로 했고 결과는 `verify-captures.json`이다. 26개 비교가 모두 240/240 같았다. 비교 기준(c39, c45, c48)과 비교 목록은 PH 이전 검증과 같다. GPU는 RTX 3060 Ti, 드라이버는 621.24였다.

셰이더 감사는 PH 이전 감사(`audit_final_smaa_demo_edge_shaders.py`)에서 경계 선택 resolve만 바꿨다. 원본 SMAA 진입점 88개와 Adaptive 1x 진입점 88개는 d5b6396과, 재투영 매크로 진입점 88개와 물체 velocity 셰이더 두 개는 197a4b5와 같은 DXBC였다. 경계 선택 resolve 32개(같은 위상 비교 켬과 끔, flag 읽기와 원시 경계 읽기, 프리셋 네 개, `SMAA_HLSL_4_1` 유무)는 87529f2의 `FusedT2xReprojection.hlsl`을 선택 규칙 4와 5, edgeImpl 9의 매크로로 컴파일한 것과 같았다. 원시 경계를 읽는 쪽은 연구의 첫 프레임 technique(`EDGE_PREVIOUS_FLAG 2`)과 비교했다. 다른 하나는 카메라 velocity 픽셀 셰이더이고 PH 이전과 같은 이유(연구 브랜치에만 있는 상수 `PreviousViewProj2`의 반사 정보)다. 반사 정보를 뺀 컴파일에서는 velocity 셰이더 세 개가 모두 같았다.

## 캡처 조건

harness와 타임라인은 PH 이전 검증과 같다(`Docs/Final-SMAA-Demo-Edge-T2xR-Validation/readme-ko.md`). 고정 60 Hz, 1920×1061 숨김 창, 240프레임(정지 60, 이동 120, 정지 60)이다. 실행 파일 SHA-256은 D8706710…A9B6이다.

| 실행 | 장면 | 보고서 | 결과 |
|---|---|---|---|
| ph-capture-bistro-try1 | Bistro 캡처 | `20261218_025310` | PASS |
| ph-capture-minecraft-try1 | Minecraft 캡처 | 없음 | 시작 직후 종료 코드 0xC0000409 |
| ph-capture-minecraft-try2 | Minecraft 캡처 | `20261218_025712` | PASS |
| ph-capture-bistro-object-try1 | Bistro 스쿠터(카메라 정지) | `20261218_030039` | PASS |
| ph-capture-bistro-object-cam-try1 | Bistro 카메라+스쿠터 | `20261218_030108` | PASS |
| ph-s2x-minecraft-try1 | Minecraft S2x | `20261218_030137` | PASS |

Minecraft 첫 시도는 Bistro 실행 직후 시작해 2초 만에 0xC0000409로 꺼졌다. 기준선 문서의 "남은 한계"에 적은 원본 엔진 버그와 같은 상황이고 다시 실행하자 통과했다. 모든 실행은 `Tools/Validation/run_edge_demo_validation.ps1 -QualityOnly`로 CMAA2 프로세스 0개를 확인한 뒤 독립 프로세스 하나로 돌렸고 끝난 뒤 남은 CMAA2 프로세스는 0개였다. 작업 트리는 ba5de0e에서 변경이 없었다. 캡처는 `D:/SMAAResearchCaptures/c69/`에 있고 실행별 집계는 `runs.json`이다.

프레임별 상태는 PH 이전 검증과 같았다. AT-Ultra는 네 장면 모두 240프레임에 jitter가 걸렸다. 카메라가 움직이는 세 장면은 velocity 생략 119프레임, 같은 위상 비교 117프레임이었고 카메라가 서 있는 스쿠터 장면은 각각 239, 238프레임이었다. 다시 그린 물체는 스쿠터 두 장면에서 61~180프레임에 4개였다.

## 원본 프레임 확인

출력이 c45와 바이트 단위로 같으므로 새로 육안 검사를 하지 않았다. 화질 판단은 PH 이전 검증과 연구 브랜치의 결과를 따른다.

## 커밋

- ba5de0e feat(demo): read the previous Edge T2x-R selection from an R8 flag (기준선 8faba00의 cherry-pick)
- 이 문서와 비교 결과, 셰이더 감사 스크립트를 더한 커밋
