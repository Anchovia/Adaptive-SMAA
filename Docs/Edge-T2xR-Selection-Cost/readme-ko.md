# Edge T2x-R 경계 선택 비용 줄이기: 구현과 출력 확인 (2026-12-14, 시간 측정 안 함)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. Adaptive SMAA와 temporal 구성의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

## 목적

`validation/edge-t2xr-stage-timing`(`Docs/Edge-T2xR-Stage-Timing/readme-ko.md`)에서 Edge T2x-R의 neighborhood 패스는 ④의 neighborhood보다 이동 구간에 35.2~38.4 µs 길었다. 이 값은 ④가 따로 돌리는 화면 전체 resolve와 비슷했고, 같은 패스 안에서 화면 전체를 resolve하는 T2x-R Fast(FR)보다 16.4~18.8 µs 길었다. 그래서 카메라가 움직이는 구간의 AA 시간은 ④와 거의 같았다. 이 패스는 모든 화소에서 현재 edge와 재투영한 이전 edge를 3곳씩 읽고, 선택되지 않은 화소에는 이전 프레임 색과의 차이 band를 비교한다. 이 선택 작업을 같은 화소를 고르면서 더 싸게 하는 방법 두 가지와, 비용을 나눠 보기 위한 진단 모드 두 가지를 만들었다.

이번 브랜치에서는 구현과 출력 확인까지만 했다. 결과보고서 작성 일정 때문에 시간 측정은 하지 않았다(2026-12-14 사용자 결정). 그래서 이 방법들이 실제로 시간을 줄이는지는 아직 모른다.

## 구현

브랜치 `experiment/edge-t2xr-selection-cost`(`validation/edge-t2xr-stage-timing` 07dc2ce에서 분기). 기존 모드의 출력은 바꾸지 않았다.

셰이더 `Projects/CMAA2/SMAA/FusedT2xReprojection.hlsl`에 스위치 세 개를 더했다. 모두 기본값 0이고, 0이면 전처리 결과가 바꾸기 전과 같다.

| 스위치 | 하는 일 |
|---|---|
| `EDGE_SELECT_GATHER 1` | 경계 근처 검사에서 읽는 세 texel(p, p+(1,0)의 r, p+(0,1)의 g)을 `GatherRed`, `GatherGreen` 두 번으로 읽는다. 표본기 s1(PointSampler)이 clamp라 화면 끝에서 기존 `min()`과 같은 texel을 읽는다. ps_5_0이 필요하다. |
| `EDGE_SELECT_ORDER 1` | 차이 band 검사를 이전 edge 검사보다 먼저 한다. 선택은 두 검사의 OR이므로 결과는 같고, band에서 선택된 화소는 이전 edge를 읽지 않는다. |
| `EDGE_SELECT_ONLY 1` | 진단용. 선택은 계산하지만 resolve는 하지 않는다. 선택 결과는 출력 alpha에 남겨 컴파일러가 선택 계산을 지우지 않게 했다. |

기존 `EDGE_SELECT_PREVIOUS 0`(이전 edge 검사 없음)도 진단용으로 썼다. C++에서는 `SMAA::FusedResolveTargets::edgeImpl`과 `vaSMAAWrapper::SetFusedEdgeImpl`로 구현을 고른다. 변형 4(ERDB)와 5(ERSP)에만 있고 다른 변형에 0이 아닌 값을 주면 Draw가 실패한다.

| edgeImpl | 검증 모드 | 내용 | 셰이더 모델 |
|---:|---|---|---|
| 0 | O-ERSP, A-ERSP | 기존 | ps_4_1 |
| 1 | O-ERSP-G, A-ERSP-G | Gather | ps_5_0 |
| 2 | O-ERSP-O, A-ERSP-O | band 먼저 | ps_4_1 |
| 3 | O-ERSP-GO, A-ERSP-GO | Gather와 band 먼저 | ps_5_0 |
| 4 | O-ERSP-NP | 진단: 이전 edge 검사 없음(출력 다름) | ps_4_1 |
| 5 | O-ERSP-SO | 진단: 선택만 하고 resolve 없음(출력 다름) | ps_4_1 |
| 6 | O-ERSP-50, A-ERSP-50 | 기존을 ps_5_0으로 컴파일(G, GO와 비교할 대조군) | ps_5_0 |

모드는 캡처 하네스와 시간 측정 하네스 양쪽 목록에 넣었다.

## 확인한 것

- FXC(10.0.26100.0)로 원본 SMAA와 Adaptive, 변형 4와 5의 모든 구현을 컴파일했다. 오류와 경고는 없었다. edgeImpl 0은 07dc2ce의 셰이더와 DXBC가 바이트 단위로 같았고, edgeImpl 6은 07dc2ce 셰이더를 ps_5_0으로 컴파일한 DXBC와 같았다.
- Release x64 빌드가 통과했다.
- 네 장면에서 품질 캡처를 했다(240프레임, 원본과 Adaptive 각각 ERSP, G, O, GO, -50). G, O, GO, -50은 대응하는 ERSP와 모든 프레임이 바이트 단위로 같았다. 결과는 아래 표와 같다.
- 새 빌드의 O-ERSP는 이전 캡처(`D:/SMAAResearchCaptures/c45`)의 O-ERSP와 네 장면 모두 240프레임이 바이트 단위로 같았다. 움직이는 물체가 없는 Bistro와 Minecraft에서는 새 A-ERSP도 c45의 A-ERSP-OV와 240프레임 모두 같았다(이 두 장면에서 -OV는 대응 모드와 출력이 같다).

ERSP와 바이트 단위로 같은 프레임 수(240프레임 중)

| 장면 | O-G | O-O | O-GO | O-50 | A-G | A-O | A-GO | A-50 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 카메라+스쿠터 | 240 | 240 | 240 | 240 | 240 | 240 | 240 | 240 |
| Bistro | 240 | 240 | 240 | 240 | 240 | 240 | 240 | 240 |
| Minecraft | 240 | 240 | 240 | 240 | 240 | 240 | 240 | 240 |
| 스쿠터(카메라 정지) | 240 | 240 | 240 | 240 | 240 | 240 | 240 | 240 |

- Minecraft 첫 실행은 시작 중에 알려진 비정상 종료(0xC0000409)로 끝나 다시 실행했다. 모든 실행 전후 CMAA2 프로세스는 0개였다.

## 하지 않은 것

- 시간 측정. 다음에 할 때는 O-ERSP, O-ERSP-G, O-ERSP-O, O-ERSP-GO, O-ERSP-50, 진단 O-ERSP-NP, O-ERSP-SO, 비교용 O-T2X-R, O-FR을 `IMPROVED_SMAA_STAGES=1`로 함께 재서 neighborhood 단계 시간을 비교한다. G와 GO는 ps_5_0이므로 셰이더 모델 차이를 빼려면 O-ERSP-50과 비교한다.
- 진단 모드 NP와 SO의 출력 확인. 이 두 모드는 출력이 달라 품질 비교 대상이 아니고 시간 측정에만 쓴다.
- 이전 프레임 edge 검사를 한 번의 읽기로 줄이는 방법(현재 프레임의 경계 근처 여부를 R8 대상에 함께 써서 다음 프레임이 읽게 하는 것). 시간 측정으로 이전 edge 검사 비용이 크다고 나오면 시도한다. 직전 프레임이 이 패스를 쓰지 않았을 때의 처리가 따로 필요하다.

## 산출물

- 캡처 `D:/SMAAResearchCaptures/c48/sc-bistro-object-cam-try1`, `sc-bistro-try1`, `sc-minecraft-try2`, `sc-bistro-object-try1`(Git에 넣지 않음)
- 비교 도구 `Tools/Validation/compare_capture_modes.py`(기존 도구)
