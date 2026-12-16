# T2x-R Fast의 depth velocity를 velocity 패스와 비트 단위로 맞추기

작성 2026-12-16. 브랜치 `experiment/fused-depth-velocity-diagnostic`. `experiment/final-smaa-demo-fused-t2xr-depth-velocity`(552da4a)에서 분기했다.

## 배경

FRD(T2x-R Fast에서 velocity를 neighborhood 패스 안에서 depth로 계산하고 velocity 패스를 없앤 구성)는 ④(O-T2X-R)와 출력이 달랐다. 이번 Bistro 재캡처에서도 이동 구간 121프레임이 달랐고, 한 프레임 평균 518화소, 최대 78단계 차이였다(`D:/SMAAResearchCaptures/c63/velocity-diag-bistro`). velocity의 아주 작은 차이가 alpha 8비트 코드를 한 단계 바꾸고, resolve 가중치 `0.5·saturate(1 − sqrt(|a_c² − a_p²|/5)·30)`가 그 한 단계를 크게 키운다.

## 원인

RTX 3060 Ti, 드라이버 621.24에서 쟀다. velocity 패스와 FRD 사이에 반올림이 다른 곳이 네 군데 있었다.

1. **velocity 패스의 texcoord.** velocity 패스는 프레임워크 전체화면 삼각형이 보간한 texcoord를 쓴다. 이 GPU는 각 축을 `RZ((화소 + 0.5) × step)`으로 만들고, step도 `RZ(2·다른 축 크기 × 2 × RN(1 / (2W·2H)))`이다(RZ는 0 방향 절삭, RN은 최근접). `(화소 + 0.5) / W`와는 모든 화소에서 1~3 ulp 다르다. SMAA 패스의 삼각형은 u는 같고 v는 다르게 보간한다(v = 1인 꼭짓점에서 시작하는 평면이라 반올림이 다르다). 그래서 neighborhood 패스의 texcoord.y를 그대로 쓸 수도 없다.
2. **float16 저장.** velocity를 R16G16_FLOAT render target에 쓸 때 0 방향으로 자른다. 같은 GPU에서 셰이더의 `f32tof16`도 0 방향이었다. 텍스처 값은 0 방향 변환과 78%, 최근접 짝수 변환과 35% 화소에서 같았고, 나머지는 1번의 texcoord 차이에서 왔다.
3. **FXC 상수 접기.** 기존 FRD 코드는 `(화소 + 0.5) * SMAA_RT_METRICS.xy` 뒤의 `* 2 − 1`이 상수와 함께 `mad(x, 2/W, −1)` 하나로 접혔다. velocity 패스는 보간된 texcoord에 `mad(t, 2, −1)`을 한다.
4. **R16G16_FLOAT bilinear 필터.** blend되는 화소는 velocity 텍스처를 두 좌표에서 선형 샘플한다. 이 GPU의 필터는 다음과 같았다.
   - 정규화 좌표를 소수 21비트로 내림하고, 텍스처 크기를 곱하고 0.5를 뺀 뒤 소수 8비트로 반올림한다(0.5는 올림).
   - 모서리 가중치는 `w11 = (tx·ty + 128) >> 8`, `w10 = tx − w11`, `w01 = ty − w11`, `w00 = 256 − tx − ty + w11`이다. 네 값의 합은 항상 256이다.
   - 채널마다 가중치가 0이 아닌 텍셀 중 가장 큰 float16 지수 E를 찾고, 각 텍셀을 `2^(E−14)` 단위로 0 방향 절삭한다.
   - 정확히 더하고 256으로 나눈 뒤 float16으로 반올림한다(동률은 0에서 먼 쪽).

## 바꾼 것

- `FUSED_VELOCITY 5`(검증 모드 `O-FRDE`, `A-FRDE`): 변형 1과 같은 depth 계산에 위 규칙을 넣었다. `FusedPassTexcoord`가 1번, `f32tof16`가 2번, `FusedMulTowardZero`의 정수 비교가 3번(상수 접기가 생기지 않음), `FusedLinearFilter*`가 4번이다. 가중치 0인 텍셀은 계산하지 않는다.
- `SMAA.cpp`: `FUSED_TEXCOORD_STEP` define을 해상도에서 계산해 넘긴다.
- `FUSED_VELOCITY 4`(검증 모드 `O-FRDX`, `A-FRDX`) 진단은 변형 5 기준으로 바꿨다. 화면 출력은 ④ 프레임이고, 진단 출력 RGB에 화소별 velocity·필터·alpha 차이를 비트로 쓴다.
- 변형 0, 1, 3의 바이트코드는 HEAD와 같다(FXC, Original과 Adaptive 각각).
- 측정 도구: `Tools/Validation/texcoord_interpolation_probe.cpp`, `velocity_filter_probe.cpp`(창 없는 D3D11 프로그램, 데모를 실행하지 않음), `check_velocity_hardware_rules.py`(probe 출력에 위 규칙 대조), `analyze_velocity_diagnostic.py`(진단 캡처 집계).

## 확인

| 검사 | 결과 |
|---|---|
| texcoord probe 1920×1061, 1280×720, 2560×1440, 1917×1063, 3840×2160, 1000×777 | 6개 크기 모두 u, v 불일치 0 |
| filter probe 64×64 무작위 262,144, 1920×1061 무작위 262,144, 가장자리(좌표 −1.5~+1.5화소 밖 포함) 65,536 | 두 채널 모두 불일치 0 |
| 진단 O-FRDX, Bistro 이동 120프레임 | 화소 velocity 불일치 0 / 244,454,400, 필터 불일치 0 / 4,894,056(blend 화소), alpha 코드 불일치 0 |
| 진단 O-FRDX, Minecraft 이동 120프레임 | 화소 velocity 불일치 0 / 244,454,400, 필터 불일치 0 / 32,368,266(blend 화소), alpha 코드 불일치 0 |
| O-FRDE vs O-T2X-R, Bistro와 Minecraft 240프레임 | 두 장면 모두 240/240 PNG 같음 |
| A-FRDE vs A-T2X-R, Bistro와 Minecraft 240프레임 | 두 장면 모두 240/240 PNG 같음 |

캡처는 `D:/SMAAResearchCaptures/c63/velocity-exact-bistro`, `velocity-exact-minecraft`, `velocity-exact-bistro-adaptive`에 있다. 숨김 창, 1920×1061, warm-up 60 뒤 정지 60·이동 120·정지 60 프레임이다. 같은 실행의 O-FR도 O-T2X-R과 240/240 같았다.

이전 필터 모델(8비트 위치 짝수 반올림, float32 lerp, float16 짝수 반올림)은 같은 진단에서 blend 화소 175,002개가 sampler와 달랐다.

## 한계

- 규칙은 이 GPU와 드라이버에서 잰 것이다. 다른 GPU에서는 ④의 velocity 자체가 그 GPU의 반올림을 따른다. 그때 변형 5는 변형 1과 같은 계산이 되고, ④와의 차이는 그 GPU의 반올림 차이만큼 생길 수 있다.
- 필터 규칙은 64×64와 1920×1061 텍스처에서만 확인했다. 좌표 21비트 절삭이 더 큰 텍스처에서도 같은지는 보지 않았다.
- 시간은 이 브랜치에서 재지 않았다. 아래 "시간" 절을 본다.

## 시간 (탈락)

최종 T2x-R Fast 위에서 단계별 타이머로 쟀다(`validation/fused-depth-velocity-exact-timing` 02fdc43, 문서 `Docs/Fused-Depth-Velocity-Exact-Timing/readme-ko.md`, 4,800프레임×6회). 이동 구간 temporal 시간은 다음과 같다.

| 장면 | ④ O-T2X-R | O-FR | O-FRDE |
|---|---:|---:|---:|
| Bistro | 62.6 µs | 43.5 µs | 62.7 µs |
| Minecraft | 64.8 µs | 44.5 µs | 167.5 µs |

- velocity 패스(약 25 µs)를 없앤 대신 neighborhood 패스가 FR보다 Bistro 43 µs, Minecraft 148 µs 길어졌다.
- blend 화소가 Minecraft 이동 구간에서 13.24%(Bistro 2.00%)이고, 이 화소마다 depth velocity를 최대 8번 다시 계산한다.
- Minecraft에서 ④보다 길어 탈락이다. 출력은 맞출 수 있지만 시간 이득이 없다.
