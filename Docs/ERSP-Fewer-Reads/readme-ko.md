# ERSP의 읽기 줄이기: 화질과 시간 (2026-12-17)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

브랜치 `experiment/ersp-fewer-reads`. `validation/ersp-np-quality`(0ae4077)에서 갈라졌다. 화질을 먼저 확인하고 그 뒤 시간을 쟀다.

## 왜 했나

FXC로 컴파일한 ERSP(O-ERSP) 셰이더를 보면 시간이 대체로 읽기 횟수를 따른다. 전체 화면 읽기 하나가 약 2–3 µs다(`Docs/ERSP-Selection-Split-Timing/readme-ko.md`). 계산은 그대로 두고 읽기만 줄일 수 있는 곳이 세 군데 있었다.

1. **VD (velocity 재사용)**: SMAA neighborhood blending은 섞지 않는 화소에서 velocity 알파를 채우려고 가운데 velocity를 이미 읽는다. 그런데 fused resolve가 같은 texel을 point로 한 번 더 읽는다.
2. **BW (blend weight로 선택)**: 현재 프레임 선택이 raw edge 3곳을 읽는다. neighborhood blending이 이미 읽은 blend weight 3곳도 같은 네 변에 있다.
3. **PH (이전 선택 저장)**: 이전 프레임 검사가 재투영 위치에서 이전 raw edge 3곳을 읽는다. 이전 프레임이 자기 검사 결과를 써 두면 1곳만 읽으면 된다.

세 가지를 각각 따로 켜고 끌 수 있게 만들고, 화질부터 확인했다.

## 구현

- `Projects/CMAA2/SMAA/FusedT2xReprojection.hlsl`에 매크로 3개를 더했다.
  - `FUSED_VELOCITY_REUSE`: `SMAANeighborhoodBlendingPS`와 같은 계산을 fused 셰이더 안에 복사했다(원본 `SMAA.hlsl`은 건드리지 않았다). 섞지 않는 화소는 SMAA가 읽은 velocity를 그대로 쓴다. 섞는 화소만 예전처럼 point로 읽는다.
  - `EDGE_SELECT_BLEND`: 현재 선택을 SMAA의 섞기 조건(`dot(a,1) >= 1e-5`)으로 바꾼다. 위치는 raw edge 검사와 같은 네 변(자기, 오른쪽, 아래)이다. 다만 weight가 0인 edge는 빠진다.
  - `EDGE_PREVIOUS_FLAG`: 현재 검사 결과를 R8 target(SV_TARGET2)에 쓴다. 다음 프레임은 재투영 위치의 flag 1곳만 읽는다(t10). 한 run의 첫 프레임은 이전 flag가 없다. 그래서 예전처럼 raw edge를 읽고 flag만 쓴다(값 2).
- `SMAA.cpp`/`SMAA.h`: edgeImpl 7–11 technique, flag target 두 장(ping-pong)과 유효 여부를 더했다. history reset 뒤 첫 프레임이나 다른 mode의 프레임이 끼면 유효 여부가 꺼진다.
- `vaSMAAWrapperDX11.cpp`: edgeImpl 7–11을 허용한다. 7은 edge 선택이 없는 T2x-R Fast(O-FR)에도 허용한다.
- 새 mode는 다음과 같다(`ImprovedSmaaValidation.inl`의 캡처·시간 목록).

| mode | edgeImpl | 내용 |
|---|---|---|
| O-FR-VD | 7 | O-FR + VD |
| O-ERSP-VD | 7 | O-ERSP + VD |
| O-ERSP-BW | 8 | O-ERSP + BW |
| O-ERSP-PH | 9 | O-ERSP + PH |
| O-ERSP-VDPH | 10 | O-ERSP + VD + PH |
| O-ERSP-ALL | 11 | O-ERSP + VD + BW + PH |

### 컴파일 결과

fxc 10.0.26100.0, `/O3 /T ps_4_1`, Ultra, `SMAA_REPROJECTION=1`, 1920×1061 정의로 컴파일했다. 기존 ERSP와 FR의 어셈블리는 변경 전과 같았다.

| 셰이더 | 명령 수 | sample | ld |
|---|---|---|---|
| O-FR | 63 | 11 | 1 |
| O-FR-VD | 63 | 11 | 1 |
| O-ERSP | 150 | 11 | 8 |
| O-ERSP-VD | 150 | 11 | 8 |
| O-ERSP-BW | 137 | 11 | 5 |
| O-ERSP-PH | 139 | 11 | 6 |
| O-ERSP-VDPH | 139 | 11 | 6 |
| O-ERSP-ALL | 127 | 11 | 3 |

VD는 정적 개수가 같다. point velocity 읽기가 SMAA가 섞는 분기 안으로 옮겨갔기 때문이다. 섞지 않는 화소(대부분)에서는 한 번 덜 읽는다. BW는 현재 raw edge 3곳이 빠지고, PH는 이전 raw edge 3곳이 flag 1곳으로 바뀐다. PH는 대신 R8 쓰기가 하나 늘어난다.

## 조건

- Release x64로 빌드했다(실행 파일 SHA-256 CA715A5C…0714).
- 캡처는 `IMPROVED_SMAA_ONLY=O-FR,O-FR-VD,O-ERSP,O-ERSP-VD,O-ERSP-BW,O-ERSP-PH,O-ERSP-VDPH,O-ERSP-ALL`, `-Mode Capture -QualityOnly`로 돌렸다. 해상도 1920×1061, 240프레임(정지 60, 이동 120, 정지 60)이다.
- 세 장면 모두 첫 시도에 PASS였다. 실행 전후 CMAA2 프로세스는 0개였다.
- SS-REF, ④(O-T2X-R), O-1X는 c64 캡처(`Docs/ERSP-NP-Quality/readme-ko.md`)를 썼다. 이번 O-FR과 O-ERSP는 c64의 것과 두 장면 모두 240/240 디코딩 RGB가 같았다. 따라서 두 캡처의 프레임은 같은 화면이다.

| 장면 | 캡처 |
|---|---|
| Bistro | `D:/SMAAResearchCaptures/c65/fr-cap-bistro-try1/capture/bistro/20261217_203825/` |
| Minecraft | `D:/SMAAResearchCaptures/c65/fr-cap-minecraft-try1/capture/minecraft/20261217_204251/` |
| Bistro 물체(정지 카메라, 스쿠터 이동) | `D:/SMAAResearchCaptures/c65/fr-cap-bistro-object-try1/capture/bistro-object/20261217_204659/` |

분석 스크립트는 `Tools/Validation/analyze_ersp_fewer_reads_quality.py`다. 결과는 `D:/SMAAResearchCaptures/c65/analysis-{bistro,minecraft,bistro-object}/fewer_reads_quality.json`, 확대 시트는 `D:/SMAAResearchCaptures/c65/sheets/`에 있다.

## 결과

### VD, PH: 출력이 같다

세 장면 모두 240/240프레임에서 디코딩 RGB가 바이트 단위로 같았다. 다른 화소는 0개다.

| 비교 | Bistro | Minecraft | Bistro 물체 |
|---|---|---|---|
| O-FR-VD = O-FR | 240/240 | 240/240 | 240/240 |
| O-ERSP-VD = O-ERSP | 240/240 | 240/240 | 240/240 |
| O-ERSP-PH = O-ERSP | 240/240 | 240/240 | 240/240 |
| O-ERSP-VDPH = O-ERSP | 240/240 | 240/240 | 240/240 |

출력이 같으므로 VD와 PH는 화질 문제가 없다. 남은 것은 실제로 시간이 줄어드는지다.

### BW: 정지 화면에서 깜빡인다 (채택하지 않음)

PSNR(dB, SS-REF 대비) / 교대(%, 앞 프레임과 비교해 8단계 넘게 바뀐 화소 비율)다. 구간은 정지(앞) f6–59, 이동 f61–179, 정지(뒤) f201–230이다.

| 장면 | 구간 | ④ O-T2X-R | O-FR | O-ERSP | O-ERSP-BW | O-ERSP-ALL |
|---|---|---|---|---|---|---|
| Bistro | 정지(앞) | 42.444 / 0.000 | 42.444 / 0.000 | 42.203 / 0.005 | 42.141 / 0.018 | 41.895 / 0.042 |
| Bistro | 이동 | 40.373 / 4.362 | 40.374 / 4.362 | 40.266 / 4.516 | 40.210 / 4.523 | 40.014 / 4.532 |
| Bistro | 정지(뒤) | 41.864 / 0.000 | 41.863 / 0.000 | 41.646 / 0.007 | 41.578 / 0.032 | 41.255 / 0.072 |
| Minecraft | 정지(앞) | 38.740 / 0.000 | 38.740 / 0.000 | 38.633 / 0.040 | 38.493 / 0.145 | 37.430 / 0.521 |
| Minecraft | 이동 | 34.388 / 25.522 | 34.389 / 25.519 | 34.345 / 25.531 | 34.289 / 25.553 | 33.881 / 25.568 |
| Minecraft | 정지(뒤) | 36.385 / 0.000 | 36.388 / 0.000 | 36.266 / 0.070 | 36.121 / 0.224 | 35.278 / 0.739 |

f202–230(29쌍)에서 ERSP는 그대로인데 BW만 25쌍 이상 8단계 넘게 바뀌는 화소를 셌다.

| 장면 | O-ERSP-BW | O-ERSP-ALL | (참고) O-ERSP-NP |
|---|---|---|---|
| Bistro | 501 | 1,316 | 1,784 |
| Minecraft | 3,143 | 13,639 | 9,307 |
| Bistro 물체 | 265 | 767 | – |

NP 값은 `Docs/ERSP-NP-Quality/readme-ko.md`의 수치다.

원본 PNG를 nearest로 확대해 직접 확인했다.

- **Minecraft (600,588) 36×20, f211–216, 10배** (`minecraft_settled_600_588_z10.png`): 돌과 풀 블록 경계(y≈607)에서 BW는 f211, f213, f215에 밝은 초록 띠가 나타나고 f212, f214, f216에는 사라진다. 카메라가 멈춘 동안 매 프레임 바뀐다. ALL은 띠가 더 길다. ④와 ERSP는 여섯 프레임 모두 같다.
- **Bistro (906,442) 40×16, f211–216, 10배** (`bistro_settled_906_442_z10.png`): 파란 가로 줄과 그 아래 화소가 BW와 ALL에서만 두 값을 오간다. 예를 들어 (912,450)은 BW에서 (50,44,134)와 (51,42,109)를 번갈아 낸다. ERSP와 ④는 (51,42,109)로 고정이다. (933,453), (943,451)도 같은 식으로 교대한다.
- **Minecraft 이동 (1540,566) 40×24, f100–105, 8배** (`minecraft_moving_1540_566_z8.png`): 아래쪽 밝은 가로 선이 BW에서만 f101, f103에 밝은 조각으로 끊긴다. ERSP와 ④는 고른 선이다.

원인은 다음과 같다. 양쪽 끝이 없는 긴 직선 edge는 SMAA area weight가 0이다. raw edge 검사는 이런 화소를 고르지만 BW는 고르지 못한다. jitter가 두 위상을 오가며 edge가 한쪽 위상에만 잡히는 곳이 있다. 그 위상에서는 현재 검사(BW)가 0이다. 이전 위상에는 edge가 없으므로 이전 검사도 0이다. 그래서 resolve가 빠진 spatial 값이 그대로 나온다. 다른 위상에서는 이전 raw edge가 잡혀서 resolve된다. 결국 두 프레임마다 resolve 여부가 바뀐다. ALL은 이전 검사도 blend flag로 바꾸므로 같은 화소를 두 검사가 모두 놓쳐 더 많이 깜빡인다.

NP와 같은 종류의 결함이다. BW는 채택하지 않는다. 현재 선택은 raw edge로 해야 한다.

## 시간

### 조건

- 실행 파일은 화질 캡처와 같다(SHA-256 CA715A5C…0714).
- RTX 3060 Ti, 1920×1080 borderless 전체 화면, VSync Off, SMAA Ultra, `IMPROVED_SMAA_STAGES=1`, `IMPROVED_SMAA_ONLY=O-T2X-R,O-FR,O-FR-VD,O-ERSP,O-ERSP-VD,O-ERSP-PH,O-ERSP-VDPH`.
- 실행마다 300프레임 warm-up 뒤 4,800프레임을 6회 쟀다. 일곱 모드는 실행 안에서 번갈아 돌았다. 240프레임 시간축(정지 60, 이동 120, 정지 60)을 반복한다.
- 장면마다 시작 전에 GPU가 P8(유휴)로 내려오기를 기다렸다.
- 두 실행 모두 내부 검증 PASS였다. 실행 전후 CMAA2 프로세스는 0개였다.
- temporal 시간은 `analyze_temporal_time.py`(`validation/fused-depth-velocity-exact-timing` 02fdc43)로 구했다. 정의는 AA 전체 시간에서 같은 실행 ④의 edge, weight, neighborhood 시간을 뺀 값이다.
- 같은 실행의 ④, O-FR, O-ERSP 값은 c64(`Docs/ERSP-Selection-Split-Timing/readme-ko.md`)와 0.6 µs 안에서 같았다.

| 장면 | AutoBench(`Projects/CMAA2/AutoBench/`) | 분석 |
|---|---|---|
| Bistro | 20261217_205833 | `D:/SMAAResearchCaptures/c66/analysis/` |
| Minecraft | 20261217_211037 | 같은 폴더 |

### temporal 시간

단위는 µs다. 괄호 안은 ④와의 차이(실행별로 짝지은 95% 구간)와 ④ temporal 시간 대비 비율이다.

| 방식 | Bistro 이동 | Bistro 정지 | Minecraft 이동 | Minecraft 정지 |
|---|---|---|---|---|
| ④ O-T2X-R | 62.8 | 54.9 | 64.9 | 55.3 |
| O-FR | 43.5 (−19.3 [−19.5, −19.1], 69.3%) | 15.1 (−39.7, 27.6%) | 44.0 (−20.9 [−21.6, −20.2], 67.8%) | 15.7 (−39.6, 28.4%) |
| O-FR-VD | 42.0 (−20.8 [−21.3, −20.3], 66.9%) | 15.2 (−39.7, 27.6%) | 43.0 (−21.8 [−22.6, −21.1], 66.3%) | 15.1 (−40.3, 27.2%) |
| O-ERSP | 59.8 (−3.1 [−3.3, −2.8], 95.1%) | 38.0 (−16.9, 69.2%) | 62.8 (−2.1 [−2.7, −1.5], 96.8%) | 40.8 (−14.5, 73.8%) |
| O-ERSP-VD | 58.5 (−4.3 [−4.8, −3.9], 93.1%) | 38.0 (−16.9, 69.3%) | 63.0 (−1.8 [−2.7, −1.0], 97.2%) | 40.5 (−14.8, 73.2%) |
| O-ERSP-PH | **54.2** (−8.6 [−9.2, −8.0], 86.3%) | **33.1** (−21.8, 60.3%) | **57.9** (−7.0 [−7.9, −6.1], 89.2%) | **35.4** (−20.0, 63.9%) |
| O-ERSP-VDPH | 55.5 (−7.3 [−7.9, −6.6], 88.4%) | 35.9 (−19.0, 65.4%) | 59.2 (−5.6 [−6.5, −4.7], 91.3%) | 36.4 (−18.9, 65.9%) |

### AA 전체 시간 (④ 대비)

| 방식 | Bistro 전체 | Bistro 이동 | Minecraft 전체 | Minecraft 이동 |
|---|---:|---:|---:|---:|
| O-FR | −18.28% | −11.60% | −13.13% | −8.21% |
| O-FR-VD | −18.73% | −12.50% | −13.47% | −8.58% |
| O-ERSP | −6.18% | −1.83% | −3.60% | −0.82% |
| O-ERSP-VD | −6.57% | −2.61% | −3.62% | −0.72% |
| O-ERSP-PH | −9.42% | −5.17% | −5.84% | −2.75% |
| O-ERSP-VDPH | −8.13% | −4.37% | −5.31% | −2.21% |

### 읽은 것

- **PH**: 출력은 ERSP와 같다. temporal 시간은 모든 구간에서 ERSP보다 4.9–5.6 µs 짧다. 이전 edge 검사 몫(약 10 µs, `Docs/ERSP-Selection-Split-Timing/readme-ko.md`)이 절반 정도로 줄었다. R8 쓰기가 하나 늘었지만 읽기 2회가 줄어든 쪽이 더 컸다. 이동 구간에서 ④ 대비 여유가 Bistro 3.1 → 8.6 µs, Minecraft 2.1 → 7.0 µs로 커졌다.
- **VD**: ERSP에서는 Bistro 이동 −1.3 µs, Minecraft 이동 +0.2 µs(구간이 겹침), 정지 0 근처다. 효과가 거의 없다. PH와 합치면 PH만 켰을 때보다 오히려 1.0–2.8 µs 길다. 어셈블리 차이는 velocity 점 읽기가 SMAA 분기 안으로 들어간 것뿐이다. 원래는 이 읽기가 분기와 상관없이 blendTex 읽기와 함께 나갈 수 있었다. VD에서는 분기가 정해진 뒤에야 나가므로 history 읽기까지 기다리는 사슬이 길어진 것으로 보인다. 이 원인은 확인하지 않았다.
- **O-FR-VD**: 출력은 O-FR과 같다. 이동 구간이 1.0–1.5 µs 짧고 정지는 −0.6~+0.1 µs다. FR 쪽에서는 작지만 손해 없는 이득이다.
- ERSP-PH도 여전히 O-FR보다 이동 구간에서 Bistro 10.7 µs, Minecraft 13.9 µs 길다. 남은 차이는 band 검사(이전 색과 velocity를 모든 화소에서 읽음)와 남은 이전 flag 읽기 1회, flag 쓰기다.

## 정리

- VD와 PH는 출력이 ERSP와 같다. 둘을 합친 O-ERSP-VDPH도 같다.
- BW는 정지 화면 2-위상 깜빡임을 만든다. 채택하지 않는다.
- 시간은 PH만 의미가 있다. O-ERSP-PH는 같은 화면을 ERSP보다 약 5 µs 짧게 만든다. temporal 시간이 ④의 86.3% / 89.2%(이동), 60.3% / 63.9%(정지)다.
- VD는 ERSP에서 효과가 없고 PH와 함께 켜면 느려지므로 쓰지 않는다. FR에서는 1 µs 안팎의 작은 이득이 있다.
- 다음 후보는 논문 구성(A-ERSP-OV)에 PH를 붙이는 것이다. 모드 목록만 더하면 된다(variant 5, 물체 velocity, edgeImpl 9). A-ERSP-OV와 출력이 같은지 확인하고 A-T2X-R 대비로 시간을 재야 한다.
