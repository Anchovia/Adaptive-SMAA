# T2x-R Fast: ④의 resolve를 neighborhood blending 패스에 합친 구성 (2026-12-13)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. Adaptive SMAA와 temporal 구성의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

## 왜 만들었나

데모의 `Improved`(선택 경로 + Cross5 + 정지 구간 처리)는 마우스를 아주 조금씩 움직일 때 모아레처럼 번쩍였다. 원인은 `micro-motion-ko.md`에 정리했다. 선택 경로는 카메라가 움직이는 동안 jitter를 쓰지 않으므로 그동안의 품질이 SMAA 1x와 거의 같고 카메라가 두 프레임 멈춘 뒤에야 T2x 품질이 된다. 입력 하나마다 두 영상이 한 번씩 바뀌어 번쩍임으로 보였다. 이전 연구에서 jitter를 켠 채 일부 화소만 resolve하면 나머지 화소가 jitter 때문에 흔들렸다(ABL-Candidate-Jitter-R). 이전 temporal 브랜치들(Candidate-Jitter, contrast-tier, edge-mask, paired-dejitter, Swap, Strict, DepthEarly, 22번)을 다시 훑어봐도 화면 전체를 매 프레임 jitter와 함께 resolve하면서 ④보다 빠른 구현은 없었다. 그래서 ④(O-T2X-R)의 동작을 그대로 두고 패스 구성만 바꿔 시간을 줄였다.

## 브랜치와 커밋

`experiment/final-smaa-demo-fused-t2xr`. `validation/final-smaa-demo-micro-motion`(a5b081a, 미세 이동 캡처 하니스) 위에서 시작했다.

| 커밋 | 내용 |
|---|---|
| 0e2dffd | 프로파일러가 GPU 시간을 프레임 번호별로 보관(fec6729 cherry-pick) |
| 3e7115c | T2x-R Fast 추가, 시간 측정 하니스(`-improvedSmaaSmoke`, `-improvedSmaaBenchmark`), 전체 화면 실행 스크립트 |
| 68542e3 | `IMPROVED_SMAA_ONLY`로 캡처 mode 제한, 캡처 비교와 프레임 시트 도구 |
| 9cc5297 | GPU의 RGBA8 sRGB 저장과 읽기 반올림 측정(`srgb_rounding_probe.cpp`) |
| 0ef4bad | 측정한 반올림 표를 셰이더에 넣음(출력이 ④와 같아짐) |
| 709ce4e | 시간 하니스에도 `IMPROVED_SMAA_ONLY`, 시간 요약 스크립트 |
| 251e9ed | 반올림 표를 buffer로 옮김 |
| 55c3105 | alpha만 표에서 한 번 읽고 색은 반올림하지 않음(최종) |
| 2b7151c | 미세 이동 캡처의 프레임별 오차와 흔들림 분석(29edd43 cherry-pick) |
| 1725400 | 시간 측정 전 GPU가 P8로 내려갈 때까지 최대 2분 기다림 |
| 5defbea 이후 | 이 문서와 `micro-motion-ko.md` |

3e7115c의 커밋 메시지는 출력이 T2x-R과 같다고 적었지만 그 커밋의 정확한 sRGB 곡선 흉내로는 같지 않았다(아래 표의 첫 행). 측정한 표를 넣은 0ef4bad부터 같아졌다.

## 구현

④는 한 프레임에 velocity 패스, SMAA 세 패스, resolve 패스를 그린다. neighborhood blending 패스는 공간 결과와 velocity로 만든 alpha(`sqrt(5|v|)`)를 RGBA8 sRGB history 텍스처에 쓰고 resolve 패스(`SMAAResolvePS`)가 그 텍스처와 이전 history를 다시 읽어 화면에 섞는다. 이전 색은 `uv - velocity`의 point sample이고 비중은 `0.5 * saturate(1 - sqrt(|a_c² - a_p²| / 5) * 30)`이다.

T2x-R Fast는 neighborhood blending 픽셀 셰이더가 render target 두 개에 쓴다(`FusedT2xReprojection.hlsl`). SV_TARGET0은 resolve 결과(화면)이고 SV_TARGET1은 공간 결과(다음 프레임 history)다. 같은 화소에서 이전 history와 velocity를 읽어 ④와 같은 식으로 섞는다. 화면 전체 패스 하나와 현재 history 읽기가 빠진다. 카메라 행렬이 직전 프레임과 같으면 velocity 패스도 건너뛰고 velocity를 0으로 둔다. `O-FR-NS`는 건너뛰기 없이 패스만 합친 구성이다. 첫 프레임처럼 history가 없는 프레임은 기존 경로로 그린다. jitter, sampler, 비중, history 내용은 ④와 같다.

### history 반올림 흉내

④의 resolve는 현재 색을 history 텍스처에 썼다가 다시 읽으므로 8비트로 반올림된 값을 섞는다. Fast는 레지스터의 값을 바로 쓰므로 같은 반올림을 흉내 내야 한다. 비중이 두 alpha의 가파른 함수라서 alpha 한 단계가 출력을 최대 약 20단계 바꾼다. 색 한 단계는 출력을 최대 한 단계 바꾼다.

처음에는 정확한 sRGB 곡선과 반올림으로 흉내 냈다. Bistro에서 프레임마다 약 23.8만 화소가 달랐고 최대 22단계였다. 배정밀도 표로 바꿔도 다른 화소 수가 같았다. `srgb_rounding_probe.cpp`로 이 GPU(RTX 3060 Ti, 드라이버 621.24)가 float를 R8G8B8A8_UNORM_SRGB에 쓸 때의 경계값을 이분 탐색으로 찾고 각 코드를 셰이더에서 읽은 값을 기록했다(`srgb_rounding_rtx3060ti.txt`). 결과는 다음과 같았다.

- 저장 경계값은 색과 alpha 모두 정확한 반올림 지점과 달랐다. alpha 0→1 경계는 0.00196838(정확한 값 0.00196078)이었다. 경계값은 코드 k보다 색 0.400~0.600, alpha 0.440~0.563 코드 위에 있었다.
- 색을 읽은 값은 256개 코드 가운데 2개만 정확한 sRGB 곡선과 같았다. 코드 254는 0.9921875로 읽혔다(정확한 값 0.991102). alpha를 읽은 값은 256개 모두 float(k/255)였다.
- R, G, B 채널의 경계는 같았다. 두 번 실행한 결과가 같았고 무작위 값 2^24개의 저장 코드를 표로 예측했을 때 틀린 값이 0개였다.

이 표를 쓰면 출력이 ④와 바이트 단위로 같았다. 다만 표를 읽는 비용이 컸다. 화소마다 다른 위치를 읽는 immediate constant buffer는 AA 시간이 ④보다 길어졌고 buffer로 옮긴 뒤에도 채널마다 읽어서 ④와 비슷했다. 그래서 alpha만 표로 반올림하고 색은 반올림하지 않았다(`FUSED_COLOUR 0`, 기본값). 표 원소 k에는 코드 k+1의 경계값과 코드 k, k+1의 읽기 값을 넣었다. 추정값보다 한 코드 아래에서 시작하면 실제 코드는 k 또는 k+1이므로 한 번 읽어 정할 수 있다. 카메라가 직전 프레임과 같으면 alpha가 모두 0이므로 읽기를 건너뛴다. `FUSED_COLOUR 1`은 색도 같은 표로 반올림해 ④와 바이트 단위로 같다. 표는 `make_fused_rounding_header.py`가 측정 파일에서 만든다(`FusedHistoryRounding.h`, t11).

색을 반올림하지 않으면 ④와 최대 한 단계 차이가 난다. 비중이 0인 화소는 같은 float를 같은 GPU 반올림으로 쓰므로 ④와 같다.

## 출력 비교

모두 240프레임 캡처(1920×1061, 숨김 창, 고정 tick, 정지 f0~59, 이동 f60~179, 이동→정지 f180~209, 정지 f210~239)의 PNG를 ④와 화소 단위로 비교했다. 화소 수는 다른 프레임의 평균이다(한 프레임 2,037,120 화소).

| 반올림 흉내 | 커밋 | 장면 | 같은 프레임 | 최대 차이 | 다른 화소 |
|---|---|---|---:|---:|---:|
| 정확한 sRGB 곡선 | 3e7115c | Bistro | 1/240 | 22 | 약 238,000 |
| 측정 표(색, alpha) | 0ef4bad, 251e9ed | Bistro | 240/240 | 0 | 0 |
| alpha 측정 표, 색 정확한 곡선 | 시험 | Bistro | 1/240 | 2 | 237,142 |
| alpha 측정 표, 색 반올림 없음 | 55c3105 | Bistro | 1/240 | 1 | 15,662 |
| alpha 측정 표, 색 반올림 없음 | 55c3105 | Minecraft | 1/240 | 1 | 91,325 |
| 측정 표 한 번 읽기(`FUSED_COLOUR 1`) | 55c3105 | Bistro | 240/240 | 0 | 0 |

Adaptive 공간 처리(A-FR 대 A-T2X-R)도 같은 결과였다. 55c3105에서 Bistro 13,935화소, Minecraft 90,478화소가 최대 한 단계 달랐고 측정 표를 모두 쓴 0ef4bad와 251e9ed는 240/240 같았다. 같은 프레임 1개는 history가 없는 첫 프레임이다.

캡처는 `D:/SMAAResearchCaptures/c41/` 아래 `exact1-bistro`(정확한 곡선), `exact2-bistro`와 `buf-cap-bistro`(측정 표), `alpha-cap-bistro`(alpha 표와 색 곡선), `c0-cap-bistro`, `c0-cap-minecraft`(55c3105), `c1-cap-bistro`(`FUSED_COLOUR 1`)이고 비교 JSON은 `analysis/`에 있다.

미세 이동 캡처(`micro-motion-ko.md`와 같은 480프레임 입력)에서도 O-FR은 O-T2X-R과 최대 한 단계 차이였다(Bistro 평균 15,490화소, Minecraft 37,833화소). 같은 실행의 O-T2X-R, O-SEL, A-SEL, O-1X는 이전 빌드의 캡처(`micro-bistro/.../20261213_080432`)와 480/480 같았다. 캡처는 `c0-micro-bistro/micro/bistro/20261213_093914`, `c0-micro-minecraft/micro/minecraft/20261213_094733`이다.

## 시간

### 시험 단계 (Bistro Smoke, 240프레임 1회)

1920×1080 borderless 전체 화면, 화면 표시, 30초 대기, warm-up 300프레임 뒤 240프레임을 한 번 쟀다. AA 시간(velocity 패스와 SMAA 범위 전체의 GPU 시간)의 ④ 대비 변화다. 한 번씩만 재서 1~2%p 차이는 판단하지 않았다.

| 반올림 흉내 | O-FR | A-FR |
|---|---:|---:|
| 반올림 없음(출력 다름, 시험) | −24.1% | |
| 정확한 sRGB 곡선(시험) | −20.4% | |
| 측정 표, immediate constant buffer(0ef4bad) | +27.9% | +21.9% |
| 측정 표, buffer 네 번 읽기(251e9ed) | +2.2% | −4.2% |
| alpha 측정 표, 색 정확한 곡선(시험) | −12.8% | −18.3% |
| alpha 측정 표 한 번 읽기, 색 반올림 없음(55c3105) | −19.6% | −23.2% |
| 측정 표 한 번 읽기, 색까지(`FUSED_COLOUR 1`) | −5.8% | −9.8% |

반올림 없음과 정확한 곡선의 두 행은 `experiment/final-smaa-demo-fused-t2xr-depth-velocity`의 `FUSED_ROUNDTRIP` 시험(03ee047)에서 O-FR만 쟀다.

### 정식 측정 (55c3105)

1920×1080 borderless 전체 화면, 화면 표시, UI 숨김, 30초 대기, warm-up 300프레임, 4,800프레임 × 6회. 장면마다 프로세스 하나에서 여섯 mode를 번갈아 쟀고 반복마다 순서를 뒤집었다. 각 프레임의 GPU 시간은 프레임 번호로 6프레임 뒤에 읽었다. 측정 timeline은 정지 60, 이동 120, 정지 60프레임을 반복하고 240프레임마다 history를 초기화한다. 변화율은 반복마다 같은 실행의 ④와 짝지어 계산한 뒤 평균했고 대괄호는 6회의 95% 구간(Student t)이다. 보고서는 Bistro `Projects/CMAA2/AutoBench/20261213_092714`, Minecraft ``Projects/CMAA2/AutoBench/20261213_095835``다.

AA 시간 (µs, ④ 대비)

| mode | Bistro | ④ 대비 | Minecraft | ④ 대비 |
|---|---:|---:|---:|---:|
| ④ O-T2X-R | 163.11 | | 234.44 | |
| O-FR-NS (패스만 합침) | 145.25 | −10.94% [−11.24, −10.65] | 216.33 | −7.73% [−7.80, −7.65] |
| O-FR | 133.26 | −18.30% [−18.61, −17.98] | 204.25 | −12.88% [−12.97, −12.79] |
| A-T2X-R | 154.44 | −5.31% [−5.79, −4.84] | 224.05 | −4.43% [−4.59, −4.27] |
| A-FR | 124.37 | −23.75% [−24.16, −23.33] | 193.56 | −17.44% [−17.67, −17.21] |
| A-SEL (데모의 `Improved`) | 120.66 | −26.02% [−26.52, −25.52] | 216.91 | −7.48% [−7.79, −7.17] |

구간별 AA 시간 (④ 대비)

| mode | Bistro 이동 | Bistro 정지 | Minecraft 이동 | Minecraft 정지 |
|---|---:|---:|---:|---:|
| O-FR-NS | −11.74% | −10.10% | −8.04% | −7.34% |
| O-FR | −11.67% | −25.34% | −8.06% | −18.81% |
| A-FR | −17.09% | −30.83% | −12.75% | −23.20% |
| A-SEL | −22.70% | −29.55% | +1.13% | −18.06% |

프레임 전체 GPU 시간은 ④ 대비 Bistro에서 O-FR −0.82%, A-FR −1.28%, Minecraft에서 O-FR −2.69%, A-FR −2.96%였다.

O-FR은 두 장면 모두 ④보다 AA 시간이 짧았다(Bistro −18.30%, Minecraft −12.88%). A-FR은 Bistro에서 데모의 `Improved`(A-SEL)보다 2.3%p 덜 줄었지만 Minecraft에서는 `Improved`보다 10%p 더 줄었다. `Improved`는 Minecraft 이동 구간에서 ④보다 길었고(+1.13%) A-FR은 이동 구간에서도 짧았다(−12.75%). 패스를 합친 효과(O-FR-NS)가 Bistro −10.94%, Minecraft −7.73%이고 나머지가 정지 프레임의 velocity 패스 건너뛰기다. Adaptive 공간 처리는 T2x-R에서 Bistro −5.31%, Minecraft −4.43%를 더 줄였다.

## 원본 프레임 확인

캡처마다 O-FR이 O-T2X-R과 가장 많이 다른 96×64 영역을 골랐다(f100, f120, f140, f190, f230에서 다른 화소 수의 합이 가장 큰 곳). Bistro는 x 1248, y 608(난간과 가로줄), Minecraft는 x 1504, y 576(잎 무늬와 가는 밝은 가로선)이다. 이동 f100~105, 이동→정지 f178~183, 정지 f230~235를 4배 nearest로 O-T2X-R, O-FR, A-T2X-R, A-FR 순서로 쌓은 시트 여섯 장을 직접 열어 봤다. 여섯 장 모두 O-FR은 O-T2X-R과, A-FR은 A-T2X-R과 구별되지 않았다. 난간과 가는 가로선은 같은 프레임에서 같은 모양이었고 끊기는 위치도 같았다. Minecraft의 밝은 가로선은 f103~105에서 오른쪽 일부만 남는데 이것도 네 mode가 같았다. 한 단계 차이를 키운 차이 영상은 만들지 않았다. 시트는 `D:/SMAAResearchCaptures/c41/sheets/fast_{bistro,minecraft}_f{100-105,178-183,230-235}.png`다.

`Improved`의 미세 이동 번쩍임은 `micro-motion-ko.md`의 시트(Bistro `bistro_micro_f119-126.png`, Minecraft `minecraft_micro_f119-126.png`)에서 확인했다. Minecraft에서도 O-SEL은 f122~124에 O-1X처럼 잎 경계가 각지고 물 무늬가 또렷했다가 f125, f126에 T2x처럼 부드러운 모양으로 바뀌었고 O-T2X-R은 다섯 프레임 내내 같은 모양이었다. O-FR은 같은 미세 이동 입력에서 O-T2X-R과 최대 한 단계 차이이므로 이 번쩍임이 없다.

## 한계

- 반올림 표는 RTX 3060 Ti(드라이버 621.24)에서 잰 값이다. 다른 GPU나 드라이버는 반올림이 다를 수 있다. 표가 맞지 않으면 alpha 한 단계 차이가 출력을 최대 약 20단계 바꾸므로 그 GPU에서 `srgb_rounding_probe.cpp`를 다시 실행해 표를 만들어야 한다. 정확한 sRGB 곡선을 쓰면 표 없이도 동작하지만 이 GPU에서 최대 22단계까지 달랐다.
- 색을 반올림하지 않으므로 ④와 최대 한 단계(1/255)가 다르다. 바이트 단위로 같아야 하면 `FUSED_COLOUR 1`을 쓰고 AA 시간 이득이 줄어든다(Bistro Smoke −5.8%).
- 품질은 ④와 같으므로 ④의 한계(물체 움직임 미처리, 이동 중 오정렬 잔상, Minecraft 이음매)도 그대로다. `Improved`의 이동 구간 PSNR 이득(최종 조합이 ④보다 Bistro +0.49 dB, Minecraft +1.55 dB)은 없다.
- velocity를 neighborhood blending 패스 안에서 depth로 계산해 이동 중에도 velocity 패스를 없애는 변형(`experiment/final-smaa-demo-fused-t2xr-depth-velocity`의 FRD, FRP)은 이동 프레임에서 ④와 최대 78단계 달라 이어 가지 않았다. 그 브랜치의 시간은 immediate constant buffer 표로 잰 Smoke뿐이다.
- 데모에서는 SMAA 패널의 Temporal method에 `T2x-R Fast`(`R` 키 네 번째)로 들어 있다. 기준선(`baseline/final-smaa-demo`)에는 넣지 않았다. `Improved`를 대신할지는 사용자가 정한다.
