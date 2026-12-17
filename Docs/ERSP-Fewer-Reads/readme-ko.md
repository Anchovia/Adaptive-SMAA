# ERSP의 읽기 줄이기: 화질 확인 (2026-12-17)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

브랜치 `experiment/ersp-fewer-reads`. `validation/ersp-np-quality`(0ae4077)에서 갈라졌다. 이 문서는 화질만 다룬다. 시간은 아직 재지 않았다.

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

## 정리

- VD와 PH는 출력이 ERSP와 같다. 둘을 합친 O-ERSP-VDPH도 같다. 동적으로 줄어드는 읽기는 화소당 대략 VD 1회(섞지 않는 화소), PH 2회(선택되지 않은 화소)다. PH는 R8 쓰기가 하나 늘어난다.
- BW는 정지 화면 2-위상 깜빡임을 만든다. 채택하지 않는다.
- 다음 단계는 O-ERSP-VD, O-ERSP-PH, O-ERSP-VDPH, O-FR-VD를 ④, O-FR, O-ERSP와 함께 시간 재기다. temporal 시간(velocity + resolve + 추가 패스)을 이동·정지로 나눠 ④ 대비로 비교한다. 화질이 같으므로 시간만으로 판단할 수 있다.
