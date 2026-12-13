# Edge T2x-R: 경계 화소에만 T2x-R resolve를 거는 구성 (2026-12-13, 작성 중)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. Adaptive SMAA와 temporal 구성의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

## 목적

연구의 temporal 축은 TSCMAA의 edge-selective 생각을 SMAA에 옮겨 경계에만 temporal을 걸고 나머지 화소에는 걸지 않아 고스팅을 막는 것이다. 데모의 `Improved`(선택 경로)는 움직이는 동안 jitter를 끄기 때문에 미세 이동에서 1x와 T2x 사이를 오가며 번쩍였다(`Docs/Final-SMAA-Demo-T2xR-Fast/micro-motion-ko.md`). T2x-R Fast는 이 문제를 피했지만 선택이 없는 화면 전체 T2x-R이라 연구 목적과 맞지 않았다. Edge T2x-R은 T2x-R Fast의 합친 resolve를 그대로 쓰되 경계 화소에서만 resolve하고 jitter는 매 프레임 켠다.

## 구현

브랜치 `experiment/final-smaa-demo-edge-t2xr`(T2x-R Fast 8f429d9에서 분기).

- `FusedT2xReprojection.hlsl`의 `FUSED_EDGE_SELECTIVE 1` 변형이다. neighborhood blending 픽셀 셰이더가 공간 결과를 history(SV_TARGET1)에 쓰고 출력(SV_TARGET0)은 선택 화소에서만 ④와 같은 resolve 결과, 나머지에서는 공간 결과다.
- 선택은 현재 SMAA 경계와 카메라 재투영한 이전 프레임 경계(두 jitter 위상)의 합집합이다. `EDGE_SELECT_SIDES 2`는 경계 플래그가 있는 화소와 그 반대쪽 화소(오른쪽 화소의 왼쪽 경계, 아래 화소의 위쪽 경계)를 고른다. `EDGE_SELECT_SIDES 3`은 경계 화소의 3×3 주변을 고른다.
- 이전 경계는 선택 경로와 같은 방식으로 raw edge 텍스처를 핑퐁해 t10에서 읽는다. 현재 경계는 neighborhood 패스에 이미 묶인 edgesTex(t8)를 읽는다.
- 데모의 Temporal 방식 다섯째 `Edge T2x-R`(R 키). 검증 모드 O-ER/A-ER(양쪽 화소), O-ER3/A-ER3(3×3).
- FXC instruction slots: T2x-R Fast 63, O-ER 110, O-ER3 204.
- 검증 harness 수정 두 가지. 자동 측정 중에는 데모 단축키를 무시한다(숨김 창이 키보드 포커스를 가져가 Minecraft 미세 이동 캡처 두 번에서 측정 중 모드가 바뀌었다). 미세 이동 캡처에도 IMPROVED_SMAA_ONLY 필터가 적용되게 했다.

## 미세 이동 캡처 결과

조건은 `micro-motion-ko.md`와 같다(480프레임, 1000 FPS 자유 비행 입력 재현). 캡처는 Bistro `C:/SMAAResearchCaptures/c42/er3-micro-bistro/micro/bistro/20261213_161827`, Minecraft `C:/SMAAResearchCaptures/c42/er3-micro-minecraft/micro/minecraft/20261213_162717`이다. 첫 O-ER 캡처(Bistro `D:/SMAAResearchCaptures/c41/er1-micro-bistro/.../20261213_152913`, Minecraft `.../er1-micro3-minecraft/.../20261213_155504`)의 O-ER 수치는 아래와 같다.

16프레임 평균(약 1000 FPS 화면 모형)

| 장면 | 모드 | 움직일 때 오차 | 움직일 때 흔들림 | 정지 오차 | 정지 흔들림 |
|---|---|---:|---:|---:|---:|
| Bistro | O-T2X-R(④) | 0.4689 | 0.4650 | 0.5590 | 0.0048 |
| Bistro | O-SEL(Improved) | 0.4968 | 0.5328 | 0.5571 | 0.0495 |
| Bistro | O-ER | 0.4840 | 0.4521 | 0.6004 | 0.0021 |
| Minecraft | O-T2X-R(④) | 0.5708 | 0.5720 | 0.7261 | 0.0053 |
| Minecraft | O-SEL(Improved) | 0.5501 | 0.5893 | 0.7228 | 0.0548 |
| Minecraft | O-ER | 0.5641 | 0.5613 | 0.7215 | 0.0038 |

ROI(Bistro 1200,576 난간, Minecraft 1352,776)에서는 O-ER의 오차와 흔들림이 ④와 거의 같았고 Improved보다 낮았다.

프레임 단위로 보면 비선택 화소가 jitter 때문에 정지 중에도 매 프레임 번갈아 바뀌었다. 연속 프레임 변화가 8단계를 넘는 화소 비율(f441~471 정지, f301~331 이동 평균)은 아래와 같다.

| 장면 | 구간 | ④ | O-ER | O-ER3 | O-SEL |
|---|---|---:|---:|---:|---:|
| Bistro | 정지 | 0% | 2.094% | 1.802% | 0% |
| Bistro | 이동 | 0.828% | 1.351% | 1.177% | 0.601% |
| Minecraft | 정지 | 0% | 0.644% | 0.208% | 0% |
| Minecraft | 이동 | 6.541% | 7.476% | 6.696% | 5.235% |

Bistro 정지 구간 밝기 4배 시트(`D:/SMAAResearchCaptures/c41/sheets/er1/bistro_still_window_f440-445_gain4.png`, ROI 600,260,96,64, 4배 nearest, 보정 영상)에서 O-ER은 가로등 몸체 왼쪽 아래 모서리와 창턱 사선 계단이 짝수·홀수 프레임에서 다른 모양으로 번갈아 보였다. O-FR(④와 같은 출력)은 여섯 프레임 내내 같았다. 번갈아 바뀌는 화소의 위치 지도(`bistro_still_alt_overlay.png`)에서 이 화소는 줄 조명, 바닥 반사광, 창틀 세로선, 모서리 대각선 이웃에 모여 있었다. 3×3 확장은 모서리 쪽을 일부 줄였지만 경계 문턱보다 대비가 낮은 바닥 반사광 같은 세부는 남았다.

16프레임 평균 모형에서 Bistro 정지 오차가 ④보다 약 0.04 컸던 것은 지표의 양자화 효과였다. f449~464 블록에서 O-ER과 O-FR의 16프레임 평균 영상 차이는 최대 0.6단계, 평균 0.29단계였다. O-FR은 매 프레임 같은 8비트 값을 내고 SS-REF도 8비트라 평균이 같은 격자 위에 놓이지만 O-ER은 두 8비트 값의 평균이라 격자 사이에 놓인다.

3×3 확장은 16프레임 평균 지표를 O-ER과 0.002 안쪽으로만 바꿨다.

## 이동·정지 240프레임 캡처

조건은 데모 비행 경로(정지 60, 이동 120, 정지 60, 고정 60 Hz)다. 캡처 Bistro `C:/SMAAResearchCaptures/c42/er3-cap-bistro/capture/bistro/20261213_163354`, Minecraft `C:/SMAAResearchCaptures/c42/er3-cap-minecraft/capture/minecraft/20261213_163846`. 시트는 `C:/SMAAResearchCaptures/c42/sheets/`에 있다.

Bistro 이동 구간 f100~105(ROI 944,816,96,64, 4배 nearest, O-ER과 O-FR 차이가 가장 큰 64×64 블록, 바닥 돌)를 직접 열어 봤다. O-ER과 O-ER3은 ④보다 붉고 푸른 반사광 반짝임 점이 많았고 O-1X와 ④의 중간 정도였다. 경계로 잡히지 않는 반사광 세부가 선택에서 빠진 결과다. 정지 전환 f178~183(ROI 1712,624)은 너무 어두워 원본 시트로 차이를 판단하지 못했다.

## jitter 세부 선택(O-ERD)

경계 문턱보다 대비가 낮은 세부는 SMAA 경계로 잡히지 않아 정지 중에도 두 jitter 위상 사이를 오갔다. O-ERD는 경계 양쪽 화소에 더해 이전 프레임 색이 현재 색과 문턱(제곱근 공간 3/255) 이상 다르고 현재 입력 3×3 색 범위(1/255 여유) 안에 있는 화소도 고른다(`EDGE_SELECT_DETAIL 1`, edba5c0). 다른 jitter 위상은 같은 표면을 반 화소 옆에서 본 것이라 색이 현재 이웃 범위 안에 들고, 가려졌다 드러난 표면은 대개 범위를 벗어나 선택되지 않는다. FXC instruction slots는 204였다.

미세 이동 캡처는 Bistro `C:/SMAAResearchCaptures/c42/erd-micro-bistro/micro/bistro/20261213_164334`, Minecraft `C:/SMAAResearchCaptures/c42/erd-micro-minecraft-try2/micro/minecraft/20261213_165247`다(Minecraft 첫 시도는 기존 시작 직후 종료 0xC0000409로 끝나 다시 실행했다). O-ER, O-FR, ④ 출력은 앞 캡처와 같은 값이었다.

연속 프레임 변화가 8단계를 넘는 화소 비율은 Bistro 정지 0.144%(O-ER 2.094%), 이동 0.900%(④ 0.828%), Minecraft 정지 0.131%(O-ER 0.644%), 이동 6.665%(④ 6.541%)였다. 정지 중 O-FR과 같은 화소 비율은 Bistro 61.0%(O-ER 54.3%)였다. 창문 ROI 600,260,96,64의 정지 구간에서는 8단계를 넘는 화소가 O-ER 1.742%에서 O-ERD 0.016%로 줄었다.

밝기 4배 시트 `C:/SMAAResearchCaptures/c42/sheets/bistro_micro_still_window_f440-445_gain4.png`(보정 영상)에서 O-ER의 창턱 사선 계단과 가로등 모서리는 짝수·홀수 프레임에서 모양이 바뀌었고 O-ERD는 여섯 프레임 내내 같은 모양이었다. 남은 변화는 화면 오른쪽 아래 먼 바닥 돌(ROI 1472,600,96,64, `bistro_micro_still_lights_f440-445_gain4.png`)에 모였다. 원본 시트는 너무 어두워 판단하지 못했고 밝기 4배 시트에서 O-ER보다 훨씬 약하지만 O-ERD에도 프레임 사이 바뀌는 점이 남았다. 이 화소는 다른 위상 색이 현재 3×3 범위를 중앙값 1.7/255, 상위 25% 4.4/255 이상 벗어나 세부 판정에서 빠졌다(출력 영상으로 추정한 값이며 셰이더는 AA 전 입력 색으로 판정한다).

## 시간 smoke(1회, 240프레임)

창 모드 smoke 보고서 Bistro `Projects/CMAA2/AutoBench/20261213_170303`, Minecraft `20261213_170422`(Minecraft는 시작 직후 종료 두 번 뒤 세 번째에 통과). AA 시간(x:SMAA)의 ④ 대비 변화는 아래와 같았다. 1회 측정이라 정식 측정으로 다시 확인해야 한다.

| 모드 | Bistro | Minecraft |
|---|---:|---:|
| O-FR | −18.06% | −12.89% |
| O-ER | −11.70% | −6.11% |
| O-ER3 | +15.63% | +9.52% |
| O-ERD | +3.80% | +4.56% |
| A-FR | −23.09% | −17.48% |
| A-ER | −17.05% | −10.97% |
| A-ERD | −1.51% | −0.08% |

경계 양쪽 선택(O-ER)은 ④보다 빨랐지만 화면 전체 resolve를 합친 O-FR보다는 느렸다. 합친 resolve는 점 샘플 하나와 몇 개 연산이라 싸고, 경계 판정의 텍스처 읽기와 분기 비용이 아낀 resolve보다 컸다. 3×3 확장과 세부 선택은 ④보다 느려 이 형태로는 채택하지 않았다.

## 더 싼 세부 판정(O-ERD5, O-ERDB)

세부 판정의 3×3 읽기 아홉 번이 O-ERD를 ④보다 느리게 만들었다. 812fcb7에서 두 변형을 더했다. O-ERD5는 범위를 중심과 상하좌우 네 화소로 좁혔다(`EDGE_DETAIL_RANGE 5`, 172 slots). O-ERDB는 범위 검사를 빼고 차이가 3/255에서 32/255(제곱근 공간) 사이인 화소를 골랐다(`EDGE_DETAIL_RANGE 0`, 124 slots). history는 직전 공간 결과라 잘못 고른 화소도 다른 표면 한 프레임을 최대 0.5 가중치로 섞는 데서 끝난다.

smoke 보고서 Bistro `20261213_170807`, Minecraft `20261213_170907`의 ④ 대비 AA 시간은 O-ERD5 −2.02%/−0.09%, O-ERDB −7.00%/−4.58%, A-ERD5 −7.36%/−4.99%, A-ERDB −12.55%/−9.45%였다. 같은 실행의 O-ER은 −12.36%/−6.46%, O-ERD는 +3.28%/+3.97%로 앞 smoke와 1%포인트 안쪽에서 같았다.

미세 이동 캡처 Bistro `C:/SMAAResearchCaptures/c42/erd2-micro-bistro/micro/bistro/20261213_171002`, Minecraft `C:/SMAAResearchCaptures/c42/erd2-micro-minecraft/micro/minecraft/20261213_171820`에서 연속 프레임 변화가 8단계를 넘는 화소 비율은 아래와 같았다.

| 장면 | 구간 | ④ | O-ER | O-ERD | O-ERD5 | O-ERDB |
|---|---|---:|---:|---:|---:|---:|
| Bistro | 정지 | 0% | 2.094% | 0.144% | 0.253% | 0.004% |
| Bistro | 이동 | 0.828% | 1.351% | 0.900% | 0.942% | 0.852% |
| Minecraft | 정지 | 0% | 0.644% | 0.131% | 0.239% | 0.038% |
| Minecraft | 이동 | 6.541% | 7.476% | 6.665% | 6.838% | 6.658% |

밝기 4배 시트 `C:/SMAAResearchCaptures/c42/sheets/bistro_micro_still_floor_erdb_f440-445_gain4.png`(ROI 1472,600,96,64, 보정 영상)에서 O-ERDB의 먼 바닥 돌은 여섯 프레임 내내 같은 모양이었고 ④와 비슷했다. O-ERD5는 짝수·홀수 프레임 모양이 달랐다.

O-ERDB가 고른 화소의 출력은 ④와 같은 resolve 결과이고 나머지 화소는 history를 쓰지 않는다. 그래서 화소마다 보면 ④보다 history를 더 많이 섞는 곳이 없다.

이동·정지 240프레임 캡처 Bistro `C:/SMAAResearchCaptures/c42/erd2-cap-bistro/capture/bistro/20261213_172413`, Minecraft `C:/SMAAResearchCaptures/c42/erd2-cap-minecraft/capture/minecraft/20261213_172717`에서 O-ERDB와 ④의 차이가 가장 큰 64×64 블록도 여섯 프레임 평균 차이가 0.72단계(이동 f100~105)와 0.63단계(정지 전환 f178~183)였다. 정지 구간 f201~230에서 8단계를 넘게 바뀌는 화소는 O-ER 2.149%, O-ERDB 0.007%였다. 원본 시트 `bistro_cap_erdb_move_f100-105.png`(난간 ROI 1200,576)에서 O-ERDB의 가는 난간선은 ④처럼 이어졌고 O-1X처럼 끊긴 흰 조각은 없었다. `bistro_cap_erdb_stop_f179-184.png`(ROI 600,260 지붕선)에서도 O-ERDB의 사선 계단은 ④와 같은 모양이었고 잔상은 보이지 않았다.

16프레임 평균 모형(분석 `C:/SMAAResearchCaptures/c42/analysis/erd2_micro_*/b16`)의 전체 화면 값은 아래와 같았다(움직일 때 오차, 움직일 때 흔들림, 정지 오차, 정지 흔들림).

| 장면 | ④ | O-ER | O-ERDB | A-ERDB |
|---|---|---|---|---|
| Bistro | .4689 .4650 .5590 .0048 | .4840 .4521 .6004 .0021 | .4849 .4572 .5966 .0025 | .4801 .4534 .5910 .0025 |
| Minecraft | .5708 .5720 .7261 .0053 | .5641 .5613 .7215 .0038 | .5665 .5646 .7210 .0040 | .5657 .5638 .7197 .0040 |

O-ERDB의 움직일 때 흔들림은 두 장면 모두 ④보다 낮았다. 움직일 때 오차는 Bistro에서 ④보다 0.016 컸고 Minecraft에서 0.004 작았다. Bistro 정지 오차가 ④보다 큰 것은 앞에서 본 8비트 양자화 효과와 같은 종류다.

## 정식 시간 측정

전체 화면, 300 warm-up, 4,800프레임×6회(회마다 mode 순서 반전), GPU idle 대기 뒤 실행했다. Bistro 보고서는 `Projects/CMAA2/AutoBench/20261213_173055`이다. Minecraft 첫 측정은 시작 직후 종료(0xC0000409)가 세 번 연속 나서 다시 실행했다.

Bistro AA 시간(x:SMAA)의 ④ 대비 변화와 95% 구간

| 모드 | 전체 | 이동 | 정지 |
|---|---:|---:|---:|
| O-FR | −18.22% [−18.38, −18.06] | −11.56% | −25.30% |
| O-ER | −12.04% [−12.32, −11.75] | −7.05% | −17.33% |
| O-ERDB | −6.87% [−7.19, −6.55] | −1.67% | −12.38% |
| A-T2X-R | −5.38% [−5.67, −5.09] | −5.32% | −5.44% |
| A-FR | −23.66% [−23.93, −23.38] | −16.93% | −30.80% |
| A-ER | −17.55% [−17.87, −17.23] | −12.51% | −22.91% |
| A-ERDB | −12.39% [−12.73, −12.06] | −7.14% | −17.97% |

WholeFrame 변화는 모두 −1.0%~0% 사이였다.

Minecraft 보고서는 `Projects/CMAA2/AutoBench/20261213_174434`(네 번째 실행에서 통과)이다.

| 모드 | 전체 | 이동 | 정지 |
|---|---:|---:|---:|
| O-FR | −13.01% [−13.21, −12.80] | −8.15% | −18.99% |
| O-ER | −6.65% [−6.92, −6.37] | −2.49% | −11.76% |
| O-ERDB | −4.70% [−5.02, −4.38] | −0.84% | −9.45% |
| A-T2X-R | −4.49% [−4.81, −4.17] | −4.64% | −4.30% |
| A-FR | −17.53% [−17.74, −17.33] | −12.77% | −23.40% |
| A-ER | −11.19% [−11.46, −10.93] | −7.15% | −16.17% |
| A-ERDB | −9.37% [−9.73, −9.01] | −5.67% | −13.93% |

WholeFrame 변화는 −0.9%~−3.4%였다.

## 정리

O-ERDB는 SMAA 경계 양쪽 화소와 jitter로 바뀌는 낮은 대비 세부에만 temporal resolve를 걸었고, 두 장면 모두 ④보다 AA 시간이 짧았다(Bistro −6.87%, Minecraft −4.70%, A-ERDB −12.39%, −9.37%). 이동 구간만 보면 O-ERDB는 −1.67%, −0.84%로 ④와 거의 같았다. 정지 중 번갈아 바뀌는 화소는 O-ER의 2.09%, 0.64%에서 0.004%, 0.038%로 줄었다. 16프레임 평균 모형과 원본 프레임에서 ④와 비슷했고 잔상은 보이지 않았다.

같은 fused resolve를 화면 전체에 거는 O-FR이 O-ERDB보다 Bistro 11.4%포인트, Minecraft 8.3%포인트 빨랐다. fused resolve는 점 샘플 하나라 싸서, 화소를 고르는 비용이 아낀 resolve 비용보다 컸다. 따라서 이 구성에서 경계 선택은 시간을 줄이지 않았고, 화면 전체에 history를 섞지 않는다는 연구 목적을 지키는 대가로 O-FR보다 시간이 늘었다.

데모의 Temporal 방식 `Edge T2x-R`(R 키)은 O-ERDB 선택(edgeVariant 4)을 쓴다.

## 한계

- 데모 장면에는 움직이는 물체가 없어 물체 잔상은 확인하지 못했다. O-ERDB가 고른 화소는 ④와 같은 resolve를 받으므로 화소마다 ④보다 history를 더 섞지 않지만, 물체 움직임 velocity가 없는 것은 ④와 같다.
- 세부 판정 문턱 3/255와 상한 32/255(제곱근 공간)는 sweep 없이 정한 값이다.
- 시간은 RTX 3060 Ti, 1920×1017(데모 창 기준) 한 GPU의 결과다.

## 커밋

- 101704c Edge T2x-R(경계 양쪽 선택), 19b5ebc 자동 측정 중 단축키 무시
- edba5c0 3×3 확장과 3×3 범위 세부 선택
- 812fcb7 십자 범위와 차이 범위 세부 선택
- 이 문서와 데모 기본값 커밋
