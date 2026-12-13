# Edge T2x-R에 물체 velocity 더하기 (2026-12-13)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. Adaptive SMAA와 temporal 구성의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

## 목적

`experiment/edge-t2xr-moving-ghost`(`Docs/Edge-T2xR-Moving-Ghost/readme-ko.md`)에서 카메라와 스쿠터가 함께 움직일 때 카메라 velocity만으로 history를 거르는 검사 네 가지를 비교했다. 가장 나은 ERSC도 헤드램프 테두리 같은 1~2화소 두께의 움직이는 부분은 ④처럼 두 겹으로 남겼다. 색만으로는 그 테두리와 jitter로 생겼다 사라지는 정적 가는 선을 구별하지 못했다. TAA에서는 velocity에 물체 움직임을 넣어 이 문제를 푼다. 이 브랜치에서 이전에 만든 강체 물체 velocity(`experiment/rigid-object-motion-reprojection`, 7ec9bd1, 243910e)를 현재 데모 코드로 옮기고 ④, ERSP, ERSC에 더했다.

## 방법

브랜치 `experiment/edge-t2xr-object-velocity`(959ac9a에서 분기).

- 장면 그래프가 물체마다 이전 프레임의 world 행렬을 기억하고 그리기 목록에 함께 넣는다. `Modules/Scene/vaScene.*`, `Modules/Rendering/vaRenderMesh.h`는 7ec9bd1을 그대로 적용했다.
- SMAA velocity 패스(depth와 카메라 행렬로 만드는 카메라 velocity) 뒤에, world 행렬이 이전 프레임과 다른 불투명 물체만 velocity 텍스처에 다시 그린다. 현재 jitter 투영으로 래스터화하고, 화소 depth가 장면 depth와 1e-5 안에서 같은 화소, 즉 그 물체가 실제로 보이는 화소에만 쓴다. 값은 jitter 없는 현재 화면 좌표와 이전 world 행렬, 이전 카메라로 구한 화면 좌표의 차이다.
- resolve는 바꾸지 않았다. 물체가 지나가며 드러난 배경은 ④의 velocity 길이 차이 가중치가 history 비중을 낮춘다.
- `-R`은 카메라와 depth 재투영만 뜻하므로 새 모드는 `-OV`로 이름 붙였다. O/A-T2X-OV는 ④에, O/A-ERSP-OV와 O/A-ERSC-OV는 선택 규칙 5와 9에 물체 velocity를 더한 것이다.
- 움직이는 물체가 없는 프레임에서는 다시 그리는 물체가 없어 패스가 아무것도 하지 않는다. 카메라가 서 있는 프레임은 카메라 velocity 패스를 건너뛰고 지운 텍스처를 쓰므로, 물체를 그린 다음 서 있는 프레임에서 텍스처를 다시 지운다.
- 카메라가 서 있으면 ERSP-OV는 선택 규칙 5의 같은 위상 검사가 움직이는 물체 화소를 거르므로 물체 velocity를 거의 쓰지 않는다.

셰이더는 `SMAAWrapper.hlsl`의 `DX10_SMAAGenerateObjectVelocityVS/PS`다. 이 파일은 `SelectedTemporal.hlsl`이 `discard`를 다시 정의한 뒤 포함하므로 `discard` 대신 `clip()`을 썼다.

## 조건

캡처는 `-improvedSmaaCapture`로 네 장면을 한 번씩 찍었다(모드 O/A-T2X-R, T2X-OV, ERSP, ERSP-OV, ERSC, ERSC-OV). 기준 영상과 1X, Improved, ERDB는 같은 시간축의 이전 캡처를 썼고 지표, 구간, 스쿠터 영역은 `Docs/Edge-T2xR-Moving-Ghost/readme-ko.md`와 같다. 분석 결과는 `D:/SMAAResearchCaptures/c45/analysis/`의 `ov-oc.json`, `ov-bistro.json`, `ov-minecraft.json`이다.

| 장면 | 캡처 |
|---|---|
| Bistro 카메라+스쿠터 | `D:/SMAAResearchCaptures/c45/ov-bistro-object-cam-try1/capture/bistro-object-cam/20261213_225318` |
| Bistro 스쿠터(카메라 정지) | `D:/SMAAResearchCaptures/c45/ov-bistro-object-try1/capture/bistro-object/20261213_225743` |
| Bistro | `D:/SMAAResearchCaptures/c45/ov-bistro-try1/capture/bistro/20261213_230205` |
| Minecraft | `D:/SMAAResearchCaptures/c45/ov-minecraft-try1/capture/minecraft/20261213_230755` |

네 실행 모두 한 번에 통과했고 실행 전후 CMAA2 프로세스는 0개였다.

## 검증

- 하네스가 프레임마다 다시 그린 물체 수를 확인했다. 스쿠터가 움직이는 두 장면에서 -OV 모드는 f61~180에 4개(스쿠터 메시 네 개), f60 이하와 f181 이상에서 0개였다. -OV가 아닌 모드와 카메라 경로 장면은 모든 프레임에서 0개였다.
- Bistro와 Minecraft 카메라 경로에서 T2X-OV, ERSP-OV, ERSC-OV는 대응 모드와 240프레임 모두 바이트 단위로 같았다. 움직이는 물체가 없으면 출력이 바뀌지 않았다.
- 두 실행에 다 있는 모드(O-T2X-R, ERDB, ERSP, ERSC)는 실행 사이에 바이트 단위로 같았다.
- 카메라+스쿠터 장면에서 -OV 모드는 스쿠터가 움직이기 전 f0~59와 정지 안정 구간 f220~239에서 대응 모드와 바이트 단위로 같았다.

## 카메라와 스쿠터가 함께 움직일 때

원본 SMAA, 전체 프레임 분석(`ov-oc.json`)

| 방식 | 이동 전체 PSNR | 이동 스쿠터 PSNR | 이동 스쿠터 MAE | 가장 빠른 스쿠터 PSNR | 정지 직후 스쿠터 PSNR |
|---|---:|---:|---:|---:|---:|
| 1X | 39.682 | 36.324 | 1.190 | 35.428 | 34.163 |
| T2x-R(④) | 40.313 | 35.347 | 1.670 | 34.577 | 34.133 |
| ④ + 물체 velocity(T2X-OV) | 40.374 | 37.177 | 1.136 | 36.557 | 34.072 |
| Improved | 40.836 | 35.809 | 1.409 | 34.807 | 34.908 |
| Edge T2x-R(ERSP) | 40.207 | 35.315 | 1.733 | 34.554 | 34.087 |
| ERSC | 40.182 | 35.771 | 1.566 | 35.088 | 34.087 |
| ERSP + 물체 velocity(ERSP-OV) | 40.266 | 37.113 | 1.223 | 36.502 | 34.041 |
| ERSC + 물체 velocity(ERSC-OV) | 40.222 | 37.100 | 1.223 | 36.478 | 34.041 |

- 물체 velocity를 더하자 이동 구간 스쿠터 영역 MAE가 ④ 1.670에서 1.136으로, ERSP 1.733에서 1.223으로 줄었다. 스쿠터 영역 PSNR은 ERSP-OV가 ④보다 1.77 dB, 1X보다 0.79 dB 높았다. 가장 빠른 구간에서는 ④보다 1.93 dB 높았다.
- ERSP-OV의 이동 구간 전체 PSNR은 ④보다 0.047 dB 낮고 ERSP보다 0.059 dB 높았다.
- ERSC-OV는 스쿠터 영역에서 ERSP-OV와 거의 같았고 전체 PSNR은 0.044 dB 낮았다. 물체 velocity가 있으면 ERSC의 색 검사가 더하는 것이 없었다.
- 스쿠터가 멈춘 직후 f180~209의 스쿠터 영역 PSNR은 -OV 모드가 대응 모드보다 0.05~0.06 dB 낮았다. 이 구간에서 -OV와 대응 모드가 다른 화소는 프레임당 평균 141~221개였다.
- Adaptive도 같았다. A-ERSP-OV의 이동 구간 스쿠터 MAE는 1.215(A-T2X-R 1.664, A-ERSP 1.726), 스쿠터 PSNR은 37.136, 전체 PSNR은 40.286(A-T2X-R 40.333)이었다.

## 카메라가 서 있고 스쿠터가 움직일 때

`bistro-object`(카메라 정지, 스쿠터 f61~180 이동)을 `Tools/Validation/analyze_edge_t2xr_ov_still.py`로 분석했다. 스쿠터 영역은 `Docs/Edge-T2xR-Quality/readme-ko.md`와 같은 화면 고정 사각형 (980,560)–(1340,770)이다. SS-REF, 1X, Improved는 c43 캡처(`D:/SMAAResearchCaptures/c43/q-bistro-object-try1/capture/bistro-object/20261213_194218`)를 썼다. 여러 실행에 있는 O/A-T2X-R, O/A-ERDB, O-ERSP, O-ERSC는 240프레임 모두 바이트 단위로 같았다. 결과는 `D:/SMAAResearchCaptures/c45/analysis/ov-bo.json`이다.

원본 SMAA, 스쿠터 영역 PSNR과 MAE

| 방식 | 이동 f62~180 PSNR | 이동 MAE | 가장 빠른 f75~105 PSNR | 이동 전체 화면 PSNR |
|---|---:|---:|---:|---:|
| 1X | 31.647 | 2.011 | 31.564 | 39.917 |
| T2x-R(④) | 34.209 | 1.651 | 33.999 | 42.266 |
| ④ + 물체 velocity(T2X-OV) | 34.607 | 1.484 | 34.549 | 42.359 |
| Improved | 34.310 | 1.551 | 34.288 | 42.291 |
| Edge T2x-R(ERDB) | 34.155 | 1.774 | 33.948 | 42.035 |
| ERSP | 34.253 | 1.674 | 34.232 | 42.058 |
| ERSP-OV | 34.252 | 1.675 | 34.232 | 42.058 |

- 카메라가 서 있으면 ERSP-OV는 ERSP와 거의 같았다. 둘이 다른 화소는 이동 구간 프레임당 평균 215개(Adaptive 220개)였고 모두 스쿠터 영역 안이었다. 선택 규칙 5의 같은 위상 검사가 움직이는 스쿠터 화소의 history를 먼저 거르기 때문이다. ERSC와 ERSC-OV도 각각 ERSP, ERSP-OV와 같은 값이었다.
- ④에 물체 velocity를 더한 T2X-OV는 스쿠터 영역 PSNR이 ④보다 0.40 dB, 가장 빠른 구간에서 0.55 dB 높았고 ERSP-OV보다도 0.36 dB, 0.32 dB 높았다. ERSP-OV는 움직이는 스쿠터 화소에 history 없이 jitter가 걸린 공간 결과를 내보내고, T2X-OV는 물체를 따라 옮긴 history를 섞는다.
- 정지 구간 f6~60과 스쿠터가 멈춘 뒤 f190~239는 -OV 모드가 대응 모드와 같았다. f0~60, f182~239의 119프레임은 바이트 단위로 같았다.
- Adaptive도 같았다. A-ERSP-OV의 이동 구간 스쿠터 영역 PSNR은 34.267(A-T2X-R 34.222, A-T2X-OV 34.622)이었다.

## 움직이는 물체가 없는 카메라 경로

Bistro와 Minecraft 카메라 경로에서 -OV 모드는 대응 모드와 240프레임 모두 바이트 단위로 같았으므로 품질은 `Docs/Edge-T2xR-Phase-Check/readme-ko.md`의 ERSP와 같다(이동 구간 전체 PSNR Bistro 40.282 dB, Minecraft 34.380 dB, ④ 40.391, 34.424).

## 원본 프레임 직접 검사

시트는 `D:/SMAAResearchCaptures/c45/sheets/`에 있다. 원본 PNG를 nearest로 확대했고 밝기를 올린 시트는 이름과 왼쪽 위에 배율을 적었다.

- 카메라+스쿠터, f101~106, 헤드램프 ROI (1018,582)–(1048,612), 16배, 밝기 2배(`ov_f101-106_lampzoom_x16g2.png`, 8배 시트 `ov_f102-107_lamp_x8g2.png`): ④와 ERSP는 f102~105에서 헤드램프 테두리가 두 줄의 호로 갈라졌다. T2X-OV와 ERSP-OV는 여섯 프레임 모두 SS-REF처럼 한 줄의 호였다. 1X도 한 줄이었지만 jitter 없는 공간 결과라 점선처럼 끊겨 보였다.
- 카메라+스쿠터, f88~93, 스쿠터 전체 ROI (1040,600)–(1200,740), 4배, 밝기 2배(`ov_f88-93_body_x4g2.png`): ④와 ERSP는 받침대가 두 줄로 겹치고 앞바퀴 흰 테두리와 앞 범퍼가 두 겹이었다. T2X-OV와 ERSP-OV는 1X, SS-REF처럼 한 줄, 한 겹이었다.
- 카메라+스쿠터, f177~182(스쿠터가 멈추는 구간), ROI (1040,560)–(1200,740), 4배, 밝기 2배(`ov_f177-182_front_x4g2.png`): 여섯 방식 모두 잔상, 깨짐, 번쩍임이 보이지 않았다.
- 카메라 정지+스쿠터, f88~93, 받침대와 앞바퀴 ROI (1075,665)–(1155,735), 5배, 밝기 3배(`ov_still_f88-93_stand_x5g3.png`): ④는 받침대와 앞바퀴 테두리가 두세 겹으로 번졌고 T2X-OV는 한 줄이었다. ERSP와 ERSP-OV는 둘 다 한 줄이었다.

## 시간

실행 파일은 71dcdee로 만든 것(SHA-256 `75A219D3…A4BB81`)이다. 하네스의 시간 측정이 `bistro-object-cam`을 받도록 했고, 스쿠터 배치가 30초 대기 뒤에 실패할 때만 실행을 실패로 처리한다(처음 tick은 장면을 읽는 중이라 배치가 실패한다). 보이는 테두리 없는 1920×1080 창, RTX 3060 Ti, 캡처와 같은 고정 60 Hz 시간축, warm-up 300프레임, 4,800프레임×6회(회마다 모드 순서를 뒤집음)다. AA 시간은 profiler `SMAA` 범위의 GPU 시간이고 카메라 velocity와 물체 velocity 패스를 포함한다. 프레임마다 자기 GPU 결과를 frame ID로 읽었다. 대괄호는 6회 평균의 95% 구간이다. 네 실행(Smoke 1회, Benchmark 3회) 모두 한 번에 통과했고 실행 전후 CMAA2 프로세스는 0개였다.

④ 대비 AA 시간, 전체 프레임

| 장면 | ERSP-OV 원본 | ERSP-OV Adaptive | ERSP 원본 | ERSP Adaptive | T2X-OV 원본 | T2X-OV Adaptive |
|---|---:|---:|---:|---:|---:|---:|
| Bistro 카메라+스쿠터 | −4.87% [−5.08, −4.65] | −10.31% [−10.59, −10.03] | −5.86% | −11.39% | +1.17% | −4.25% |
| Bistro | −6.06% [−6.28, −5.84] | −11.65% [−11.86, −11.45] | −6.19% | −11.61% | | |
| Minecraft | −3.31% [−3.70, −2.92] | −8.14% [−8.47, −7.80] | −3.38% | −8.17% | | |

④ 대비 AA 시간, 카메라가 움직이는 구간(f61~180)

| 장면 | ERSP-OV 원본 | ERSP-OV Adaptive | ERSP 원본 | T2X-OV 원본 |
|---|---:|---:|---:|---:|
| Bistro 카메라+스쿠터 | +0.18% [−0.05, +0.41] | −5.20% | −1.70% | +2.16% |
| Bistro | −2.12% | −7.63% | −2.26% | |
| Minecraft | −0.47% [−0.88, −0.07] | −5.47% | −0.58% | |

- ERSP-OV는 세 장면 모두, 원본과 Adaptive 모두 전체 평균 AA 시간이 ④보다 짧았다.
- 원본 SMAA로 카메라가 움직이는 구간만 보면 ④와 거의 같았다. 카메라+스쿠터 장면의 이동 구간은 95% 구간이 0을 포함했다. 전체 평균의 차이는 주로 정지 구간에서 나왔다(정지 구간 ERSP-OV 원본 Bistro −10.27%, Minecraft −6.80%, 카메라+스쿠터 −10.23%).
- 물체 velocity 패스는 스쿠터가 움직이는 이동 구간에서 AA 시간을 ERSP 대비 원본 3.2 µs, Adaptive 3.5 µs, ④ 대비 3.7 µs 늘렸다. 움직이는 물체가 없는 Bistro와 Minecraft에서 -OV와 대응 모드의 차이는 0.2 µs 안쪽이었다.
- 전체 프레임 GPU 시간은 카메라+스쿠터 장면 이동 구간에서 -OV 모드가 대응 모드보다 16~21 µs 길었다. AA 범위 안의 차이(3~4 µs)보다 크며 원인은 확인하지 않았다. 전체 평균의 전체 프레임 시간은 ERSP-OV가 ④와 95% 구간 안에서 같았다(+0.13% [−0.29, +0.55]).
- 보고서는 작업 폴더의 `Projects/CMAA2/AutoBench/20261213_235652`(Smoke), `20261213_235756`(카메라+스쿠터), `20261214_001720`(Bistro), `20261214_003758`(Minecraft), 분석은 `D:/SMAAResearchCaptures/c46/timing-{oc,bistro,minecraft}.json`이다.

## 정리

ERSP(같은 위상 색 비교를 더한 Edge T2x-R)에 강체 물체 velocity를 더했다. 카메라와 스쿠터가 함께 움직일 때 ④와 ERSP에 남던 헤드램프 테두리, 받침대, 범퍼의 이중 윤곽이 사라졌고, 스쿠터 영역 PSNR은 ④보다 1.77 dB 높았다. 움직이는 물체가 없는 카메라 경로에서는 출력이 ERSP와 바이트 단위로 같았다. AA 시간은 세 장면 모두, 원본과 Adaptive 모두 ④보다 짧았다(원본 Bistro −6.06%, Minecraft −3.31%, 카메라+스쿠터 −4.87%). 다만 원본 SMAA로 카메라가 움직이는 구간만 보면 ④와 거의 같았다. 카메라 velocity만 쓰는 색 검사(ERSC)는 물체 velocity가 있으면 더하는 것이 없었으므로 ERSP-OV가 후보다. 데모나 최종 조합에 넣을지는 사용자가 정한다.

## 한계

- 강체 물체만 다룬다. 뼈대 애니메이션이나 변형되는 물체, 반투명 물체는 velocity가 없다. 장면이 물체의 이전 world 행렬을 넘겨줘야 한다.
- 움직이는 물체는 스쿠터 한 대, 경로 하나다. depth 일치 허용 오차 1e-5는 sweep하지 않았다.
- 드러난 배경은 ④의 velocity 가중치에만 맡겼고 이전 프레임 depth로 거르는 검사는 더하지 않았다.
- 스쿠터가 멈춘 직후 구간에서 -OV 모드의 스쿠터 영역 PSNR이 0.05~0.06 dB 낮았던 원인은 따로 확인하지 않았다.
- 카메라가 서 있으면 같은 위상 검사가 움직이는 물체의 history를 거르므로 물체 velocity가 거의 쓰이지 않는다. 이 경우 ERSP-OV의 스쿠터 영역 PSNR은 T2X-OV보다 0.36 dB 낮았다. 물체 velocity가 있을 때 같은 위상 검사를 물체 화소에서 건너뛰는 구성은 시험하지 않았다.
- 기준 영상은 프레임별 공간 기준이고 temporal 정답이 아니다. 시간은 RTX 3060 Ti 한 대의 결과다.

## 커밋

- 71dcdee 물체 이전 행렬 추적(7ec9bd1 적용), 물체 velocity 패스, 검증 모드 O/A-T2X-OV, ERSP-OV, ERSC-OV, 하네스의 물체 장면 시간 측정
- 이 문서와 `Tools/Validation/analyze_edge_t2xr_ov_still.py` 커밋
