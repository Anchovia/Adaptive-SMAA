# T2x-R Fast의 비트 일치 depth velocity(FRDE) temporal 시간 (2026-12-16)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

브랜치 `validation/fused-depth-velocity-exact-timing`. 단계별 시간 하네스가 있는 `validation/edge-t2xr-stage-timing`(07dc2ce)에서 갈라졌다. 07dc2ce에는 반올림 표를 한 번만 읽는 최종 T2x-R Fast(55c3105)가 들어 있다.

## 무엇을 쟀나

FRDE는 T2x-R Fast(FR)에서 카메라가 움직인 프레임의 velocity 패스를 없애고, neighborhood 패스 안에서 depth로 velocity를 계산한다. 계산은 velocity 패스가 쓰고 선형 sampler가 읽는 값과 비트 단위로 같다(`experiment/fused-depth-velocity-diagnostic`, `Docs/Fused-Depth-Velocity-Exact/readme-ko.md`). 카메라가 서 있는 프레임은 FR과 같은 셰이더를 쓴다.

- 코드: 948f37c(FUSED_VELOCITY 5를 이 기반으로 옮김). 다른 fused 셰이더 변형의 FXC 바이트코드는 옮기기 전과 같다.
- 출력 확인: Bistro와 Minecraft 240프레임에서 O-FRDE와 O-FR, A-FRDE와 A-FR이 모두 240/240 PNG 같았다. 이 기반의 FR은 색을 반올림하지 않아 ④와 최대 1/255 다르고, FRDE도 같은 만큼 다르다(`D:/SMAAResearchCaptures/c63/frde-timing-base-{bistro,minecraft}`).

## 조건

c47(07dc2ce 문서)과 같다. RTX 3060 Ti(드라이버 621.24), 1920×1080 borderless 전체 화면, VSync Off, SMAA Ultra, `IMPROVED_SMAA_STAGES=1`. 실행마다 300프레임 warm-up 뒤 4,800프레임을 6회 쟀고, 모드 6개(O/A-T2X-R, O/A-FR, O/A-FRDE)는 실행 안에서 번갈아 돌았다. 240프레임 시간축(정지 60, 이동 120, 정지 60)을 반복한다.

| 장면 | AutoBench(`Projects/CMAA2/AutoBench/`) | 분석 |
|---|---|---|
| Bistro | 20261216_195408 | `D:/SMAAResearchCaptures/c63/frde-timing-bistro/` |
| Minecraft | 20261216_200340 | `D:/SMAAResearchCaptures/c63/frde-timing-minecraft/` |

- 두 실행 모두 내부 검증 PASS였고, 실행 전후 CMAA2 프로세스는 0개였다. 실행 파일 SHA-256은 D7FA191E…F6이다.
- Minecraft 실행이 끝나기 약 24초 전에 사용자 입력이 있었다. 같은 실행의 ④와 FR 값은 c47과 1 µs 안에서 같았다.
- temporal 시간은 `Tools/Validation/analyze_temporal_time.py`로 구했다. 정의는 AA 전체 시간에서 같은 실행의 같은 공간 SMAA T2X-R이 쓴 edge, weight, neighborhood 시간을 뺀 값이다(`Deliverables/Temporal-Handoff-20261216-ko.md`). 이 스크립트는 c47 자료에서 인계 문서 값(④ 이동 63.5, O-FR 43.9, 정지 55.5, 15.4 µs)을 그대로 냈다.

## 결과

단위는 µs다. "neighborhood 증가"는 같은 공간 SMAA T2X-R의 neighborhood 패스보다 늘어난 시간이다. 괄호 안은 같은 공간 SMAA T2X-R과의 차이(실행별로 짝지은 95% 구간)와 그 temporal 시간 대비 비율이다.

이동 구간

| 방식 | velocity 패스 | neighborhood 증가 | 따로 도는 resolve | temporal | 차이 |
|---|---:|---:|---:|---:|---|
| Bistro ④ O-T2X-R | 24.7 | 0.0 | 37.9 | 62.6 | |
| Bistro O-FR | 24.7 | 18.7 | 0.0 | 43.5 | −19.1 [−19.7, −18.6], 69% |
| Bistro O-FRDE | 0.0 | 62.0 | 0.0 | 62.7 | +0.0 [−0.5, +0.6], 100% |
| Bistro A-T2X-R | 24.8 | 0.0 | 37.9 | 62.7 | |
| Bistro A-FR | 24.8 | 18.6 | 0.0 | 43.4 | −19.3 [−19.8, −18.8], 69% |
| Bistro A-FRDE | 0.0 | 60.9 | 0.0 | 61.4 | −1.3 [−1.7, −1.0], 98% |
| Minecraft ④ O-T2X-R | 24.6 | 0.0 | 40.2 | 64.8 | |
| Minecraft O-FR | 24.6 | 19.7 | 0.0 | 44.5 | −20.3 [−20.7, −19.8], 69% |
| Minecraft O-FRDE | 0.0 | 167.4 | 0.0 | 167.5 | **+102.7 [+102.2, +103.2], 259%** |
| Minecraft A-T2X-R | 24.6 | 0.0 | 40.3 | 64.9 | |
| Minecraft A-FR | 24.6 | 19.4 | 0.0 | 44.2 | −20.8 [−21.2, −20.3], 68% |
| Minecraft A-FRDE | 0.0 | 166.3 | 0.0 | 166.3 | **+101.4 [+100.9, +101.8], 256%** |

정지 구간: FRDE는 FR과 같은 셰이더를 쓰므로 0.3 µs 안에서 같았다(Bistro O-FRDE 15.7, O-FR 15.6, ④ 54.7; Minecraft O-FRDE 15.7, O-FR 15.8, ④ 55.3).

## 해석

- velocity 패스를 없애도 neighborhood 패스 안의 계산이 그보다 비쌌다. Bistro 이동 구간에서 neighborhood 패스는 FR보다 43.3 µs 길어졌고, 없앤 velocity 패스는 24.7 µs였다. Minecraft에서는 neighborhood 패스가 FR보다 147.7 µs 길어졌다.
- Minecraft가 훨씬 비싼 까닭은 blend 화소 비율로 보인다. 이동 구간 진단 캡처(O-FRDX, 120프레임)에서 blend 화소는 Bistro 2.00%, Minecraft 13.24%였다(`D:/SMAAResearchCaptures/c63/velocity-exact-bistro`, `velocity-exact-minecraft-diag-try2`). blend 화소는 두 좌표에서 필터 텍셀마다 depth velocity를 다시 계산하므로 최대 8번 계산한다. 그런 화소가 흩어져 있으면 warp 대부분이 그 분기를 실행한다(ERSP 선택 마스크에서 본 것과 같은 현상, `analysis/ersp-selection-warp-uniformity`). 분기별 시간은 따로 재지 않았다.
- Minecraft 진단에서도 화소 velocity, 필터, alpha 코드 불일치는 0이었다. 출력 일치는 두 장면에서 확인됐다.

## 판정

탈락이다. Minecraft 이동 구간 temporal 시간이 ④보다 102.7 µs(2.6배) 길다. Bistro에서도 ④와 같고, 이미 있는 FR보다 19 µs 길다. velocity를 neighborhood 패스에서 비트 단위로 재현하는 방향은 출력은 맞출 수 있지만 시간 이득이 없다. T2x-R Fast는 velocity 패스를 이동 구간에서 유지하고 정지 구간에서만 건너뛰는 지금 방식이 더 짧다.
