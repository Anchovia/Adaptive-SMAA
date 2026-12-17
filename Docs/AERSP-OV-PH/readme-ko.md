# A-ERSP-OV에 이전 선택 저장(PH) 붙이기: 화면과 시간 (2026-12-17~18)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

브랜치 `experiment/aersp-ov-ph`. `experiment/ersp-fewer-reads`(9dcf20c)에서 갈라졌다.

## 왜 했나

`Docs/ERSP-Fewer-Reads/readme-ko.md`에서 PH(이전 프레임 선택 결과를 R8 target에 써 두고 다음 프레임은 1곳만 읽음)를 O-ERSP에 붙였다. 출력은 O-ERSP와 같았고 temporal 시간은 약 5 µs 짧았다. 논문의 최종 구성은 A-ERSP-OV(Adaptive SMAA + ERSP + 강체 물체 velocity)다. 이 구성에 PH를 붙여도 화면이 같은지 확인하고, 같은 공간 SMAA를 쓰는 T2X-R 대비로 시간을 쟀다.

## 구현

코드는 바꾸지 않았다. `Projects/CMAA2/ImprovedSmaaValidation.inl`의 캡처 목록과 시간 목록에 mode 두 개만 더했다. PH 자체의 구현은 `Docs/ERSP-Fewer-Reads/readme-ko.md`와 같다.

| mode | 공간 | edge variant | 물체 velocity | edgeImpl |
|---|---|---|---|---|
| O-ERSP-OV-PH | Original SMAA | 5 (ERSP) | 켬 | 9 (PH) |
| A-ERSP-OV-PH | Adaptive SMAA | 5 (ERSP) | 켬 | 9 (PH) |

PH는 R8_UNORM target 두 장(번갈아 씀)을 더 쓴다. 1920×1080에서 한 장이 약 2.1 MB다.

## 화면 확인

### 조건

- Release x64로 빌드했다(실행 파일 SHA-256 F92EA17D…E121).
- `IMPROVED_SMAA_ONLY=O-ERSP-OV,O-ERSP-OV-PH,A-ERSP-OV,A-ERSP-OV-PH`, `-Mode Capture -QualityOnly`로 돌렸다. 해상도 1920×1061, 240프레임이다.
- 네 장면 모두 첫 시도에 PASS였다. 실행 전후 CMAA2 프로세스는 0개였다.
- 비교는 `Tools/Validation/compare_capture_frames.py`로 했다. 프레임마다 PNG를 RGB로 디코딩해 화소 단위로 비교한다. 결과는 `D:/SMAAResearchCaptures/c67/compare.json`이다.

| 장면 | 캡처 |
|---|---|
| Bistro | `D:/SMAAResearchCaptures/c67/ovph-cap-bistro-try1/capture/bistro/20261217_211847/` |
| Minecraft | `D:/SMAAResearchCaptures/c67/ovph-cap-minecraft-try1/capture/minecraft/20261217_212035/` |
| Bistro 물체(정지 카메라, 스쿠터 이동) | `D:/SMAAResearchCaptures/c67/ovph-cap-bistro-object-try1/capture/bistro-object/20261217_212211/` |
| Bistro 카메라+스쿠터 | `D:/SMAAResearchCaptures/c67/ovph-cap-bistro-object-cam-try1/capture/bistro-object-cam/20261217_212359/` |

### 결과

네 장면 모두 240/240프레임에서 디코딩 RGB가 같았다. 다른 화소는 0개다.

| 비교 | Bistro | Minecraft | Bistro 물체 | 카메라+스쿠터 |
|---|---|---|---|---|
| O-ERSP-OV-PH = O-ERSP-OV | 240/240 | 240/240 | 240/240 | 240/240 |
| A-ERSP-OV-PH = A-ERSP-OV | 240/240 | 240/240 | 240/240 | 240/240 |
| 이번 O-ERSP-OV = c45 O-ERSP-OV | 240/240 | 240/240 | 240/240 | 240/240 |
| 이번 A-ERSP-OV = c45 A-ERSP-OV | 240/240 | 240/240 | 240/240 | 240/240 |

c45는 논문 구성의 화질 결과(`Deliverables/SMAA-Paper-Reference-Summary-ko.md` 3.21절)와 최종 데모 기준선 검증에 쓴 캡처다(`D:/SMAAResearchCaptures/c45/ov-<장면>-try1/`). PH를 붙인 화면이 이 캡처와 화소 단위로 같다. 따라서 화질은 A-ERSP-OV에서 확인한 결과를 그대로 따른다. 이번에 새로 육안 검사를 하지는 않았다.

## 시간

### 조건

- 실행 파일은 화면 확인과 같다(SHA-256 F92EA17D…E121).
- RTX 3060 Ti, 1920×1080 borderless 전체 화면, VSync Off, SMAA Ultra, `IMPROVED_SMAA_STAGES=1`, `IMPROVED_SMAA_ONLY=O-T2X-R,O-FR,O-ERSP-OV,O-ERSP-OV-PH,A-T2X-R,A-FR,A-ERSP-OV,A-ERSP-OV-PH`.
- 실행마다 300프레임 warm-up 뒤 4,800프레임을 6회 쟀다. 여덟 모드는 실행 안에서 번갈아 돌았다. 240프레임 시간축(정지 60, 이동 120, 정지 60)을 반복한다.
- 장면마다 시작 전에 GPU가 P8(유휴)로 내려오기를 기다렸다.
- Bistro와 Minecraft는 2026-12-17 밤에 연달아 쟀다. 카메라+스쿠터는 그날 첫 시도가 보고서를 만들지 못하고 끝났다("Expected one new report, found 0"). 다시 시도하기 전에 사용자가 PC를 쓰려고 멈췄다. 같은 실행 파일로 2026-12-18 새벽에 다시 쟀다.
- 세 실행 모두 내부 검증 PASS였다. 실행 전후 CMAA2 프로세스는 0개였다. 세 실행 모두 끝날 때의 입력 없는 시간이 실행 시간보다 길었으므로 측정 중 PC 입력은 없었다.
- temporal 시간은 `analyze_temporal_time.py`(`validation/fused-depth-velocity-exact-timing` 02fdc43)로 구했다. 정의는 AA 전체 시간에서 같은 실행 T2X-R의 edge, weight, neighborhood 시간을 뺀 값이다. A- 모드는 A-T2X-R, O- 모드는 ④(O-T2X-R)와 비교한다.
- 같은 실행의 A-ERSP-OV는 AA 전체 시간이 ④ 대비 Bistro −11.68%, Minecraft −8.26%, 카메라+스쿠터 −10.65%였다. 기준 문서 3.21절(−11.65%, −8.14%, −10.31%)과 0.4%포인트 안에서 같다.

| 장면 | AutoBench(`Projects/CMAA2/AutoBench/`) | 분석 |
|---|---|---|
| Bistro | 20261217_212826 | `D:/SMAAResearchCaptures/c68/analysis/` |
| Minecraft | 20261217_214154 | 같은 폴더 |
| 카메라+스쿠터 | 20261218_022911 | 같은 폴더 |

### temporal 시간: Adaptive (A-T2X-R 대비)

단위는 µs다. 괄호 안은 A-T2X-R과의 차이(실행별로 짝지은 95% 구간)와 A-T2X-R temporal 시간 대비 비율이다.

| 방식 | Bistro 이동 | Bistro 정지 | Minecraft 이동 | Minecraft 정지 | 카메라+스쿠터 이동 | 카메라+스쿠터 정지 |
|---|---|---|---|---|---|---|
| A-T2X-R | 62.5 | 54.8 | 64.6 | 55.2 | 62.6 | 54.9 |
| A-FR | 43.3 (−19.2, 69.3%) | 15.2 (−39.6, 27.7%) | 44.3 (−20.3, 68.6%) | 15.8 (−39.3, 28.7%) | 43.6 (−19.0, 69.7%) | 15.4 (−39.5, 28.0%) |
| A-ERSP-OV | 59.5 (−3.0 [−3.3, −2.7], 95.2%) | 38.0 (−16.8, 69.3%) | 62.4 (−2.2 [−2.7, −1.8], 96.5%) | 40.3 (−14.9, 73.0%) | 63.0 (+0.4 [+0.1, +0.8], 100.7%) | 38.0 (−16.9, 69.2%) |
| A-ERSP-OV-PH | **54.3** (−8.2 [−8.5, −8.0], 86.8%) | **33.1** (−21.6, 60.5%) | **57.8** (−6.8 [−7.4, −6.2], 89.5%) | **35.2** (−19.9, 63.9%) | **57.9** (−4.8 [−5.2, −4.3], 92.4%) | **33.3** (−21.6, 60.7%) |

### temporal 시간: Original (④ 대비)

| 방식 | Bistro 이동 | Bistro 정지 | Minecraft 이동 | Minecraft 정지 | 카메라+스쿠터 이동 | 카메라+스쿠터 정지 |
|---|---|---|---|---|---|---|
| ④ O-T2X-R | 62.5 | 54.6 | 64.4 | 55.1 | 62.6 | 54.9 |
| O-FR | 43.4 (−19.1, 69.5%) | 15.1 (−39.5, 27.7%) | 44.2 (−20.2, 68.6%) | 15.7 (−39.3, 28.6%) | 43.5 (−19.1, 69.5%) | 15.3 (−39.6, 27.9%) |
| O-ERSP-OV | 60.0 (−2.6 [−3.0, −2.2], 95.9%) | 38.1 (−16.5, 69.8%) | 63.0 (−1.4 [−1.9, −0.9], 97.8%) | 40.6 (−14.5, 73.7%) | 63.2 (+0.6 [+0.3, +0.8], 100.9%) | 38.3 (−16.6, 69.8%) |
| O-ERSP-OV-PH | **54.4** (−8.1 [−8.6, −7.7], 87.0%) | **33.3** (−21.3, 61.0%) | **58.4** (−6.1 [−6.7, −5.5], 90.6%) | **35.5** (−19.6, 64.5%) | **57.7** (−4.8 [−5.2, −4.4], 92.3%) | **33.4** (−21.5, 60.8%) |

카메라+스쿠터 이동 구간의 ERSP-OV 계열에는 물체 velocity 패스 3.0~3.4 µs가 들어 있다(`x:SMAAStageObjectVelocity/moving`, `timing-bistro-object-cam.txt`). T2X-R과 FR은 물체 velocity를 쓰지 않는다.

### AA 전체 시간 (같은 공간 SMAA의 T2X-R 대비)

평균의 비율이다. 순서는 전체 / 이동 / 정지다.

| 방식 | Bistro | Minecraft | 카메라+스쿠터 |
|---|---|---|---|
| A-ERSP-OV (A-T2X-R 대비) | −6.51 / −1.93 / −11.38% | −3.91 / −0.92 / −7.57% | −5.42 / +0.26 / −11.46% |
| A-ERSP-OV-PH (A-T2X-R 대비) | −9.81 / −5.25 / −14.66% | −6.10 / −2.81 / −10.13% | −8.65 / −3.04 / −14.62% |
| O-ERSP-OV (④ 대비) | −5.93 / −1.56 / −10.57% | −3.46 / −0.55 / −7.03% | −4.97 / +0.35 / −10.61% |
| O-ERSP-OV-PH (④ 대비) | −9.13 / −4.89 / −13.64% | −5.58 / −2.39 / −9.49% | −8.18 / −2.91 / −13.77% |

기준 문서와 같은 기준(④ 대비, Adaptive 공간 이득 포함)으로는 A-ERSP-OV-PH가 Bistro −14.80%, Minecraft −10.35%, 카메라+스쿠터 −13.70%다. 같은 실행의 A-ERSP-OV는 −11.68%, −8.26%, −10.65%였다.

### 읽은 것

- PH는 논문 구성에서도 출력을 바꾸지 않고 temporal 시간을 줄였다. 세 장면, 이동과 정지, O와 A 모두에서 4.6~5.6 µs 짧다. O-ERSP에서 잰 4.9~5.6 µs(`Docs/ERSP-Fewer-Reads/readme-ko.md`)와 같은 크기다. 물체 velocity가 PH의 이득을 바꾸지 않았다.
- 카메라+스쿠터 이동 구간에서 A-ERSP-OV는 A-T2X-R보다 temporal 시간이 0.4 µs 길었다(95% 구간 +0.1~+0.8). ERSP가 아낀 시간을 물체 velocity 패스가 다시 썼다. 기준 문서 5절은 "O-ERSP-OV가 카메라가 움직이는 구간에서도 ④보다 빠르다"를 주장할 수 없는 것으로 적었다(카메라+스쿠터 +0.18%). 이번 실행에서도 O-ERSP-OV는 이동 구간 AA 시간이 ④보다 0.35% 길었다.
- PH를 붙이면 이 구간도 A-T2X-R보다 4.8 µs 짧다(92.4%). 이로써 세 장면 모두 이동 구간에서 같은 공간 SMAA의 T2X-R보다 temporal 시간이 짧다. 이동 구간 AA 시간도 A-T2X-R 대비 −5.25%, −2.81%, −3.04%다.
- 이동 구간의 여유는 여전히 작다. A-T2X-R보다 4.8~8.2 µs 짧고, A-FR보다는 11.0~14.3 µs 길다. 남은 차이는 band 검사(모든 화소에서 이전 색과 velocity를 읽음), 이전 flag 읽기 1회, flag 쓰기, 그리고 카메라+스쿠터의 물체 velocity 패스다.

## 정리

- A-ERSP-OV-PH는 A-ERSP-OV와 네 장면에서 화소 단위로 같은 화면을 만든다. 논문 구성의 화질 결과(c45)와도 같다.
- temporal 시간은 A-T2X-R의 86.8% / 89.5% / 92.4%(이동, Bistro / Minecraft / 카메라+스쿠터), 60.5% / 63.9% / 60.7%(정지)다. A-ERSP-OV는 각각 95.2% / 96.5% / 100.7%, 69.3% / 73.0% / 69.2%였다.
- A-ERSP-OV가 카메라+스쿠터 이동 구간에서 A-T2X-R과 같거나 조금 느렸던 약점이 PH로 없어진다.
- 대가는 R8 target 두 장(1080p에서 약 4.1 MB)과 선택 결과를 쓰는 코드다. PH를 논문 구성과 최종 데모 기준선(`baseline/final-smaa-demo`)에 넣을지는 아직 정하지 않았다.
