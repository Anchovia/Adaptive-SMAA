# A-ERSP-OV-PH에서 jitter만 끄기 (2026-12-18)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

브랜치 `experiment/aersp-ov-ph-jitter-off`. `experiment/aersp-ov-ph`(87529f2)에서 갈라졌다. 작업 폴더는 `D:/SMAA-Worktrees/aersp-ov-ph-jitter-off`다.

## 왜 했나

2026-12-18에 사용자가 논문 구성을 정했다. 제안 방법은 A-ERSP-OV-PH 하나이고, `Improved`(A + 선택 경로 + Cross5)는 먼저 시도한 설계로 소개한다. `Improved`는 이동 중 jitter를 쓰지 않는다. 그런데 Edge T2x-R과는 jitter 말고도 history 표본(5-tap), 고정 비중 0.8, 최종 출력 feedback, Cross5, 정지 구간 전환이 다르다. 그래서 두 방법의 차이를 jitter 효과라고 쓸 수 없다. 이 실험은 제안 구성에서 jitter만 끄고 나머지를 그대로 두어, jitter를 켜는 이유를 직접 보인다.

## 구현

커밋 9514a2c. C++만 고쳤고 셰이더(HLSL)는 고치지 않았다.

- `vaSMAAWrapper::SetTemporalPatternOff(bool)`를 더했다. 켜면 native temporal mode(T2X-R, Edge T2x-R 계열)에서 두 가지를 함께 바꾼다.
  - 장면 카메라에 주는 projection jitter를 0으로 둔다(`GetTemporalJitterOffset`).
  - SMAA blending weight를 `MODE_SMAA_1X`의 subsample index(0)로 계산한다(`vaSMAAWrapperDX11.cpp`의 native T2x 경로, `SMAA.cpp`의 assert에 1X 허용).
- jitter만 끄고 T2x subsample index를 남기는 조합은 쓰지 않는다. history, 카메라와 물체 velocity, resolve, 경계 선택, 같은 위상 검사, PH는 바꾸지 않았다.
- 값을 바꾸면 history를 지운다.
- `Projects/CMAA2/ImprovedSmaaValidation.inl`의 캡처, 미세 이동, 시간 목록에 네 mode를 더했다. 실행 중에는 jitter가 실제로 꺼졌는지(`LastFrameCameraJittered()`)를 프레임마다 확인한다.

| mode | 공간 | 원래 mode | jitter |
|---|---|---|---|
| O-T2X-R-JO | Original SMAA | ④ O-T2X-R | 끔 |
| A-T2X-R-JO | Adaptive SMAA | A-T2X-R | 끔 |
| O-ERSP-OV-PH-JO | Original SMAA | O-ERSP-OV-PH | 끔 |
| A-ERSP-OV-PH-JO | Adaptive SMAA | A-ERSP-OV-PH | 끔 |

jitter가 없으므로 카메라가 멈추면 현재 프레임과 history가 같은 영상이다. 이때 출력은 SMAA 1X와 같아야 한다.

## 화면 확인

### 조건

- Release x64로 빌드했다(실행 파일 SHA-256 17A06D18…EDF9). 빌드 시점의 코드는 커밋 9514a2c와 같다. `run.json`의 `git_head`는 커밋 전이라 87529f2, `renderer_dirty`는 true로 적혀 있다.
- `-Mode Capture -QualityOnly`로 장면마다 한 번 돌렸다. 해상도 1920×1061, 240프레임이다. 기준 영상 SS-REF(2배 해상도, 3×3 격자, 8× MSAA, history 없음)가 같은 실행에 들어 있다. SS-REF는 프레임마다의 공간 기준이고 시간 정답은 아니다.
- 캡처 mode는 SS-REF, O/A-1X, O/A-T2X-R, O/A-T2X-R-JO, O/A-SEL(`Improved`), O/A-ERSP-OV-PH, O/A-ERSP-OV-PH-JO다.
- 미세 이동(`-Mode Micro`, 480프레임, 1000 FPS 가정)은 Bistro와 Minecraft에서 SS-REF, O-1X, O-T2X-R, O/A-SEL, O/A-ERSP-OV-PH, O/A-T2X-R-JO, O/A-ERSP-OV-PH-JO를 찍었다.
- 여섯 실행 모두 첫 시도에 PASS였다. 실행 전후 CMAA2 프로세스는 0개였다. 로그는 `D:/SMAAResearchCaptures/c70/capture_log.txt`다.
- 분석은 `Tools/Validation/analyze_aersp_ov_ph_jitter_off.py`(이 브랜치)와 `analyze_micro_perceived.py`로 했다. 결과는 `D:/SMAAResearchCaptures/c70/analysis/`다.

| 장면 | 캡처 |
|---|---|
| Bistro | `D:/SMAAResearchCaptures/c70/jo-capture-bistro-try1/capture/bistro/20261218_161534/` |
| Minecraft | `D:/SMAAResearchCaptures/c70/jo-capture-minecraft-try1/capture/minecraft/20261218_162159/` |
| Bistro 물체(정지 카메라, 스쿠터 이동) | `D:/SMAAResearchCaptures/c70/jo-capture-bistro-object-try1/capture/bistro-object/20261218_163711/` |
| Bistro 카메라+스쿠터 | `D:/SMAAResearchCaptures/c70/jo-capture-bistro-object-cam-try1/capture/bistro-object-cam/20261218_164509/` |
| 미세 이동 Bistro | `D:/SMAAResearchCaptures/c70/jo-micro-bistro-try1/micro/bistro/20261218_165218/` |
| 미세 이동 Minecraft | `D:/SMAAResearchCaptures/c70/jo-micro-minecraft-try1/micro/minecraft/20261218_170522/` |

### 기존 mode가 바뀌지 않았는지

네 장면 모두 기존 mode 여덟 개(O/A-1X, O/A-T2X-R, O/A-SEL, O/A-ERSP-OV-PH)가 이전 캡처와 240/240프레임 같았다. 1X, T2X-R, SEL은 c43(카메라+스쿠터는 c45 `base-oc-try1`), ERSP-OV-PH는 c67과 비교했다. 바이트가 다르면 디코딩 RGB를 두 번 비교하게 했지만 그럴 일이 없었다.

미세 이동의 O-T2X-R과 O/A-SEL 값도 2026-12-13 측정(`Docs/Final-SMAA-Demo-T2xR-Fast/micro-motion-ko.md`, T2x-R Fast 브랜치)과 소수점 넷째 자리까지 같았다.

### 전체 화면 품질 (SS-REF 대비)

PSNR(dB)이다. 구간은 정지 f5~59, 이동 f60~179, 이동→정지 f180~209, 정지 안정 f220~239다. 괄호 안은 같은 mode의 jitter를 켠 쪽과의 차이다.

| 장면 | mode | 정지 | 이동 | 이동→정지 | 정지 안정 |
|---|---|---:|---:|---:|---:|
| Bistro | O-1X | 39.986 | 39.688 | 39.232 | 39.232 |
| | ④ O-T2X-R | 42.444 | 40.391 | 41.737 | 41.864 |
| | O-T2X-R-JO | 39.986 (−2.458) | 40.475 (+0.084) | 39.255 (−2.482) | 39.232 (−2.632) |
| | O-SEL | 42.444 | 40.895 | 41.567 | 41.863 |
| | O-ERSP-OV-PH | 42.202 | 40.282 | 41.529 | 41.646 |
| | O-ERSP-OV-PH-JO | 39.986 (−2.216) | 40.490 (+0.208) | 39.256 (−2.273) | 39.232 (−2.414) |
| | A-ERSP-OV-PH | 42.243 | 40.302 | 41.560 | 41.677 |
| | A-ERSP-OV-PH-JO | 39.984 (−2.259) | 40.498 (+0.196) | 39.261 (−2.299) | 39.236 (−2.441) |
| Minecraft | O-1X | 36.612 | 34.779 | 34.654 | 34.654 |
| | ④ O-T2X-R | 38.740 | 34.424 | 36.221 | 36.385 |
| | O-T2X-R-JO | 36.612 (−2.128) | 35.246 (+0.822) | 34.667 (−1.554) | 34.654 (−1.731) |
| | O-SEL | 38.740 | 35.987 | 36.148 | 36.388 |
| | O-ERSP-OV-PH | 38.633 | 34.380 | 36.107 | 36.266 |
| | O-ERSP-OV-PH-JO | 36.612 (−2.021) | 35.242 (+0.862) | 34.667 (−1.440) | 34.654 (−1.612) |
| | A-ERSP-OV-PH | 38.647 | 34.402 | 36.156 | 36.316 |
| | A-ERSP-OV-PH-JO | 36.613 (−2.034) | 35.236 (+0.834) | 34.655 (−1.501) | 34.642 (−1.674) |

- 카메라가 멈춘 프레임(정지, 정지 안정)에서 -JO mode 네 개는 모든 화소가 같은 공간 SMAA의 1X와 같았다(SMAA 1X와 같은 화소 100.00%).
- 이동→정지 구간은 1X와 같은 화소가 98.2~99.8%였다. PSNR도 1X와 0.03 dB 안이다.
- 이동 구간에서는 -JO가 jitter를 켠 쪽보다 PSNR이 높았다. ERSP-OV-PH 기준 Bistro +0.21 dB, Minecraft +0.86 dB다. 1X와 같은 화소는 O-ERSP-OV-PH-JO 93.2% / 61.2%(Bistro / Minecraft), O-ERSP-OV-PH 43.8% / 29.4%였다.
- 이동 구간 `Improved`(O-SEL)와 O-ERSP-OV-PH의 차이는 Bistro 0.613 dB, Minecraft 1.607 dB다. jitter를 끄면 그중 0.208 dB(34%), 0.862 dB(54%)가 줄었다. 나머지 0.405 dB, 0.745 dB는 jitter가 아닌 차이(history 표본, 비중, feedback, Cross5)에서 온다. Adaptive도 32%, 52%로 같았다.

카메라+스쿠터 장면(카메라 시간축은 Bistro와 같음)도 같은 모양이었다. 이동 구간 O-ERSP-OV-PH 40.266 → -JO 40.478 dB(+0.212), 정지 안정 41.646 → 39.232 dB(−2.414)이고, 정지 프레임은 1X와 모든 화소가 같았다.

### 정지 카메라와 움직이는 스쿠터

| mode | 전체 정지 | 스쿠터 이동 중 전체 | 스쿠터 영역 이동 중 | 스쿠터 영역 빠른 구간 | 스쿠터 영역 멈춘 뒤 |
|---|---:|---:|---:|---:|---:|
| O-1X | 39.986 | 39.917 | 31.647 | 31.564 | 31.930 |
| ④ O-T2X-R | 42.444 | 42.266 | 34.209 | 33.999 | 35.007 |
| O-T2X-R-JO | 39.986 | 39.867 | 31.453 | 31.287 | 31.930 |
| O-ERSP-OV-PH | 42.203 | 42.058 | 34.252 | 34.232 | 34.938 |
| O-ERSP-OV-PH-JO | 39.986 | 39.917 | 31.647 | 31.564 | 31.930 |

구간은 정지 f6~60, 스쿠터 이동 f62~180, 빠른 구간 f75~105, 멈춘 뒤 f190~239이고, 스쿠터 영역은 (980,560)~(1340,770)이다.

- O-ERSP-OV-PH-JO는 240프레임 모두 O-1X와 모든 화소가 같았다. 스쿠터가 움직이는 동안에도 같다. 스쿠터 영역에서 jitter를 켠 쪽보다 2.6~3.0 dB 낮다.
- O-T2X-R-JO는 스쿠터 영역에서 1X보다도 0.19~0.28 dB 낮았다. 카메라 velocity만 쓰므로 스쿠터에 잔상이 남는다(잔상 화소 평균 29.8, 최대 72). 아래 원본 프레임에서도 보였다.

### 미세 이동 (16프레임 평균 모형)

1000 FPS로 그리고 60 Hz 화면에 보인다고 보고, 16프레임씩 선형 공간에서 평균한 영상을 SS-REF의 같은 평균과 비교했다. 오차는 평균 영상의 차이, 흔들림은 연이은 평균 영상 변화 중 기준에 없는 부분이다(`analyze_micro_perceived.py`). 실제 화면을 잰 값이 아니라 눈과 화면이 여러 프레임을 섞는다고 본 모형이다.

| 장면 | mode | 움직일 때 오차 | 움직일 때 흔들림 | 정지 오차 | 정지 흔들림 |
|---|---|---:|---:|---:|---:|
| Bistro | O-1X | 0.5451 | 0.5102 | 0.6826 | 0.0016 |
| | ④ O-T2X-R | 0.4689 | 0.4650 | 0.5590 | 0.0048 |
| | O-T2X-R-JO | 0.5428 | 0.5135 | 0.6826 | 0.0021 |
| | O-SEL | 0.4968 | 0.5328 | 0.5571 | 0.0495 |
| | O-ERSP-OV-PH | 0.4849 | 0.4572 | 0.5966 | 0.0025 |
| | O-ERSP-OV-PH-JO | 0.5455 | 0.5125 | 0.6826 | 0.0019 |
| | A-ERSP-OV-PH | 0.4801 | 0.4534 | 0.5910 | 0.0025 |
| | A-ERSP-OV-PH-JO | 0.5440 | 0.5115 | 0.6833 | 0.0019 |
| Minecraft | O-1X | 0.5819 | 0.5822 | 0.7784 | 0.0022 |
| | ④ O-T2X-R | 0.5708 | 0.5720 | 0.7261 | 0.0053 |
| | O-T2X-R-JO | 0.5870 | 0.5903 | 0.7784 | 0.0032 |
| | O-SEL | 0.5501 | 0.5893 | 0.7228 | 0.0548 |
| | O-ERSP-OV-PH | 0.5665 | 0.5646 | 0.7210 | 0.0040 |
| | O-ERSP-OV-PH-JO | 0.5856 | 0.5887 | 0.7784 | 0.0030 |
| | A-ERSP-OV-PH | 0.5657 | 0.5638 | 0.7197 | 0.0040 |
| | A-ERSP-OV-PH-JO | 0.5854 | 0.5885 | 0.7784 | 0.0030 |

- 프레임 단위 PSNR과 달리, 화면에 섞여 보이는 값으로는 -JO가 움직일 때도 jitter를 켠 쪽보다 나빴다. O-ERSP-OV-PH-JO의 움직일 때 오차와 흔들림은 O-1X와 거의 같다(Bistro 0.5455 / 0.5125 대 0.5451 / 0.5102, Minecraft 0.5856 / 0.5887 대 0.5819 / 0.5822).
- jitter를 켠 쪽은 매 프레임 반 픽셀씩 다른 표본을 보여 주므로 프레임 단위 비교에서는 손해를 보지만, 여러 프레임이 섞이면 표본이 두 배가 된다. jitter를 끄면 이 이득이 없어진다.
- 정지 흔들림은 -JO가 0.0019~0.0030으로 작다. `Improved`의 정지 흔들림(0.0495, 0.0548)은 jitter가 없는 이동 영상과 T2x 정지 영상이 입력마다 바뀌어 생긴 것인데(3.17절), -JO는 정지 구간에도 jitter가 없어 바뀔 영상이 없다. 대신 정지 오차가 1X와 같다.
- Minecraft 잎 영역(x 1352, y 776, 96×64)의 움직일 때 오차는 O-ERSP-OV-PH 6.37, -JO 7.21, O-1X 7.24였다.

### 원본 프레임 직접 검사

원본 PNG를 nearest로 확대한 연속 프레임 시트를 열어 봤다. 시트는 `D:/SMAAResearchCaptures/c70/sheets/`에 있다. 행은 위에서부터 SS-REF, 1X, T2X-R, T2X-R-JO, ERSP-OV-PH, ERSP-OV-PH-JO, SEL이다.

- Minecraft 이음매(x 956, y 524, 64×96, 4배), 이동 f120~127(`minecraft-seam-O-f120-127.png`, `-A-`도 같음): O-1X는 이음매가 프레임마다 다른 토막으로만 보였다. T2X-R과 ERSP-OV-PH는 두 행이 거의 같았고 토막이 더 길며 위쪽 가로선도 보였다. -JO 두 행은 이음매가 흐리게 끊기지 않고 이어졌고 그 위에 1X 같은 진한 토막이 겹쳤다. 위쪽 가로선은 f126, f127에서만 보였다. SEL도 -JO와 비슷하게 흐리게 이어졌다.
- 같은 영역 이동→정지 f178~185와 정지 안정 f230~237: SS-REF에는 오른쪽 이음매가 위에서 아래까지 계단 모양으로 이어진다. T2X-R, ERSP-OV-PH, SEL(f182부터)은 위쪽 이음매가 보였다. 1X와 -JO 두 행은 f180 이후 위쪽 이음매가 거의 보이지 않았고 아래 토막만 진했다. 정지 화면의 얇은 선이 1X처럼 사라진다.
- Bistro 의자(x 1240, y 590, 80×60, 4배, 밝기 2.5배), 이동 f120~125와 정지 안정 f230~235: 1X와 -JO 두 행은 의자 다리와 바닥 줄무늬가 각지고 계단이 보였다. T2X-R과 ERSP-OV-PH는 부드러웠고, 이동 중에는 다리 일부가 점선처럼 끊긴 프레임(f122~124)이 있었다. -JO 두 행에는 이 점선이 없었다. 정지 안정에서 -JO는 1X와 구별되지 않았다.
- 정지 카메라 스쿠터(x 1060, y 600, 200×140, 2배, 밝기 2배), 빠른 구간 f85~90: T2X-R과 T2X-R-JO는 스쿠터 앞쪽 윤곽이 두 겹으로 보였다. ERSP-OV-PH, ERSP-OV-PH-JO, SEL에는 겹침이 없었다.
- 카메라+스쿠터(x 1050, y 600, 150×140, 3배, 밝기 2배), 이동 f120~125: T2X-R은 바퀴와 흙받이 윤곽이 겹쳐 보였다. ERSP-OV-PH, -JO, SEL은 겹침이 없었다.
- 미세 이동 Bistro(x 1200, y 576, 96×64, 3배, 밝기 2.5배)와 Minecraft(x 1352, y 776, 96×64, 3배), f119~126(`micro-bistro-f119-126.png`, `micro-minecraft-f119-126.png`): O-ERSP-OV-PH-JO는 여덟 프레임 내내 O-1X처럼 난간과 잎 경계가 각졌고 모양이 바뀌지 않았다. O-T2X-R과 O-ERSP-OV-PH는 여덟 프레임 내내 부드러웠다. O-SEL은 Bistro f124, Minecraft f125부터 1X 모양에서 부드러운 모양으로 바뀌었다(2026-12-13 확인과 같음).

## 시간

### 조건

- 실행 파일은 화면 확인과 같다(SHA-256 17A06D18…EDF9).
- RTX 3060 Ti, 1920×1080 borderless 전체 화면, VSync Off, SMAA Ultra, `IMPROVED_SMAA_STAGES=1`, `IMPROVED_SMAA_ONLY=O-T2X-R,O-T2X-R-JO,O-ERSP-OV-PH,O-ERSP-OV-PH-JO,A-T2X-R,A-T2X-R-JO,A-ERSP-OV-PH,A-ERSP-OV-PH-JO`.
- 실행마다 300프레임 warm-up 뒤 4,800프레임을 6회 쟀다. 여덟 모드는 실행 안에서 번갈아 돌았다. 240프레임 시간축(정지 60, 이동 120, 정지 60)을 반복한다. 장면마다 시작 전에 GPU가 P8로 내려오기를 기다렸다.
- 2026-12-18 17:46~18:18에 세 장면을 한 번씩 쟀다. Bistro는 측정 중 PC 입력이 없었다(끝날 때 입력 없는 시간 1,925초, 실행 748초). Minecraft(308초, 실행 341초)와 카메라+스쿠터(444초, 실행 737초)는 실행 중에 입력이 있어서 18:22~18:42에 다시 쟀다. 다시 잰 두 실행은 입력이 없었다(404초, 실행 340초; 1,205초, 실행 740초). 아래 표의 Minecraft와 카메라+스쿠터 값은 다시 잰 값이다. 처음 잰 값과 A-ERSP-OV-PH-JO temporal 시간 차이는 0.4 µs 안이었다.
- 다섯 실행 모두 첫 시도에 내부 검증 PASS였고, 실행 전후 CMAA2 프로세스는 0개였다. 로그는 `D:/SMAAResearchCaptures/c71/timing_log.txt`다.
- 같은 실행 A-ERSP-OV-PH의 AA 시간(④ 대비 Bistro −14.76%, Minecraft −10.41%, 카메라+스쿠터 −13.71%)은 2026-12-17 측정(−14.80%, −10.35%, −13.70%, `Docs/AERSP-OV-PH/readme-ko.md`)과 0.06%포인트 안에서 같았다.
- temporal 시간은 `analyze_temporal_time.py`(`validation/fused-depth-velocity-exact-timing` 02fdc43)로 구했다. AA 전체 시간에서 같은 실행 T2X-R의 edge, weight, neighborhood 시간을 뺀 값이다. A- 모드는 A-T2X-R, O- 모드는 ④(O-T2X-R)와 비교한다.

| 장면 | AutoBench(`Projects/CMAA2/AutoBench/`, 이 작업 폴더) | 분석 |
|---|---|---|
| Bistro | 20261218_174609 | `D:/SMAAResearchCaptures/c71/analysis/` `*-bistro.*` |
| Minecraft | 20261218_182252 (처음 잰 값 20261218_175931) | 같은 폴더 `*-minecraft-r2.*` (처음 잰 값 `*-minecraft.*`) |
| 카메라+스쿠터 | 20261218_182934 (처음 잰 값 20261218_180613) | 같은 폴더 `*-bistro-object-cam-r2.*` (처음 잰 값 `*-bistro-object-cam.*`) |

### temporal 시간: Adaptive (A-T2X-R 대비)

단위는 µs다. 괄호 안은 A-T2X-R과의 차이(실행별로 짝지은 95% 구간)와 A-T2X-R temporal 시간 대비 비율이다.

| 방식 | Bistro 이동 | Bistro 정지 | Minecraft 이동 | Minecraft 정지 | 카메라+스쿠터 이동 | 카메라+스쿠터 정지 |
|---|---|---|---|---|---|---|
| A-T2X-R | 63.2 | 55.2 | 64.6 | 55.2 | 63.0 | 55.1 |
| A-T2X-R-JO | 63.3 (+0.1 [−0.5, +0.8], 100.2%) | 55.7 (+0.5 [+0.1, +0.9], 100.9%) | 64.5 (−0.1 [−0.7, +0.5], 99.8%) | 54.5 (−0.7 [−1.0, −0.4], 98.7%) | 62.8 (−0.2 [−0.9, +0.5], 99.6%) | 55.5 (+0.3 [−0.3, +1.0], 100.6%) |
| A-ERSP-OV-PH | 54.3 (−8.9 [−9.3, −8.5], 85.9%) | 33.5 (−21.7, 60.7%) | 57.9 (−6.8 [−7.1, −6.4], 89.6%) | 35.1 (−20.1, 63.6%) | 57.6 (−5.4 [−5.7, −5.2], 91.4%) | 33.5 (−21.6, 60.8%) |
| A-ERSP-OV-PH-JO | 53.4 (−9.8 [−10.5, −9.1], 84.5%) | 30.2 (−25.0, 54.7%) | 57.4 (−7.2 [−8.0, −6.5], 88.8%) | 33.4 (−21.8, 60.6%) | 56.8 (−6.2 [−6.6, −5.8], 90.1%) | 30.3 (−24.9, 54.9%) |

### temporal 시간: Original (④ 대비)

| 방식 | Bistro 이동 | Bistro 정지 | Minecraft 이동 | Minecraft 정지 | 카메라+스쿠터 이동 | 카메라+스쿠터 정지 |
|---|---|---|---|---|---|---|
| ④ O-T2X-R | 63.1 | 55.1 | 64.6 | 55.1 | 62.9 | 55.1 |
| O-T2X-R-JO | 63.5 (+0.4 [−0.6, +1.3], 100.6%) | 55.8 (+0.7 [−0.0, +1.3], 101.2%) | 64.5 (−0.1 [−0.8, +0.7], 99.9%) | 54.3 (−0.9 [−1.5, −0.2], 98.4%) | 63.1 (+0.1 [−0.5, +0.8], 100.2%) | 55.8 (+0.7 [+0.2, +1.2], 101.3%) |
| O-ERSP-OV-PH | 54.3 (−8.7 [−9.2, −8.2], 86.1%) | 33.5 (−21.7, 60.7%) | 58.0 (−6.5 [−6.9, −6.1], 89.9%) | 35.4 (−19.7, 64.2%) | 57.5 (−5.4 [−5.7, −5.1], 91.4%) | 33.6 (−21.5, 61.0%) |
| O-ERSP-OV-PH-JO | 53.7 (−9.4 [−10.2, −8.6], 85.1%) | 30.4 (−24.7, 55.2%) | 57.5 (−7.1 [−7.7, −6.4], 89.1%) | 33.2 (−21.9, 60.3%) | 57.0 (−6.0 [−6.5, −5.4], 90.5%) | 30.6 (−24.5, 55.5%) |

### AA 전체 시간 (④ 대비)

평균의 비율이다. 순서는 전체 / 이동 / 정지다. A- 모드에는 Adaptive SMAA의 공간 이득이 들어 있다.

| 방식 | Bistro | Minecraft | 카메라+스쿠터 |
|---|---|---|---|
| O-T2X-R-JO | +0.32 / +0.23 / +0.41% | −0.20 / −0.02 / −0.41% | +0.26 / +0.08 / +0.45% |
| A-ERSP-OV-PH | −14.76 / −10.63 / −19.16% | −10.41 / −7.38 / −14.14% | −13.71 / −8.64 / −19.11% |
| A-ERSP-OV-PH-JO | −16.04 / −11.14 / −21.25% | −10.87 / −7.57 / −14.94% | −14.95 / −9.10 / −21.15% |

### 읽은 것

- T2X-R은 jitter를 꺼도 시간이 같았다. 차이가 −0.9~+0.7 µs이고 장면마다 방향이 달랐다. jitter와 subsample index는 계산량을 바꾸지 않는다.
- Edge T2x-R은 jitter를 끄면 조금 짧아졌다. 이동 구간에서 0.5~0.9 µs, 정지 구간에서 1.7~3.3 µs다. 줄어든 시간은 대부분 neighborhood 패스(경계 선택과 resolve가 들어 있는 패스)다. 왜 짧아지는지는 나누지 않았다.
- 따라서 jitter를 켜 두는 비용은 이동 구간 1 µs 미만, 정지 구간 약 2~3 µs다. jitter를 켠 A-ERSP-OV-PH도 세 장면 모두 A-T2X-R보다 이동 구간 5.4~8.9 µs, 정지 구간 20.1~21.7 µs 짧다.

## 정리

- jitter만 끈 Edge T2x-R(A-ERSP-OV-PH-JO)은 카메라가 멈추면 SMAA 1X와 모든 화소가 같다. 정지 화면 PSNR이 jitter를 켠 쪽보다 Bistro 2.2~2.4 dB, Minecraft 1.6~2.0 dB 낮고, Minecraft 정지 화면의 얇은 이음매가 1X처럼 사라진다. 정지 카메라에서 스쿠터가 움직여도 1X와 같다.
- 이동 중에는 프레임 단위 PSNR이 jitter를 켠 쪽보다 Bistro 0.20~0.21 dB, Minecraft 0.83~0.86 dB 높다(Adaptive~Original). 그러나 16프레임을 섞어 보는 미세 이동 모형에서는 움직일 때도 1X와 거의 같고 jitter를 켠 쪽보다 나쁘다. jitter를 켠 쪽의 이득은 프레임 단위 비교보다 여러 프레임이 섞여 보일 때 나타난다.
- `Improved`와 Edge T2x-R의 이동 중 PSNR 차이 가운데 jitter로 설명되는 부분은 Bistro 32~34%, Minecraft 52~54%다. 나머지는 jitter가 아닌 설계 차이에서 온다.
- jitter를 켜 두는 시간 비용은 이동 구간 1 µs 미만, 정지 구간 약 2~3 µs다.
- 논문에서는 이 결과로 제안 구성이 jitter를 켜는 이유를 보인다. 정지 화면과 화면에 섞여 보이는 영상에서 jitter가 SMAA 1X 대비 품질을 만든다.
