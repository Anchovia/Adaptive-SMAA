# A-ERSP-OV 선택 화소에 누적 history 쓰기 (2026-12-14)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. Adaptive SMAA와 temporal 구성의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

## 목적

논문 최종 구성 A-ERSP-OV(Adaptive SMAA 1% 단계 + Edge T2x-R 선택 규칙 5 + 강체 물체 velocity)는 ④처럼 선택된 화소에 이전 프레임의 공간 결과만 섞는다. history가 두 프레임만 담으므로 Minecraft 돌 이음매 같은 1화소 선은 ④, 1X와 마찬가지로 이동 중 위아래 조각이 프레임마다 번갈아 나타났다. 이전 최종 조합 A+선택 경로+Cross5는 이전 출력을 누적한 history를 써서 같은 선을 끊김 없이 그렸다. 이 브랜치에서 A-ERSP-OV의 선택 화소에 누적 history를 쓰면 얇은 선이 이어지는지, 그 대가로 흐림, 잔상, 시간이 얼마나 늘어나는지 확인했다.

## 방법

브랜치 `experiment/aersp-ov-thin-line-history`(19f01b5에서 분기), 구현 ad7f999. 선택 규칙 10과 11을 더했다.

- 카메라가 움직이는 프레임과 멈춘 뒤 두 프레임에서 선택된 화소는 이전 출력(누적 history)을 재투영 좌표에서 Catmull-Rom 5-tap으로 읽어 섞는다. 섞는 식은 A+선택 경로+Cross5와 같은 제곱 공간 혼합 `sqrt(lerp(c², h², w))`다.
- 규칙 10(A-ERSP-OV-AC)은 history 비중을 `0.8 × saturate(1 − sqrt(Δ) × SMAA_REPROJECTION_WEIGHT_SCALE)`로 둔다. Δ는 재투영 위치 주변 십자 5화소에서 현재 velocity 길이와 이전 프레임 velocity 길이의 차이 중 최댓값이다(Cross5). 이전 velocity는 velocity 텍스처 두 장을 번갈아 써서 복사 없이 읽는다.
- 규칙 11(A-ERSP-OV-A8)은 비중을 0.8로 고정한다. velocity로 history를 거르지 않을 때의 대조군이다.
- 선택 화소, SMAA T2x jitter, 강체 물체 velocity는 A-ERSP-OV와 같다. 선택되지 않은 화소는 공간 결과를 그대로 낸다.
- 카메라가 서 있는 프레임(t, t−1, t−2 카메라가 같음)은 규칙 5의 같은 위상 검사 셰이더를 그대로 쓰고, 그 출력을 누적 텍스처에도 쓴다. 그래서 누적 history는 항상 화면에 나간 영상이다.
- 누적 텍스처 두 장은 번갈아 쓰고 렌더 타깃 하나를 더해 같은 패스에서 쓴다. 복사 패스는 없다. history가 처음이거나 초기화된 프레임에는 이전 프레임 공간 결과를 대신 읽는다.

FXC로 규칙 4와 5 셰이더를 변경 전후에 컴파일해 바이트 단위로 같음을 확인했다. ERSP와 ERSP-OV의 출력은 바뀌지 않는다.

## 조건

캡처는 `-improvedSmaaCapture`에서 IMPROVED_SMAA_ONLY를 SS-REF, A-1X, O-T2X-R, A-SEL, A-ERSP-OV, A-ERSP-OV-AC, A-ERSP-OV-A8로 두고 네 장면을 한 번씩 찍었다(`D:/SMAAResearchCaptures/c50/run_all.ps1`). A+선택 경로+Cross5는 같은 시간축의 c37 캡처(`D:/SMAAResearchCaptures/c37/sjh/capture/<장면>/20261212_*`)를 썼다.

| 장면 | 캡처 |
|---|---|
| Bistro | `D:/SMAAResearchCaptures/c50/cap-bistro-try1/capture/bistro/20261214_052958` |
| Minecraft | `D:/SMAAResearchCaptures/c50/cap-minecraft-try1/capture/minecraft/20261214_053320` |
| Bistro 카메라+스쿠터 | `D:/SMAAResearchCaptures/c50/cap-bistro-object-cam-try1/capture/bistro-object-cam/20261214_053617` |
| Bistro 스쿠터(카메라 정지) | `D:/SMAAResearchCaptures/c50/cap-bistro-object-try1/capture/bistro-object/20261214_054127` |

네 실행 모두 한 번에 통과했고 실행 전후 CMAA2 프로세스는 0개였다. 분석은 `Tools/Validation/analyze_aersp_ov_thin_line.py`, 결과는 `D:/SMAAResearchCaptures/c50/analysis/`의 `thin-line-camera.json`, `thin-line-oc.json`, `thin-line-bo.json`이다.

- 기준 영상은 SS-REF(2배 해상도, 3×3 subpixel, 8×MSAA 공간 기준)다. PSNR, SSIM, MAE는 전체 화면 RGB 값이다.
- 잔상 화소는 1X와 채널 최댓값으로 24 넘게 다르고 기준 영상 오차가 1X 오차보다 24 넘게 큰 화소 수다(프레임 평균).
- 얇은 선 영역(x, y, 폭, 높이): Bistro 의자 다리 (1230,582,128,88), 난간 (1200,576,96,64), 지붕 (600,260,96,64), Minecraft 돌 이음매 (956,524,64,96), 잎 (7,718,128,88), 블록 (1352,776,96,64), 카메라+스쿠터 장면의 스쿠터 (1050,600,150,140).
- 선명도는 영역 안 luma Sobel 기울기 평균을 기준 영상의 같은 값으로 나눈 값이다. 1보다 작으면 기준보다 흐리다.
- 시간 변화는 영역 안 인접 프레임 luma 차이 평균에서 기준 영상의 같은 값을 뺀 값이다. 양수는 기준보다 깜빡임이 많고 음수는 기준보다 변화가 작다(흐림이나 지연).
- 카메라 경로 구간은 이동 f60~179, 전환 f180~209, 정지 안정 f220~239다. 카메라+스쿠터 장면의 가장 빠른 구간은 f75~105다.

## 검증

- O-T2X-R과 A-ERSP-OV는 세 카메라 장면 모두 c45 캡처와 240프레임이 바이트 단위로 같았다. 정지 카메라 스쿠터 장면도 240프레임이 같았다.
- AC와 A8은 세 카메라 장면에서 f0, f2~60, f182~239가 A-ERSP-OV와 바이트 단위로 같았다. 다른 프레임은 이동 구간 f61~181과 history 한 장만 있는 f1이다. 정지 프레임에서 누적 텍스처에 쓰는 것이 출력을 바꾸지 않았다.
- 정지 카메라 스쿠터 장면에서 AC와 A8은 f1을 뺀 239프레임이 A-ERSP-OV와 같았다. 이 장면에서는 처음 두 프레임 뒤로 같은 위상 검사 셰이더만 쓰기 때문이다.

## 카메라 경로 결과

이동 구간 f60~179, 전체 화면

| 장면 | 방식 | PSNR | SSIM | 잔상 화소 |
|---|---|---:|---:|---:|
| Bistro | 1X | 39.688 | 0.9857 | 0 |
| | ④ T2x-R | 40.391 | 0.9857 | 1,468 |
| | A-ERSP-OV | 40.302 | 0.9843 | 1,477 |
| | A-ERSP-OV-AC | 41.093 | 0.9858 | 1,716 |
| | A-ERSP-OV-A8 | 39.527 | 0.9836 | 3,327 |
| | A+선택 경로+Cross5 | 40.880 | 0.9872 | 612 |
| Minecraft | 1X | 34.773 | 0.9822 | 0 |
| | ④ T2x-R | 34.424 | 0.9720 | 7,897 |
| | A-ERSP-OV | 34.402 | 0.9716 | 7,796 |
| | A-ERSP-OV-AC | 34.963 | 0.9714 | 6,793 |
| | A-ERSP-OV-A8 | 32.385 | 0.9542 | 28,766 |
| | A+선택 경로+Cross5 | 35.974 | 0.9825 | 2,418 |

- AC는 이동 구간 PSNR이 A-ERSP-OV보다 Bistro 0.79 dB, Minecraft 0.56 dB 높았고 ④보다 0.70 dB, 0.54 dB 높았다. Bistro에서는 A+선택 경로+Cross5보다도 0.21 dB 높았고 Minecraft에서는 1.01 dB 낮았다.
- A8은 두 장면 모두 A-ERSP-OV보다 낮았고 Minecraft 잔상 화소가 3.7배였다. velocity로 거르지 않은 누적 history는 쓸 수 없었다.
- 전환 구간 f180~209 PSNR은 AC가 Bistro 41.591, Minecraft 36.178로 A-ERSP-OV(41.560, 36.156)와 거의 같았다. 정지 안정 구간은 바이트 단위로 같으므로 A-ERSP-OV와 값이 같다(Bistro 41.677, Minecraft 36.316, ④ 41.864, 36.385).

이동 구간 얇은 선 영역(PSNR / 선명도 / 시간 변화)

| 영역 | 1X | ④ | A-ERSP-OV | AC | A8 | A+선택 경로+Cross5 |
|---|---|---|---|---|---|---|
| Bistro 의자 다리 | 27.02 / 1.079 / +1.50 | 29.82 / 0.955 / +1.25 | 29.80 / 0.957 / +1.36 | 31.61 / 0.899 / +0.96 | 31.79 / 0.876 / +0.35 | 28.33 / 1.027 / +0.50 |
| Bistro 난간 | 28.07 / 1.038 / +1.14 | 30.81 / 0.947 / +1.05 | 30.79 / 0.949 / +1.21 | 32.73 / 0.881 / +0.73 | 32.93 / 0.843 / +0.18 | 29.42 / 0.979 / +0.38 |
| Bistro 지붕 | 49.07 / 1.025 / +0.03 | 47.99 / 0.997 / −0.01 | 47.90 / 1.010 / +0.01 | 48.34 / 1.012 / +0.00 | 46.74 / 0.991 / −0.02 | 49.41 / 1.019 / +0.02 |
| Minecraft 돌 이음매 | 37.08 / 1.053 / +0.53 | 37.55 / 0.948 / +0.15 | 37.26 / 0.950 / +0.22 | 38.22 / 0.887 / −0.18 | 37.54 / 0.875 / −0.25 | 39.41 / 0.988 / +0.05 |
| Minecraft 잎 | 34.54 / 1.021 / +1.86 | 35.35 / 0.924 / +1.13 | 35.34 / 0.923 / +1.15 | 35.98 / 0.887 / +0.12 | 34.15 / 0.865 / −0.75 | 36.63 / 0.962 / +0.21 |
| Minecraft 블록 | 26.31 / 1.001 / +1.17 | 26.22 / 0.894 / +0.22 | 26.20 / 0.894 / +0.26 | 27.16 / 0.841 / −1.23 | 26.31 / 0.807 / −1.77 | 28.03 / 0.906 / −0.68 |

- AC는 얇은 선 영역 여섯 곳 모두에서 A-ERSP-OV보다 PSNR이 높았다(0.43~1.94 dB). 깜빡임은 Bistro 의자 다리와 난간, Minecraft 잎에서 크게 줄었다.
- 대신 선명도가 A-ERSP-OV보다 0.04~0.07 낮아졌다(지붕 제외). Minecraft 돌 이음매와 블록은 시간 변화가 기준보다 작아졌다. 누적으로 흐려진 만큼이다.
- A+선택 경로+Cross5는 Minecraft 세 영역에서 AC보다 PSNR과 선명도가 모두 높았다. Bistro 의자 다리와 난간은 AC가 PSNR이 높고 A+선택 경로+Cross5가 더 선명했다.

## 카메라와 스쿠터가 함께 움직일 때

`bistro-object-cam`, 스쿠터 영역 (1050,600,150,140)

| 방식 | 이동 전체 PSNR | 이동 스쿠터 PSNR | 가장 빠른 구간 스쿠터 PSNR | 이동 잔상 화소 | 전환 전체 PSNR |
|---|---:|---:|---:|---:|---:|
| 1X | 39.683 | 42.831 | 41.278 | 0 | 39.236 |
| ④ T2x-R | 40.313 | 39.758 | 37.482 | 1,496 | 41.737 |
| A-ERSP-OV | 40.286 | 42.666 | 41.108 | 1,481 | 41.560 |
| A-ERSP-OV-AC | 41.064 | 42.869 | 41.132 | 1,721 | 41.591 |
| A-ERSP-OV-A8 | 39.489 | 41.363 | 38.816 | 3,351 | 41.541 |

- AC는 이동 구간 전체 PSNR이 A-ERSP-OV보다 0.78 dB 높았고 스쿠터 영역은 A-ERSP-OV와 같은 수준(+0.20 dB)이었다. 물체 velocity로 스쿠터 history를 옮기므로 누적해도 스쿠터가 두 겹이 되지 않았다.
- A8은 스쿠터 영역 PSNR이 A-ERSP-OV보다 1.30 dB 낮았다.

정지 카메라 스쿠터 장면(`bistro-object`)은 위 검증처럼 AC, A8이 A-ERSP-OV와 같은 출력이다. 스쿠터 영역 이동 구간 PSNR은 셋 다 34.267(④ 34.209)이다.

## 원본 프레임 직접 검사

비교 그림은 `D:/SMAAResearchCaptures/c50/analysis/sheets/`에 있다. 확대는 모두 nearest이고, 이름에 gain이 붙은 그림은 어두운 장면을 보려고 밝기를 2~3배 올린 진단용이다.

- Minecraft 돌 이음매 f124~133(`mc_seam_f124-133.png`, ×3), f127~130(`mc_seam_f127-130_x8.png`, ×8): 기준 영상은 위아래가 이어진 세로선이다. 1X, ④, A-ERSP-OV는 선이 위쪽 조각과 아래쪽 조각으로 끊겨 프레임마다 번갈아 나타났다(예: f127 위쪽만, f129 아래쪽만). AC는 열 프레임 모두 선이 위아래로 이어졌고, 기준보다 옅고 약간 넓었다. A+선택 경로+Cross5도 이어졌다. A8은 이어졌지만 가장 옅고 흐렸다.
- Bistro 의자 다리 f120~125(`bistro_chair_f120-125_gain3.png`), 난간 f100~105(`bistro_rail_f100-105_gain3.png`): ④와 A-ERSP-OV는 의자 다리가 점선처럼 끊기고 밝은 바닥에 튀는 화소가 보였다. AC는 다리가 이어지고 튀는 화소가 줄었으며 테두리는 조금 부드러워졌다.
- Bistro 창살 f76~79(`bistro_window_f76-79_x6.png`): AC의 잔상 화소가 늘어난 곳이다. 이전 위치가 겹쳐 보이는 상은 없었고, 고대비 창살이 A-ERSP-OV보다 조금 두껍고 흐렸다. 잔상 화소 증가는 이 흐림이다.
- Minecraft 이동 시작 f59~64(`mc_lowright_f59-64.png`, `mc_lowright_f61-64_final.png`): f60까지 화면 우하단을 덮던 녹색 면이 f61에 사라지며 흙 벽이 드러난다. ④, A-ERSP-OV, A+선택 경로+Cross5는 f61 한 프레임에만 녹색이 옅게 겹쳤다. AC는 f61~63 세 프레임 동안 녹색이 겹쳐 남았고 점점 옅어졌다. A8은 네 프레임 넘게 진하게 남았다. AC의 Minecraft f61~63 잔상 화소가 A-ERSP-OV보다 많았던 것이 이것이다. 원인은 확인하지 않았다. 첫 이동 프레임의 이전 velocity가 0이어서 Cross5가 드러난 영역을 거르지 못하고, 그 프레임 출력이 다음 프레임 history가 되는 것으로 보인다.
- Minecraft 잎 f85~90(`mc_leaf_f85-90.png`): f85까지 화면 왼쪽을 덮던 면이 f86에 사라진다. A8은 f86~90에 이전 면의 색이 잎 질감 위에 얼룩처럼 남았다. AC는 ④, A-ERSP-OV와 같아 보였다.
- 카메라+스쿠터 f88~93(`oc_scooter_f88-93_gain2.png`): ④와 A8은 앞바퀴와 받침대가 두 겹으로 보였다. A-ERSP-OV와 AC는 두 겹이 없었다.
- Minecraft 정지 안정 f230~235(`mc_seam_f230-235.png`), Bistro 지붕 전환 f178~183(`bistro_roof_f178-183_gain3.png`), Minecraft 블록 전환 f179~184(`mc_block_f179-184.png`): AC와 A-ERSP-OV의 차이는 보이지 않았다.

## 시간

AC의 AA 시간은 아직 재지 않았다. 2026-12-14 05:57에 `-improvedSmaaBenchmark`(O-T2X-R, A-ERSP-OV, A-ERSP-OV-AC, 장면 bistro, minecraft, bistro-object-cam, `D:/SMAAResearchCaptures/c50/run_timing.ps1`)를 시작했으나 Bistro 첫 실행 중 사용자 요청으로 멈췄다. 부분 결과는 쓰지 않는다. AC는 선택 화소에서 Catmull-Rom 5-tap(텍스처 읽기 다섯 번)과 Cross5 velocity 읽기 다섯 번을 더하고 렌더 타깃 하나를 더 쓴다. 이 비용이 A-ERSP-OV의 ④ 대비 절감(Bistro −6.06%, Minecraft −3.31%, `Docs/Edge-T2xR-Object-Velocity/readme-ko.md`) 안에 들어가는지가 채택 조건이다. 같은 스크립트를 다시 돌리면 된다.

## 판정

- A8(고정 0.8)은 탈락이다. 이동 구간 PSNR이 A-ERSP-OV보다 낮고, 드러난 영역과 움직이는 스쿠터에 잔상이 여러 프레임 남았다.
- AC는 품질 면에서 얇은 선 문제를 고쳤다. Minecraft 돌 이음매가 이동 중 끊기지 않고 이어졌고, 이동 구간 PSNR이 ④와 A-ERSP-OV보다 두 카메라 장면과 카메라+스쿠터 장면에서 모두 높았다. 정지 구간 출력은 A-ERSP-OV와 같다.
- AC에 남은 문제는 두 가지다. 얇은 선과 고대비 경계가 A-ERSP-OV보다 조금 흐려졌다(선명도 −0.04~−0.07). Minecraft 이동 시작 f61~63에서 드러난 영역에 이전 화면 색이 세 프레임 남았다(④와 A-ERSP-OV는 한 프레임).
- 채택 여부는 시간 측정 뒤에 정한다. ④보다 느리면 탈락이다. 빠르면 이동 시작 프레임의 잔상(첫 이동 프레임에서 누적 history 비중 낮추기 등)을 다음 단계에서 다룬다.
