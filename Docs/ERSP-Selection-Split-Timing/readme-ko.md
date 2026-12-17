# ERSP 경계 선택 비용 나누기 (2026-12-17)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

브랜치 `validation/ersp-selection-split-timing`. `validation/ersp-selection-cost-timing`(c333459)에서 갈라졌고 코드는 바꾸지 않았다. 진단 모드 두 개는 `experiment/edge-t2xr-selection-cost`(8997938, 문서 bbeed56)에서 만들었으나 시간은 재지 않았었다.

## 무엇을 쟀나

Edge T2x-R(O-ERSP)의 neighborhood 패스는 ④의 neighborhood보다 이동 구간에서 34~38 µs 길다. 화면 전체를 같은 패스 안에서 resolve하는 T2x-R Fast(O-FR)는 15~19 µs 길다(`Docs/Edge-T2xR-Stage-Timing/readme-ko.md`). 그 차이가 어디서 나오는지 나누려고 원본 SMAA로 다섯 모드를 함께 쟀다.

| 모드 | 내용 |
|---|---|
| ④ O-T2X-R | 기준. velocity 패스와 화면 전체 resolve 패스가 따로 돈다 |
| O-FR | resolve를 neighborhood 패스에 합침, 화면 전체 |
| O-ERSP | 경계 선택 + 같은 위상 검사(규칙 5). 현재와 재투영한 이전 raw edge를 3곳씩 읽고, 고르지 않은 화소는 이전 색과의 차이 band를 비교한다 |
| O-ERSP-NP | 진단. ERSP에서 이전 edge 검사만 뺌(`EDGE_SELECT_PREVIOUS 0`, 출력 다름) |
| O-ERSP-SO | 진단. 선택은 계산하지만 resolve는 하지 않음(`EDGE_SELECT_ONLY 1`, 출력 다름) |

셰이더(`Projects/CMAA2/SMAA/FusedT2xReprojection.hlsl`)에서 ERSP는 모든 화소에서 velocity와 재투영한 이전 spatial 색을 점 샘플로 읽는다. 이전 색은 band 비교에 쓰고, 이 두 읽기는 선택 여부를 정하기 전에 일어난다. 선택된 화소만 그 뒤에 history를 섞는다.

## 조건

RTX 3060 Ti(드라이버 621.24), 1920×1080 borderless 전체 화면, VSync Off, SMAA Ultra, `IMPROVED_SMAA_STAGES=1`, `IMPROVED_SMAA_ONLY=O-T2X-R,O-FR,O-ERSP,O-ERSP-NP,O-ERSP-SO`. 실행마다 300프레임 warm-up 뒤 4,800프레임을 6회 쟀고, 다섯 모드는 실행 안에서 번갈아 돌았다. 240프레임 시간축(정지 60, 이동 120, 정지 60)을 반복한다.

| 장면 | AutoBench(`Projects/CMAA2/AutoBench/`) | 분석 |
|---|---|---|
| Bistro | 20261217_184708 | `D:/SMAAResearchCaptures/c64/analysis/` |
| Minecraft | 20261217_185607 | 같은 폴더 |

- 두 실행 모두 내부 검증 PASS였다. 실행 전후 CMAA2 프로세스는 0개였고, 실행 중 사용자 입력은 없었다.
- 실행 파일 SHA-256은 329327CA…DA다(c333459를 다시 빌드).
- temporal 시간은 `analyze_temporal_time.py`(`validation/fused-depth-velocity-exact-timing` 02fdc43)로 구했다. 정의는 AA 전체 시간에서 같은 실행 ④의 edge, weight, neighborhood 시간을 뺀 값이다.
- 같은 실행의 ④, FR, ERSP 값은 c47과 1.3 µs 안에서 같았다.

## 결과

단위는 µs다. 괄호 안은 ④와의 차이(실행별로 짝지은 95% 구간)와 ④ temporal 시간 대비 비율이다.

temporal 시간

| 방식 | Bistro 이동 | Bistro 정지 | Minecraft 이동 | Minecraft 정지 |
|---|---|---|---|---|
| ④ O-T2X-R | 62.8 | 54.9 | 64.7 | 55.1 |
| O-FR | 43.3 (−19.4 [−20.0, −18.8], 69%) | 15.5 (−39.3, 28%) | 43.9 (−20.7 [−21.4, −20.1], 68%) | 15.9 (−39.2, 29%) |
| O-ERSP | 59.3 (−3.5 [−4.1, −2.8], 94%) | 38.3 (−16.6, 70%) | 63.0 (−1.6 [−2.2, −1.0], 97%) | 41.0 (−14.1, 74%) |
| O-ERSP-NP | 49.1 (−13.6 [−14.3, −13.0], 78%) | 27.7 (−27.2, 50%) | 52.7 (−12.0 [−12.3, −11.7], 81%) | 30.3 (−24.8, 55%) |
| O-ERSP-SO | 56.0 (−6.7 [−7.7, −5.8], 89%) | 33.6 (−21.2, 61%) | 55.4 (−9.3 [−9.7, −9.0], 86%) | 32.7 (−22.4, 59%) |

④의 neighborhood보다 늘어난 neighborhood 패스 시간

| 방식 | Bistro 이동 | Bistro 정지 | Minecraft 이동 | Minecraft 정지 |
|---|---:|---:|---:|---:|
| O-FR | 18.5 | 14.6 | 19.3 | 14.9 |
| O-ERSP | 34.3 | 37.3 | 38.0 | 39.8 |
| O-ERSP-NP | 24.2 | 26.8 | 27.8 | 29.1 |
| O-ERSP-SO | 31.2 | 32.8 | 30.7 | 31.8 |

위 표의 차이로 나눈 ERSP의 늘어난 시간

| 몫 | 구한 방법 | Bistro 이동 | Bistro 정지 | Minecraft 이동 | Minecraft 정지 |
|---|---|---:|---:|---:|---:|
| 이전 edge 검사 | ERSP − NP | 10.1 | 10.5 | 10.2 | 10.7 |
| 나머지 선택(현재 edge, velocity와 이전 색 읽기, band 비교) | SO − (ERSP − NP) | 21.1 | 22.3 | 20.5 | 21.1 |
| 선택 화소의 섞기 | ERSP − SO | 3.1 | 4.5 | 7.3 | 8.0 |

- 차이를 빼서 나눈 값이라 정확히 더해지는 구성은 아니다. ERSP − NP에는 이전 edge로만 고른 화소의 섞기가 조금 들어 있다.
- 선택만 하는 SO가 31~33 µs로, 화면 전체를 resolve하는 FR(15~19 µs)의 1.6~2.2배다.
- 이전 edge 검사는 두 장면, 두 구간에서 모두 약 10 µs다. 12월 15일 edge 패스 마스크 시험(`Docs/ERSP-Edge-Pass-Near-Mask/readme-ko.md`)에서 읽기를 7개에서 3개로 줄여 neighborhood가 9.0~10.7 µs 짧아진 것과 같은 크기다.
- 이전 edge 검사를 빼도 남는 선택 비용(20.5~22.3 µs)이 FR의 화면 전체 resolve보다 크다. 여기에는 모든 화소에서 일어나는 velocity와 이전 색 읽기가 들어 있다. 이 두 읽기는 FR이 resolve에 쓰는 읽기와 같다.
- 선택된 화소의 섞기는 3~8 µs다. history 읽기가 선택 단계에서 이미 끝났으므로, 건너뛸 수 있는 몫은 섞는 계산뿐이다. Minecraft는 선택 화소가 많아 Bistro보다 크다.

## 정리

- 이 구조에서 경계 선택이 건너뛰는 것은 섞는 계산(3~8 µs)이고, 선택에는 31~33 µs가 든다.
- jitter를 켠 상태에서 비경계 화소의 깜빡임을 막는 band 비교가 모든 화소의 이전 색을 읽는다. 그래서 이전 edge 검사를 없애도(NP) 이동 구간 temporal 시간이 FR보다 Bistro 5.8, Minecraft 8.8 µs 길다.
- 이전 edge 검사를 없애거나 싸게 하면 ④ 대비 이동 −19~−22%, 정지 −45~−50%까지 갈 수 있다(NP 값). 지금 ERSP는 이동 −3~−6%, 정지 −26~−30%다. NP는 출력이 다르므로 품질 확인 전에는 쓸 수 있는 구성이 아니다.
- 12월 17일 대화에서 "선택 비용이 0이면 FR보다 Bistro 약 9 µs, Minecraft 약 4 µs 빠를 수 있다"고 추정했다. 이번 측정에서 history 읽기가 선택 단계에 들어 있음을 확인했으므로, band 비교가 이전 색을 읽는 한 그 추정은 맞지 않는다.

## 다음

- O-ERSP-NP 품질 확인: 정지 중 프레임마다 오가는 화소, ERSP와 다른 화소 수와 위치, 원본 PNG 확대. 이전 edge 검사가 막던 결함이 보이지 않으면 검사를 뺀다. 결함이 보이면 이전 프레임의 선택 결과를 다음 프레임이 이미 읽는 자료에 넣는 방법을 찾는다. spatial alpha의 velocity 값은 0.5보다 훨씬 작아(셰이더 주석: 0.5는 1920 너비에서 프레임당 약 96화소 이동) 남는 값이 있다. 하지만 같은 위상 검사의 표시도 이 alpha에 들어가고, 선택 화소의 resolve가 history를 bilinear로 읽어 alpha가 섞이므로 그대로 쓸 수는 없다.
