# ERSP에서 이전 edge 검사를 뺀 경우의 화질 (2026-12-17)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

브랜치 `validation/ersp-np-quality`. `validation/ersp-selection-split-timing`(e08bc7e)에서 갈라졌고 렌더링 코드는 바꾸지 않았다. 분석 스크립트 `Tools/Validation/analyze_ersp_np_quality.py`만 더했다.

## 왜 봤나

`Docs/ERSP-Selection-Split-Timing/readme-ko.md`에서 ERSP의 이전 edge 검사(재투영한 이전 raw edge를 3곳 읽음)가 neighborhood 패스에서 약 10 µs를 쓴다는 것을 확인했다. 이 검사를 뺀 진단 모드 O-ERSP-NP는 temporal 시간이 ④보다 이동 구간에서 Bistro 22%, Minecraft 19% 짧았다. 그래도 T2x-R Fast(O-FR)보다는 5.8 / 8.8 µs 길었다. 이 검사가 빠졌을 때 화면에 무엇이 생기는지 확인했다.

## 조건

- 실행 파일은 시간 측정과 같다(SHA-256 329327CA…DA, c333459를 다시 빌드).
- 캡처는 `IMPROVED_SMAA_ONLY=SS-REF,O-1X,O-T2X-R,O-FR,O-ERSP,O-ERSP-NP`, `-Mode Capture -QualityOnly`로 돌렸다. 해상도 1920×1061, 240프레임(정지 60, 이동 120, 정지 60)이다.
- 두 실행 모두 PASS였고, 실행 전후 CMAA2 프로세스는 0개였다.
- 이번 O-ERSP 240장은 c62 캡처의 O-ERSP와 두 장면 모두 240/240 바이트가 같았다.

| 장면 | 캡처 |
|---|---|
| Bistro | `D:/SMAAResearchCaptures/c64/np-cap-bistro-try1/capture/bistro/20261217_192013/` |
| Minecraft | `D:/SMAAResearchCaptures/c64/np-cap-minecraft-try1/capture/minecraft/20261217_192310/` |

분석 결과는 `D:/SMAAResearchCaptures/c64/np-analysis/np_quality.json`, 확대 시트는 `D:/SMAAResearchCaptures/c64/np-sheets/`에 있다.

구간은 정지(앞) f6–59, 이동 f61–179, 정지(뒤) f201–230이다. 지표는 다음과 같다.

- PSNR: SS-REF(슈퍼샘플 공간 기준) 대비 값이다. temporal 정답이 아니다.
- 교대: 앞 프레임과 비교해 한 채널이라도 8단계 넘게 바뀐 화소의 비율이다.

## 결과

### 구간별 지표

PSNR(dB) / 교대(%)다.

| 장면 | 구간 | ④ O-T2X-R | O-FR | O-ERSP | O-ERSP-NP |
|---|---|---|---|---|---|
| Bistro | 정지(앞) | 42.444 / 0.000 | 42.444 / 0.000 | 42.203 / 0.005 | 42.062 / 0.066 |
| Bistro | 이동 | 40.373 / 4.362 | 40.374 / 4.362 | 40.266 / 4.516 | 40.314 / 4.521 |
| Bistro | 정지(뒤) | 41.864 / 0.000 | 41.863 / 0.000 | 41.646 / 0.007 | 41.511 / 0.095 |
| Minecraft | 정지(앞) | 38.740 / 0.000 | 38.740 / 0.000 | 38.633 / 0.040 | 38.379 / 0.310 |
| Minecraft | 이동 | 34.388 / 25.522 | 34.389 / 25.519 | 34.345 / 25.531 | 34.321 / 25.551 |
| Minecraft | 정지(뒤) | 36.385 / 0.000 | 36.388 / 0.000 | 36.266 / 0.070 | 36.137 / 0.527 |

O-1X의 정지(뒤) PSNR은 Bistro 39.232, Minecraft 34.654다.

정지(뒤) 구간에서 NP와 ERSP가 다른 정도는 다음과 같다.

- 8단계 넘게 다른 화소: Bistro 0.044%, Minecraft 0.228%
- NP에서만 교대하는 화소: Bistro 0.088%, Minecraft 0.457%
- ERSP에서만 교대하는 화소: 두 장면 모두 0%

### 정지 화면의 2-위상 깜빡임

f202–230(29프레임)에서 NP만 교대하는 화소를 셌다.

- 개수: Bistro 1,784개, Minecraft 9,307개다.
- 모든 화소가 29프레임 중 25프레임 이상 바뀌었다. 잠깐 생기는 것이 아니라 정지해 있는 동안 계속 매 프레임 바뀐다.
- f212→f213 진폭은 중앙값 31 / 23단계, 최댓값 170 / 161단계다(Bistro / Minecraft).
- 같은 화소에서 O-1X는 변화가 0이었다. 장면은 실제로 멈춰 있다.
- 이 화소들의 SS-REF 대비 평균 오차는 NP 23.0 / 19.6, ERSP 19.8 / 15.6이었다.

원본 PNG를 nearest로 확대해 직접 봤다.

| 장면 | 위치 | 프레임 | 본 것 |
|---|---|---|---|
| Bistro | (994,525) 주황 물체 왼쪽 위 모서리 | f210–215 | NP는 (6,9,10) 어두운 색과 (105,95,180) 보라색을 매 프레임 오간다. ERSP와 ④는 (105,94~95,180)으로 고정이다. 시트: `p_bistro_still_f212-215_roi982,517.png` |
| Minecraft | (1652,991) 잔디 위 파란 점 | f210–215 | NP는 파란 점이 2화소 폭과 1화소 폭으로 매 프레임 바뀐다. (79,144,189)과 (44,131,28)을 오간다. ERSP와 ④는 2화소로 고정이다. 시트: `p_minecraft_still_f212-215_roi1640,983.png` |
| Bistro | (1043,319) 장식 철제 곡선 | f212–215 | NP의 안쪽 경계 화소 몇 개가 프레임마다 밝기를 바꾼다. 선이 끊기지는 않는다. 시트: `c_bistro_still_f212-215_roi1043,319.png` |

두 예시 화소 값은 파일을 다시 읽어도 같았다(f210–215 여섯 장 모두 위 두 값이 번갈아 나옴).

### 이동 중 경계의 계단

- Minecraft f100–105, 흰 블록 위쪽 경계와 초록 줄(ROI 690,690,40,24, 시트 `m_minecraft_move_f100-105_roi690,690.png`)을 봤다.
  - NP는 수평 경계 일부가 1화소 위아래로 어긋나 짧은 계단이 생긴다(696, 701–702행).
  - 여섯 프레임에서 NP와 ERSP가 8단계 넘게 다른 화소는 117개였고, 최대 차이는 59단계였다.
  - 같은 ROI에서 ERSP와 ④의 차이는 프레임당 3개 이하였다.
- Bistro f100–105 의자 영역(`m_bistro_move_f100-105_roi1290,614.png`)에서는 ERSP와 구별되는 결함을 찾지 못했다.
- Bistro 이동 구간 PSNR은 NP가 ERSP보다 0.05 dB 높았다.

## 원인

ERSP(variant 5)의 band는 `EDGE_DETAIL_RANGE 0`이다. 제곱근 공간에서 이전 spatial 색과의 차이가 3/255보다 크고 32/255보다 작은 화소만 고른다.

한 jitter 위상에서만 edge가 되는 화소는 두 위상의 색 차이가 이 상한을 넘는 경우가 많다. 위 Bistro 예시의 파란 채널은 제곱근 공간에서 약 0.64만큼 다르다. 이런 화소는 band로 잡히지 않는다. 이전 edge 검사가 있으면 앞 프레임(다른 위상)의 edge로 잡힌다.

이 검사를 빼면 한 위상에서는 현재 edge로 골라져 두 위상 평균이 나온다. 다른 위상에서는 고르지 않아 그 위상의 spatial 색이 그대로 나온다. 정지 화면에서는 이것이 매 프레임 교대로 보이고, 이동 중에는 경계 일부만 resolve되어 계단이 남는다.

## 판정

- O-ERSP-NP는 채택하지 않는다.
- 정지 화면에서 ④와 ERSP에 없는 2-위상 깜빡임이 Bistro 1,784개, Minecraft 9,307개 화소에서 계속 생긴다.
- 이동 중에는 Minecraft 경계에 계단이 남는다.
- 시간도 FR보다 길다.
- 이전 edge 검사는 jitter를 켠 경계 선택에서 빼면 안 되는 부분이다. 따라서 경계 선택 비용 가운데 이 10 µs는 화질을 지키는 데 필요한 비용이다.
