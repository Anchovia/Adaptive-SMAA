# A-ERSP-OV 누적 history를 싸게 읽기 (2026-12-14)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. Adaptive SMAA와 temporal 구성의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

> **정정(2026-12-15):** 이 문서의 ④ 대비 AA 시간과 품질 비교는 Adaptive SMAA 모드(A-)를 원본 SMAA의 ④(O-T2X-R)와 비교한 값이라, 시간에는 Adaptive SMAA가 줄인 공간 처리 시간이 섞여 있다. temporal 처리 자체의 속도는 같은 공간 SMAA끼리 비교해야 한다. AVR을 탈락시킨 판정은 그대로다(A- 모드로도 이동 프레임이 ④보다 길었다). 판정에 쓴 A-ERSP-OV의 이동 프레임 절감 12.4 / 14.7 / 10.0 µs는 대부분 Adaptive SMAA의 공간 절감이고, 원본 SMAA에서 O-ERSP-OV가 이동 프레임에 ④보다 짧은 시간은 3.2 / 2.6 / −0.2 µs다. 같은 공간 SMAA로 잰 결과는 `validation/aersp-ov-avlg32`의 `Docs/AERSP-OV-AVLG32-Validation/readme-ko.md`를 따른다.

## 목적

`experiment/aersp-ov-thin-line-history`(문서 `Docs/AERSP-OV-Thin-Line-History/readme-ko.md`)의 A-ERSP-OV-AC는 A-ERSP-OV의 선택 화소에 누적 history를 섞어 Minecraft 돌 이음매와 Bistro 의자 다리 같은 얇은 선을 이동 중에도 이었다. 그러나 이동 프레임 AA 시간이 A-ERSP-OV보다 Bistro 26.6 µs, Minecraft 40.4 µs 길어 세 장면 모두 ④보다 8~10% 길었고, Minecraft 전체 AA 시간도 ④보다 1.13% 길어 탈락했다. 이동을 시작한 뒤 세 프레임 동안 사라진 물체가 남는 잔상도 있었다. 이 브랜치에서 누적 history를 읽는 비용을 줄이고 이동 시작 잔상을 없앴다.

## 방법

브랜치 `experiment/aersp-ov-history-cheap`(c0c245b에서 분기), 구현 00fae10. 선택 규칙 13~16과 셰이더 17을 더했다. 선택 화소, jitter, 강체 물체 velocity, 정지 프레임 처리(규칙 5의 같은 위상 검사, 출력은 누적 텍스처에도 씀)는 AC와 같다.

- 규칙 13(A-ERSP-OV-AV): history 비중을 ④의 resolve가 쓰는 velocity alpha로 정한다. 현재 공간 결과의 alpha(history 왕복 반올림 적용)와 이전 공간 결과의 재투영 위치 alpha로 `0.8 × saturate(1 − sqrt(Δ) × SMAA_REPROJECTION_WEIGHT_SCALE)`, Δ는 두 velocity 길이의 차이다. 이전 공간 결과는 차이 대역 검사가 이미 읽으므로 추가로 읽는 것은 누적 history의 Catmull-Rom 5-tap뿐이다. AC의 이전 velocity 텍스처와 Cross5 다섯 번 읽기, velocity 텍스처 교체가 없다.
- 규칙 14(A-ERSP-OV-AB): 규칙 13에서 누적 history를 bilinear 한 번으로 읽는다.
- 규칙 15(A-ERSP-OV-AVR)와 16(A-ERSP-OV-ABR): 13과 14에서 카메라가 멈춰 있다가 움직인 첫 프레임만 셰이더 17로 처리한다. 셰이더 17은 규칙 4처럼 이전 공간 결과와 ④의 비중으로 섞고, 누적 텍스처에는 출력 대신 공간 결과를 쓴다.

이동 첫 프레임은 이전 프레임 velocity가 모두 0이다. 그래서 velocity 차이로는 앞 물체가 비켜 새로 드러난 화소를 가려낼 수 없다. ④는 다음 프레임 history가 공간 결과라 이 잘못이 한 프레임에 끝나지만, 누적 history는 0.8씩 줄며 여러 프레임 남는다. 규칙 15와 16은 첫 프레임 출력을 ④와 같게 두고 다음 프레임부터 드러난 화소가 없는 history로 누적을 시작한다.

## 조건

캡처는 `-improvedSmaaCapture`에서 두 번 찍었다. 실행 전후 CMAA2 프로세스는 0개였고 모든 실행이 한 번에 통과했다.

- c51(`D:/SMAAResearchCaptures/c51/run_all.ps1`, 15:12 빌드): SS-REF, A-1X, O-T2X-R, A-ERSP-OV, A-ERSP-OV-AC, A-ERSP-OV-AV, A-ERSP-OV-AB. 네 장면.
- c52(`D:/SMAAResearchCaptures/c52/run_all.ps1`, 00fae10 빌드): SS-REF, A-1X, O-T2X-R, A-ERSP-OV, A-ERSP-OV-AV, A-ERSP-OV-AB, A-ERSP-OV-AVR, A-ERSP-OV-ABR. 카메라가 움직이는 세 장면. 카메라가 서 있는 스쿠터 장면에서는 규칙 15와 16이 13, 14와 같으므로 찍지 않았다.

| 장면 | c51 | c52 |
|---|---|---|
| Bistro | `c51/cap-bistro-try1/capture/bistro/20261214_151306` | `c52/cap-bistro-try1/capture/bistro/20261214_152738` |
| Minecraft | `c51/cap-minecraft-try1/capture/minecraft/20261214_151625` | `c52/cap-minecraft-try1/capture/minecraft/20261214_153226` |
| Bistro 카메라+스쿠터 | `c51/cap-bistro-object-cam-try1/capture/bistro-object-cam/20261214_151919` | `c52/cap-bistro-object-cam-try1/capture/bistro-object-cam/20261214_153639` |
| Bistro 스쿠터(카메라 정지) | `c51/cap-bistro-object-try1/capture/bistro-object/20261214_152239` | |

경로는 모두 `D:/SMAAResearchCaptures/` 아래다. 분석은 `Tools/Validation/analyze_aersp_ov_thin_line.py --modes ...`(23f268f), 결과는 `c51/analysis/`와 `c52/analysis/`의 `thin-line-camera.json`, `thin-line-oc.json`(c51은 `thin-line-bo.json`도)이다. 지표와 영역, 구간은 `Docs/AERSP-OV-Thin-Line-History/readme-ko.md`와 같다. 기준 영상은 SS-REF(2배 해상도, 3×3 subpixel, 8×MSAA 공간 기준)이고, 잔상 화소는 1X와 채널 최댓값으로 24 넘게 다르고 기준 영상 오차가 1X 오차보다 24 넘게 큰 화소 수의 프레임 평균이다.

## 검증

- O-T2X-R, A-ERSP-OV, AC는 c51의 네 장면 모두 이전 캡처(O-T2X-R과 A-ERSP-OV는 c45, AC는 c50)와 240프레임이 바이트 단위로 같았다.
- c52와 c51은 SS-REF를 뺀 모든 공통 모드(1X, O-T2X-R, A-ERSP-OV, AV, AB)가 세 장면에서 240프레임 모두 같았다. 규칙 15~17을 더해도 13과 14의 출력은 바뀌지 않았다. SS-REF는 Bistro와 카메라+스쿠터 장면에서 163, 180프레임이 달랐다. Bistro 기준 영상은 원래 비트 단위로 반복되지 않는다.
- AVR과 AV는 세 장면 모두 f0~60과 f182~239가 같고 f61~181만 달랐다. ABR과 AB도 같은 범위에서만 달랐다(Minecraft는 f61~116에서만 달랐다).
- 카메라가 서 있는 스쿠터 장면에서 AC, AV, AB는 history 한 장만 있는 f1을 뺀 239프레임이 A-ERSP-OV와 바이트 단위로 같았다(c51).

## 카메라 경로 결과

이동 구간 f60~179, 전체 화면. AC는 c51, AVR과 ABR은 c52, 나머지는 두 캡처에서 같은 값이다.

| 장면 | 방식 | PSNR | SSIM | 잔상 화소 | 잔상 화소 최대 |
|---|---|---:|---:|---:|---:|
| Bistro | ④ T2x-R | 40.391 | 0.9857 | 1,468 | 1,989 |
| | A-ERSP-OV | 40.302 | 0.9843 | 1,477 | 1,986 |
| | AC | 41.093 | 0.9858 | 1,716 | 2,105 |
| | AV | 40.530 | 0.9849 | 2,409 | 2,836 |
| | AVR | 40.510 | 0.9849 | 2,412 | 2,836 |
| | AB | 39.615 | 0.9833 | 3,586 | 4,244 |
| | ABR | 39.607 | 0.9832 | 3,579 | 4,244 |
| Minecraft | ④ T2x-R | 34.424 | 0.9720 | 7,897 | 10,169 |
| | A-ERSP-OV | 34.402 | 0.9716 | 7,796 | 10,030 |
| | AC | 34.963 | 0.9714 | 6,793 | 14,144 |
| | AV | 34.523 | 0.9686 | 8,719 | 14,131 |
| | AVR | 34.524 | 0.9687 | 8,630 | 9,654 |
| | AB | 32.934 | 0.9483 | 16,229 | 17,930 |
| | ABR | 32.946 | 0.9484 | 16,084 | 17,930 |
| Bistro 카메라+스쿠터 | ④ T2x-R | 40.313 | 0.9852 | 1,496 | 2,020 |
| | A-ERSP-OV | 40.286 | 0.9842 | 1,481 | 2,002 |
| | AC | 41.064 | 0.9857 | 1,721 | 2,128 |
| | AV | 40.514 | 0.9848 | 2,410 | 2,851 |
| | AVR | 40.494 | 0.9848 | 2,413 | 2,851 |
| | AB | 39.610 | 0.9832 | 3,580 | 4,216 |
| | ABR | 39.602 | 0.9832 | 3,573 | 4,216 |

얇은 선과 경계 영역, 이동 구간 PSNR / 선명도

| 영역 | ④ | A-ERSP-OV | AC | AV | AVR |
|---|---:|---:|---:|---:|---:|
| Bistro 의자 다리 | 29.82 / 0.955 | 29.80 / 0.957 | 31.61 / 0.899 | 31.69 / 0.886 | 31.64 / 0.887 |
| Bistro 난간 | 30.81 / 0.947 | 30.79 / 0.949 | 32.73 / 0.881 | 32.78 / 0.859 | 32.73 / 0.860 |
| Minecraft 돌 이음매 | 37.55 / 0.948 | 37.26 / 0.950 | 38.22 / 0.887 | 37.95 / 0.879 | 37.95 / 0.879 |
| Minecraft 잎 | 35.35 / 0.924 | 35.34 / 0.923 | 35.98 / 0.887 | 35.62 / 0.875 | 35.62 / 0.875 |
| Minecraft 블록 | 26.21 / 0.894 | 26.19 / 0.894 | 27.16 / 0.841 | 26.61 / 0.819 | 26.57 / 0.821 |
| 카메라+스쿠터 장면 스쿠터 | 39.76 / 0.938 | 42.67 / 1.003 | 42.87 / 0.990 | 42.85 / 0.984 | 42.82 / 0.985 |

- AV는 얇은 선 영역 PSNR을 AC와 비슷하게 올렸다. 의자 다리와 난간은 AC와 0.08 dB 안이고, 돌 이음매와 잎, 블록은 AC보다 0.27~0.55 dB 낮지만 ④보다 0.27~0.40 dB 높다.
- 대신 AV는 AC보다 흐리고 잔상 화소가 많았다. 선명도가 AC보다 0.008~0.022 더 낮았고 잔상 화소는 Bistro 1.40배, Minecraft 1.28배였다. Minecraft 블록 영역의 시간 변화는 ④ +0.22, AC −1.23, AV −1.51로 기준 영상보다 변화가 작았다(흐림이나 지연). AV의 비중은 현재 화소와 history 위치 한 곳의 velocity 길이만 비교한다. AC의 Cross5는 history 위치 주변 다섯 화소 중 가장 크게 다른 값을 쓰므로 경계 근처 history를 더 많이 거른다.
- AB는 탈락이다. bilinear로 읽은 history가 매 프레임 다시 섞이며 흐림이 쌓였다. Minecraft 전체 PSNR이 ④보다 1.49 dB 낮고 잔상 화소는 2.1배, 블록 선명도는 0.682였다.
- AVR은 이동 구간 평균을 거의 바꾸지 않았다(전체 PSNR 차이 0.02 dB 안). 바뀐 곳은 이동 시작이다. Minecraft 잔상 화소 최대가 AV 14,131(f61, AC도 14,144)에서 9,654로 줄었다. f61은 A-ERSP-OV와 같은 8,961이고, f62와 f63은 AV 10,948, 10,263에서 AVR 7,982, 9,038이 됐다(④ 6,419, 5,428).
- 전환 구간 f180~209와 정지 안정 구간 f220~239는 모든 누적 변형이 A-ERSP-OV와 거의 같았다. 정지 안정 구간은 같은 셰이더라 값이 같다.

## 원본 프레임 직접 검사

비교 시트는 `D:/SMAAResearchCaptures/c52/analysis/sheets/`에 있다. 모두 nearest 확대이고, 파일 이름에 `gain3`가 붙은 것은 어두운 영역을 보이게 밝기를 3배로 올린 진단용 시트다.

- Minecraft 이동 시작(`mc_lowright_f60-64.png`, 영역 (1152,880,160,128), 2배): f60까지 화면 앞을 가리던 초록 면이 f61에 비켜 흙이 드러난다. ④, A-ERSP-OV, AVR은 f61 한 프레임에만 초록 기운이 남고 f62부터 흙만 보인다. AV는 f61~64 네 프레임 동안 초록 기운이 점점 옅어지며 남는다. AVR이 이 잔상을 없앴다.
- Minecraft 돌 이음매(`mc_seam_f124-133.png` 3배, `mc_seam_f127-130_x6.png` 6배, 영역 (956,524,64,96)): ④와 A-ERSP-OV는 이음매 위쪽과 아래쪽 조각이 프레임마다 번갈아 사라진다. AC와 AVR은 열 프레임 모두 선이 위아래로 이어진다. AVR의 선은 AC보다 조금 더 옅고 넓다.
- Bistro 의자 다리(`bistro_chair_f120-125.png`, 영역 (1230,582,128,88), 3배): ④와 A-ERSP-OV는 다리가 점선처럼 끊기고, AC와 AVR은 이어진 선으로 보이며 조금 부드럽다.
- AVR에서 늘어난 잔상 화소의 위치를 찾았다. f90, f100, f110에서 AVR에만 있는 잔상 화소는 Bistro 화면 가운데 창(x 960~1150, y 416~610)과 Minecraft 오른쪽 아래 잎 블록(x 1408~1760, y 800~1056)에 몰렸다. Bistro 창(`bistro_center_f98-103_gain3.png`, 영역 (960,448,160,128))에서는 빨간 창살이 ④보다 가늘고 옅게 번졌고 이중상은 없었다. Minecraft 잎(`mc_lowright_f98-103.png`, 영역 (1472,800,192,160), 2배)에서는 AVR의 잎 텍스처가 ④와 A-ERSP-OV보다 눈에 띄게 뭉개졌다. 화소 단위 잎 무늬가 흐려진 것으로, 잔상 화소 수와 블록 영역 선명도 0.821이 이 흐림을 반영한다.

## 시간

실행 파일은 00fae10으로 만든 것(SHA-256 `50DCA41B…83E25D9`)이다. `-improvedSmaaBenchmark`에서 IMPROVED_SMAA_ONLY를 O-T2X-R, A-ERSP-OV, A-ERSP-OV-AC, A-ERSP-OV-AVR로 두고 세 장면을 한 번씩 쟀다(`D:/SMAAResearchCaptures/c51/run_timing.ps1`, 실행 이름 `tav-Benchmark-<장면>-try1`). 조건은 `Docs/Edge-T2xR-Object-Velocity/readme-ko.md`와 같다. 보이는 테두리 없는 1920×1080 창, RTX 3060 Ti, 캡처와 같은 고정 60 Hz 시간축, warm-up 300프레임, 4,800프레임×6회(회마다 모드 순서를 뒤집음)다. AA 시간은 profiler `SMAA` 범위의 GPU 시간이고 카메라 velocity와 물체 velocity 패스를 포함한다. 대괄호는 6회 평균의 95% 구간이다. 결과는 `D:/SMAAResearchCaptures/c51/analysis/timing-{bistro,minecraft,oc}.json`이다.

처음 16:04~16:14에 시도한 여섯 번은 GPU가 P8로 내려가지 않아 측정 전에 거부됐다(`c51/timing_log_failed_1604.txt`). NVIDIA 드라이버 서비스 프로세스 nvgwls.exe(NVDisplay.Container의 자식)가 PID를 바꿔 가며 GPU 3D 엔진을 25~100% 쓰고 있었다. 30초마다 GPU 상태를 기록하다(`c51/gpu_wait_log.txt`) 16:18:45와 16:19:15에 P8이 두 번 이어진 뒤 측정을 시작했다. 세 실행 모두 한 번에 통과했고, 시작 때 GPU는 P8이었고 사용자 입력은 85분 넘게 없었으며 실행 전후 CMAA2 프로세스는 0개였다. 측정 중에 그 서비스가 다시 돌았는지는 기록하지 않았다. ④, A-ERSP-OV, AC 값은 앞 측정(`Docs/AERSP-OV-Thin-Line-History/readme-ko.md`)과 0.9% 안에서 같았다.

④ 대비 AA 시간

| 장면 | 구간 | ④ (ms) | A-ERSP-OV | AC | AVR |
|---|---|---:|---:|---:|---:|
| Bistro | 전체 | 0.160236 | −11.77% [−11.91, −11.63] | −2.87% [−3.01, −2.73] | −6.78% [−6.97, −6.59] |
| | 이동 | 0.165230 | −7.48% | +8.62% | +1.17% [+0.89, +1.45] |
| | 정지 | 0.155242 | −16.34% | −15.09% | −15.24% |
| Minecraft | 전체 | 0.229297 | −8.51% [−8.61, −8.42] | +0.97% [+0.87, +1.07] | −1.54% [−1.67, −1.42] |
| | 이동 | 0.253049 | −5.82% | +10.08% | +5.59% [+5.41, +5.76] |
| | 정지 | 0.205544 | −11.82% | −10.24% | −10.32% |
| Bistro 카메라+스쿠터 | 전체 | 0.162740 | −10.80% [−11.15, −10.46] | −1.93% [−2.33, −1.53] | −5.85% [−6.24, −5.45] |
| | 이동 | 0.168249 | −5.95% | +9.99% | +2.59% [+1.93, +3.24] |
| | 정지 | 0.157231 | −16.00% | −14.68% | −14.87% |

- AVR은 A-ERSP-OV보다 이동 프레임에서 Bistro 14.3 µs, Minecraft 28.9 µs, 카메라+스쿠터 14.4 µs 길었다. AC의 26.6, 40.2, 26.8 µs보다 11.4~12.5 µs 줄었다. 이전 velocity 텍스처와 Cross5 다섯 번 읽기가 빠진 몫이다.
- 남은 비용은 선택 화소의 Catmull-Rom 5-tap과 누적 텍스처 쓰기다. 정지 프레임은 A-ERSP-OV보다 1.7~3.1 µs 길었다. 누적 텍스처에 한 장을 더 쓰는 비용이다.
- 전체 AA 시간은 세 장면 모두 ④보다 짧았다(−6.78%, −1.54%, −5.85%). 이동 프레임만 보면 세 장면 모두 ④보다 길었다(+1.17%, +5.59%, +2.59%). 전체가 짧은 것은 카메라가 멈춘 120프레임에서 A-ERSP-OV와 같은 velocity 생략으로 10~16% 줄기 때문이다.

## 판정

- AB와 ABR은 탈락이다. bilinear history가 섞일수록 흐려져 Minecraft 전체 PSNR이 ④보다 1.5 dB 낮았다.
- AVR은 얇은 선 문제를 AC만큼 고쳤다. Minecraft 돌 이음매와 Bistro 의자 다리가 이동 중 끊기지 않았고, 의자 다리, 난간, 돌 이음매, 잎, 블록 영역 PSNR은 ④보다 0.27~1.92 dB 높았다(Bistro 지붕 영역은 ④와 같았다). 이동 시작 잔상도 ④와 같은 한 프레임으로 줄였다.
- AVR은 A-ERSP-OV를 대체하지 않는다. 이동 프레임 AA 시간이 세 장면 모두 ④보다 길었다. 연구 목표는 ④ 수준 품질을 더 짧은 AA 시간에 내는 것이고, 누적 history가 일하는 구간이 이동 프레임이다. 품질도 Minecraft 잎 텍스처가 ④보다 눈에 띄게 뭉개졌고 잔상 화소(흐림)가 ④보다 Bistro 1.6배, Minecraft 1.1배 많았다.
- 이동 프레임에서 ④보다 짧으려면 누적 history의 추가 비용이 A-ERSP-OV의 이동 프레임 절감(Bistro 12.4 µs, Minecraft 14.7 µs, 카메라+스쿠터 10.0 µs) 안에 들어가야 한다. AVR은 Bistro에서 1.9 µs, 카메라+스쿠터에서 4.4 µs, Minecraft에서 14.1 µs 넘는다. Catmull-Rom 5-tap 대신 한 번 읽기로는 흐림이 쌓였다(AB). 다음 후보는 누적을 얇은 선을 이루는 화소로 좁혀 Catmull-Rom을 읽는 화소 수를 줄이는 것이다.
