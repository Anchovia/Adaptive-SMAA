# AVLG32를 원본 SMAA로 잰 AA 시간 (2026-12-15)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. Adaptive SMAA와 temporal 구성의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

## 목적

누적 history 문서 다섯 개(`Docs/AERSP-OV-History-Cheap`, `-Linear`, `-Gate-Sweep`, `-Thin-Chain`, `-Thin-Cost`)는 Adaptive SMAA 모드(A-)의 AA 시간을 원본 SMAA의 ④(O-T2X-R)와 비교했다. A- 모드의 시간에는 Adaptive SMAA가 줄인 공간 처리 시간이 들어 있어, 그 비교로는 temporal 처리 자체가 ④보다 빠른지 알 수 없다. Adaptive SMAA와 temporal 개선은 별개의 기여이므로 temporal의 속도는 같은 공간 SMAA끼리 비교해야 한다. 이 브랜치(`validation/aersp-ov-avlg32`, b24634b에서 분기)에서 원본 SMAA 위의 O-ERSP-OV-AVLG32를 처음 재고 O-ERSP-OV, ④와 같은 실행에서 비교했다.

## 조건

- 실행 파일은 b24634b 빌드(SHA-256 앞 16자 `ACDC58A734925CA6`, c59와 같음)이고 렌더러 변경은 없다(`renderer_dirty` false).
- `-improvedSmaaBenchmark`의 IMPROVED_SMAA_ONLY를 O-T2X-R, O-ERSP-OV, O-ERSP-OV-AVLG32, A-ERSP-OV, A-ERSP-OV-AVLG32로 두고 세 장면을 한 번씩 쟀다(`D:/SMAAResearchCaptures/c60/run_timing.ps1`, 실행 이름 `tav32-Benchmark-<장면>-try1`).
- 조건과 AA 시간의 정의는 `Docs/AERSP-OV-History-Cheap/readme-ko.md`와 같다(보이는 테두리 없는 1920×1080 창, RTX 3060 Ti, warm-up 300, 4,800프레임×6회, 회마다 모드 순서를 뒤집음, 대괄호는 6회 평균의 95% 구간).
- 세 실행 모두 한 번에 통과했다. 시도마다 GPU가 P8로 두 번 이어질 때까지 기다렸고 실행 전후 CMAA2는 0개였다. 결과는 `c60/analysis/timing-{bistro,minecraft,oc}.json`이다.
- 같은 실행 파일로 네 장면 캡처(`c60/cap-*-try1`, O-1X와 O-ERSP-OV-AVLG32 포함)도 찍었지만 품질 분석은 하지 않았다.

## 결과

④ 대비 AA 시간(원본 SMAA끼리)

| 장면 | 구간 | ④ (ms) | O-ERSP-OV | O-ERSP-OV-AVLG32 |
|---|---|---:|---:|---:|
| Bistro | 전체 | 0.161222 | −6.15% [−6.43, −5.87] | −4.41% [−4.85, −3.98] |
| | 이동 | 0.166079 | −1.93% [−2.23, −1.64] | +0.53% [+0.02, +1.04] |
| | 정지 | 0.156364 | −10.63% | −9.67% |
| Minecraft | 전체 | 0.230872 | −3.77% [−4.00, −3.55] | −0.49% [−0.73, −0.24] |
| | 이동 | 0.255024 | −1.04% [−1.31, −0.76] | +3.78% [+3.49, +4.08] |
| | 정지 | 0.206719 | −7.14% | −5.76% |
| Bistro 카메라+스쿠터 | 전체 | 0.163373 | −5.05% [−5.20, −4.90] | −3.50% [−3.70, −3.31] |
| | 이동 | 0.168240 | +0.11% [−0.05, +0.26] | +2.27% [+2.08, +2.46] |
| | 정지 | 0.158506 | −10.52% | −9.63% |

이동 프레임 시간(µs, Bistro / Minecraft / 카메라+스쿠터)

| 항목 | 계산 | Bistro | Minecraft | 카메라+스쿠터 |
|---|---|---:|---:|---:|
| O-ERSP-OV가 ④보다 짧은 시간 | ④ − O-ERSP-OV | 3.2 | 2.6 | −0.2 |
| AVLG32가 더한 시간(원본 SMAA) | O-ERSP-OV-AVLG32 − O-ERSP-OV | 4.1 | 12.3 | 3.6 |
| AVLG32가 더한 시간(Adaptive) | A-ERSP-OV-AVLG32 − A-ERSP-OV | 4.0 | 11.6 | 3.8 |

- O-ERSP-OV의 값은 참조 문서 3.21절의 정식 측정(이동 프레임 −2.12%, −0.47%, +0.18%)과 0.6%포인트 안에서 같았다.
- AVLG32가 더하는 시간은 원본과 Adaptive에서 0.8 µs 안으로 같았다. 공간 SMAA를 바꿔도 temporal 변형의 비용은 그대로다.

## 판정

- O-ERSP-OV-AVLG32는 이동 프레임 AA 시간이 세 장면 모두 ④보다 길어 탈락이다(+0.53%, +3.78%, +2.27%).
- 원본 SMAA에서 O-ERSP-OV가 이동 프레임에 ④보다 짧은 시간은 3.2 / 2.6 / −0.2 µs다. 이동 프레임에 비용을 더하는 temporal 변형은 이 안에 들어가야 한다. 앞 문서들이 쓴 A-ERSP-OV의 이동 프레임 절감(12.4 / 14.7 / 10.0 µs)은 대부분 Adaptive SMAA의 공간 절감이다.

## 앞 문서의 정정

| 문서 | A- 모드와 ④의 비교로 쓴 판단 | 같은 공간 SMAA 기준 |
|---|---|---|
| Cheap | AVR의 전체 AA 시간이 ④보다 짧다. A-ERSP-OV의 이동 프레임 절감 12.4 / 14.7 / 10.0 µs | AVR은 A- 모드로도 이동 프레임이 ④보다 길어 이미 탈락이었고 결론은 그대로다. O-AVR은 재지 않았다. |
| Linear | AVLG32는 모든 구간에서 ④보다 짧은 후보다. | 틀렸다. O-ERSP-OV-AVLG32는 이동 프레임이 ④보다 길어 탈락이다. AVL, AVLG16의 탈락은 그대로다. |
| Gate-Sweep | AVLG32의 Minecraft 이동 프레임이 ④보다 짧고 AVLG32가 여전히 후보다. | 틀렸다. AVLG32는 탈락이다. AVLG64는 원본 SMAA로 재지 않았지만 A-ERSP-OV에 더한 시간(Minecraft 7.9 µs, 카메라+스쿠터 3.1 µs)이 O-ERSP-OV의 여유보다 크다. RJ32의 품질 탈락은 그대로다. |
| Thin-Chain | 사슬 변형은 모두 ④보다 길어 탈락, AVLG32가 후보다. | 사슬 변형의 탈락은 그대로다. AVLG32는 후보가 아니다. |
| Thin-Cost | AVLG32의 ④ 대비 여유 8.1 / 2.3 / 5.0 µs, AVLG32가 후보다. | 그 여유는 Adaptive 절감이 섞인 값이다. 원본 SMAA로는 O-ERSP-OV-AVLG32가 이동 프레임에서 ④보다 0.9 / 9.6 / 3.8 µs 길다. 카운트 읽기와 사슬 누적의 비용 분해는 A- 모드끼리의 차이라 그대로다. |

- 다섯 문서의 품질 비교도 A- 모드를 ④와 비교한 것이다. 원본 SMAA 모드의 품질은 c60에 캡처했지만 분석하지 않았다.
- 각 문서 첫머리에 이 정정을 적었다.
