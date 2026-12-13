# 카메라와 물체가 함께 움직일 때의 Edge T2x-R 잔상 (2026-12-13)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. Adaptive SMAA와 temporal 구성의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

## 목적

`experiment/edge-t2xr-phase-check`(3066d58, `Docs/Edge-T2xR-Phase-Check/readme-ko.md`)의 같은 위상 색 비교(O-ERSP)는 카메라가 서 있을 때만 돈다. 카메라와 물체가 함께 움직이면 출력이 Edge T2x-R(O-ERDB)과 같아 물체 잔상이 ④처럼 남는다고 그 문서의 한계에 적었다. 이 브랜치에서 카메라와 스쿠터가 함께 움직이는 장면을 만들고, 카메라 velocity만 있는 상태에서 선택된 화소의 history를 거르는 검사 네 가지를 비교했다.

## 장면

검증 장면 `bistro-object-cam`을 더했다. Bistro 카메라 경로(정지 f0~60, 이동 f61~180, 정지 f181~239)를 그대로 쓰고, `bistro-object`의 스쿠터를 카메라가 움직이는 f61~180 동안 움직였다. 스쿠터는 −y 방향으로 1.2 m×(1−cos 2πt)/2만큼 나갔다가 돌아온다. 시간축, warm-up 60프레임, f0 history 초기화는 다른 장면과 같다. 기준 영상(SS-REF)과 1X, ④, Improved, ERDB, ERSP는 같은 장면에서 따로 캡처했다.

## 방법

Edge T2x-R 선택 규칙 6~9를 더했다. 네 규칙 모두 선택 규칙 4(O-ERDB)와 같은 화소를 고르고, 카메라가 프레임 t−2~t 사이에 움직인 프레임에서만 아래 검사를 한다. 카메라가 서 있는 프레임은 선택 규칙 5(같은 위상 색 비교)를 그대로 쓴다. 색은 제곱근 공간에서 비교했고 허용 오차는 2/255다.

- 선택 규칙 6(O-ERSM)은 프레임 t−2를 현재 depth와 t, t−2의 카메라 행렬로 재투영했다. T2x jitter 두 위상 가운데 프레임 t와 같은 위상이다. 현재 공간 결과가 그 위치 2×2 범위 밖이면 history를 섞지 않았다.
- 선택 규칙 7(O-ERSW)은 6에 반대 방향 검사를 더했다. 재투영한 t−2 값이 현재 프레임 3×3 범위 안에 있으면 섞었다.
- 선택 규칙 8(O-ERSH)은 t−2 없이 history(t−1)와 양쪽으로 비교했다. 현재 값이 history 위치 2×2 범위 밖이고 history가 현재 3×3 범위 밖일 때만 걸렀다.
- 선택 규칙 9(O-ERSC)는 8의 양쪽 비교와 7의 재투영 t−2 비교가 모두 어긋날 때만 걸렀다. 값싼 비교부터 하고 하나라도 맞으면 바로 섞는다. 재투영한 t−2 위치가 화면 밖이면 맞는 것으로 보았다.

선택 규칙 6, 7, 9의 재투영에는 t−2 카메라 행렬과 depth를 더 묶었다. 프레임 t−2는 ERSP와 같이 history 세 장을 돌려 쓰는 텍스처에 있다.

통과 기준은 비교 전에 정했다. 카메라와 스쿠터가 함께 움직일 때 스쿠터 영역 오차가 ④보다 작아야 하고, 움직이는 물체가 없는 Bistro와 Minecraft 카메라 경로에서 전체 PSNR이 ERDB보다 0.05 dB 넘게 낮아지면 안 된다. AA 시간은 두 장면, 원본과 Adaptive 모두 ④보다 짧아야 한다.

## 조건

캡처는 `-improvedSmaaCapture`, 분석은 `Tools/Validation/analyze_edge_t2xr_moving_ghost.py`다. 스쿠터 영역은 프레임 t, t−1, t−2의 SS-REF가 스쿠터가 서 있는 Bistro SS-REF와 한 채널이라도 8 넘게 다른 화소를 4화소 넓힌 영역이다. 스쿠터의 현재 위치, 이전 두 위치와 드러난 배경을 덮으므로 history 잔상이 생기는 곳이다. 구간은 이동 f60~179, 가장 빠른 f75~105, 정지 직후 f180~209다. 결과 json은 `D:/SMAAResearchCaptures/c45/analysis/`에 있고 모든 캡처의 하네스 검사와 실행 간 바이트 비교가 통과했다. 실행 전후 CMAA2 프로세스는 0개였다.

| 캡처 | 경로 |
|---|---|
| 기준(SS-REF, 1X, ④, Improved, ERDB, ERSP) | `D:/SMAAResearchCaptures/c45/base-oc-try1/capture/bistro-object-cam/20261213_213418` |
| ERSM | `D:/SMAAResearchCaptures/c45/sm-oc-try1/capture/bistro-object-cam/20261213_214438` |
| ERSW | `D:/SMAAResearchCaptures/c45/sw-bistro-object-cam-try1/capture/bistro-object-cam/20261213_215509` |
| ERSH | `D:/SMAAResearchCaptures/c45/sh-bistro-object-cam-try1/capture/bistro-object-cam/20261213_220540` |
| ERSC | `D:/SMAAResearchCaptures/c45/sc-bistro-object-cam-try1/capture/bistro-object-cam/20261213_221613` |

## 카메라와 스쿠터가 함께 움직일 때

원본 SMAA, 전체 프레임 분석(`sc-oc.json`, `sm-oc.json`)

| 방식 | 이동 전체 PSNR | 이동 스쿠터 PSNR | 이동 스쿠터 MAE | 가장 빠른 스쿠터 PSNR | 정지 직후 스쿠터 PSNR |
|---|---:|---:|---:|---:|---:|
| 1X | 39.682 | 36.324 | 1.190 | 35.428 | 34.163 |
| T2x-R(④) | 40.313 | 35.347 | 1.670 | 34.577 | 34.133 |
| Improved | 40.836 | 35.809 | 1.409 | 34.807 | 34.908 |
| Edge T2x-R(ERDB, ERSP와 같음) | 40.207 | 35.315 | 1.733 | 34.554 | 34.087 |
| 규칙 6 ERSM | 38.786 | 35.319 | 1.448 | 34.851 | 32.520 |
| 규칙 7 ERSW | 40.025 | 35.967 | 1.466 | 35.382 | 33.956 |
| 규칙 9 ERSC | 40.182 | 35.771 | 1.566 | 35.088 | 34.087 |

- 이 장면에서 스쿠터가 움직이는 동안 카메라도 움직이므로 ERSP는 ERDB와 240프레임 모두 같았다.
- ERSM은 스쿠터 MAE를 ERDB보다 16% 줄였지만 이동 구간 전체 PSNR이 1.42 dB 떨어졌다. 카메라가 움직이면 재투영한 t−2 위치가 화소 중심에서 벗어나므로 가는 정적 무늬도 2×2 범위 밖으로 나가 걸러진 것으로 보인다(따로 검증하지 않음). 이 장면만으로 탈락시켰다.
- ERSW는 스쿠터 MAE를 15% 줄였지만 전체 PSNR이 ERDB보다 0.18 dB 낮았다.
- 규칙 8 ERSH는 62~180 사이 6프레임 간격 표본만 보았다. 전체 PSNR이 ERDB 40.217에서 39.849로 0.37 dB 떨어졌고 스쿠터 MAE는 1.720에서 1.507이 되었다.
- ERSC는 이동 구간 스쿠터 MAE가 ERDB보다 9.6%, ④보다 6.2% 작았다. 가장 빠른 구간 스쿠터 PSNR은 ④보다 0.51 dB 높았다. 전체 PSNR은 ERDB보다 0.025 dB 낮았다. 정지 직후 구간 스쿠터 PSNR은 ERDB와 같았고 정지 안정 구간은 바이트 단위로 같았다. ERSC가 ERDB와 1/255 넘게 다른 화소는 이동 구간 프레임당 평균 1,490개였다.
- Adaptive도 같았다. A-ERSC의 이동 구간 스쿠터 MAE는 1.560(A-ERDB 1.726, A-T2X-R 1.664), 전체 PSNR은 40.201(A-ERDB 40.226)이었다.

## 움직이는 물체가 없는 카메라 경로

Bistro와 Minecraft 카메라 경로(움직이는 물체 없음)에서 ERSC를 따로 캡처했다(`D:/SMAAResearchCaptures/c45/sc-bistro-try1/capture/bistro/20261213_221801`, `.../sc-minecraft-try1/capture/minecraft/20261213_221944`). 1X, ④, ERDB는 c43 캡처를 썼고 두 실행에 다 있는 모드는 바이트 단위로 같았다. 분석은 `ov-bistro.json`, `ov-minecraft.json`이다. 아래는 원본 SMAA의 전체 화면 PSNR이다.

| 구간 | 장면 | 1X | T2x-R(④) | Edge T2x-R(ERDB) | ERSC | ERSC − ERDB |
|---|---|---:|---:|---:|---:|---:|
| 이동 f60~179 | Bistro | 39.688 | 40.391 | 40.282 | 40.239 | −0.043 |
| 이동 f60~179 | Minecraft | 34.779 | 34.424 | 34.380 | 34.333 | −0.047 |
| 정지 직후 f180~209 | Bistro | 39.232 | 41.737 | 41.529 | 41.526 | −0.003 |
| 정지 직후 f180~209 | Minecraft | 34.654 | 36.221 | 36.107 | 36.105 | −0.002 |

- 정지 구간 f0~59와 f220~239는 ERSC와 ERDB가 바이트 단위로 같았다. 카메라가 서 있으면 두 규칙 모두 선택 규칙 5의 검사를 쓰고, 움직이는 물체가 없어 걸러지는 화소가 없었다.
- 이동 구간에서 ERSC가 ERDB와 다른 화소는 프레임당 평균 Bistro 562개, Minecraft 2,780개였다. Minecraft는 카메라가 출발한 f61~63과 회전이 빠른 f81~84에 몰려 있었고 f83에는 화면 왼쪽 가장자리 x<160, y<400에 9,400개가 모였다.
- Adaptive도 같았다. A-ERSC와 A-ERDB의 이동 구간 차이는 Bistro −0.044 dB, Minecraft −0.048 dB였다.
- ERSW와 ERSH는 62~180 사이 6프레임 간격 표본만 보았다. ERDB 대비 Bistro −0.21 dB, −0.40 dB, Minecraft −0.23 dB, −0.27 dB로 기준 0.05 dB를 넘었다. 같은 표본에서 ERSC는 −0.03 dB, −0.04 dB였다.

ERSC만 정지 장면 손실 기준을 넘지 않았다. 다만 두 장면 모두 손실이 기준에 가까웠다.

## 원본 프레임 직접 검사

시트는 `D:/SMAAResearchCaptures/c45/sheets/`에 있다. 원본 PNG를 nearest로 확대했고 밝기를 올린 시트는 이름과 왼쪽 위에 배율을 적었다.

- f102~107, 스쿠터 헤드램프 ROI (1015,568)–(1085,620), 8배, 밝기 2배(`sc_f102-107_lamp_x8g2.png`, `sw_f102-107_lamp_x8g2.png`, `sm_f102-107_lamp_x8g2.png`): 헤드램프 테두리가 ④, ERDB, ERSM, ERSW, ERSC 모두 f102~104에서 두 겹이거나 보라색으로 번졌다. 한 겹인 것은 1X뿐이었다. 다섯 방식의 차이는 이 ROI에서 거의 보이지 않았다.
- ERSH가 걸러 낸 화소는 Bistro f90에서 비스듬히 보이는 돌바닥 무늬에 몰려 있었다(`sh_bistro_f90_crop.png`). 바뀐 화소의 75%가 기준 영상에서 더 멀어졌다.
- ERSW가 걸러 낸 화소도 Bistro와 Minecraft의 정적 무늬에 퍼져 있었다(`sw_falsereject_bistro_f90.png`, `sw_falsereject_minecraft_f150.png` 등).
- Minecraft f81~86 왼쪽 가장자리 ROI (0,0)–(200,400), 3배, 원래 밝기(`sc_minecraft_f81-86_leftedge_x3.png`): ERSC는 화면 가장자리의 큰 텍스처 경계 몇 곳에서 history를 걸러 1X처럼 계단이 조금 드러났다. 선이 끊기거나 사라진 곳, 번쩍이는 곳은 없었다.

두께가 1~2화소인 움직이는 테두리는 색만으로는 jitter 때문에 생겼다 사라지는 정적 가는 선과 구별되지 않았다. 범위 검사를 느슨하게 하면 이 테두리가 통과하고, 조이면 정적 무늬가 걸러졌다.

## 시간

ERSC만 시간을 쟀다. ERSM, ERSW, ERSH는 품질에서 탈락해 재지 않았다. 실행 파일은 `experiment/edge-t2xr-object-velocity`의 71dcdee로 만든 것(SHA-256 `75A219D3…A4BB81`)이다. 그 브랜치의 물체 velocity 패스는 -OV 모드에서만 돌고 ERSC, ERSP, ERDB, ④는 이 브랜치와 같은 코드를 탄다. 보이는 테두리 없는 1920×1080 창, RTX 3060 Ti, 캡처와 같은 고정 60 Hz 시간축, warm-up 300프레임, 4,800프레임×6회(회마다 모드 순서를 뒤집음)다. AA 시간은 profiler `SMAA` 범위의 GPU 시간이고 velocity 패스를 포함한다. 프레임마다 자기 GPU 결과를 frame ID로 읽었다. 대괄호는 6회 평균의 95% 구간이다. 실행 전후 CMAA2 프로세스는 0개였다.

④ 대비 AA 시간

| 장면 | ERSC 원본 | ERSC Adaptive | ERSP 원본 | ERSP Adaptive | ERDB 원본 | ERDB Adaptive |
|---|---:|---:|---:|---:|---:|---:|
| Bistro 카메라+스쿠터 | +2.27% [+2.15, +2.40] | −3.24% | −5.86% | −11.39% | | |
| Bistro | +1.96% [+1.72, +2.19] | −3.58% | −6.19% | −11.61% | −7.07% | −12.55% |
| Minecraft | +8.93% [+8.58, +9.27] | +4.29% | −3.38% | −8.17% | −4.59% | −9.41% |

- ERSC는 원본 SMAA로 세 장면 모두 ④보다 느렸고 Minecraft는 Adaptive로도 느렸다. 통과 기준을 넘지 못했다.
- 늘어난 시간은 카메라가 움직이는 구간에 몰려 있었다. 이 구간의 AA 시간은 ERSC가 ERSP보다 Bistro 26.4 µs, Minecraft 56.7 µs, 카메라+스쿠터 26.6 µs 길었고 ④ 대비로는 +13.29%, +21.38%, +13.84%였다. 정지 구간은 ERSP와 0.4 µs 안쪽으로 같았다.
- 보고서는 그 브랜치 작업 폴더의 `Projects/CMAA2/AutoBench/20261213_235756`(카메라+스쿠터), `20261214_001720`(Bistro), `20261214_003758`(Minecraft)이고 분석은 `D:/SMAAResearchCaptures/c46/timing-{oc,bistro,minecraft}.json`이다.

## 정리

카메라 velocity만 있는 상태에서 선택된 화소의 history를 거르는 검사 네 가지를 비교했다. 네 검사 모두 채택하지 않았다. ERSM, ERSW, ERSH는 움직이는 물체가 없는 카메라 경로에서 정적 무늬를 잘못 걸러 전체 PSNR이 ERDB보다 0.05 dB 넘게 낮아졌다. ERSC는 스쿠터 영역 오차가 ④보다 작았고 카메라 경로 손실도 ERDB 대비 0.047 dB 안쪽이었지만, AA 시간이 원본 SMAA로 세 장면 모두 ④보다 길었다(Bistro +1.96%, Minecraft +8.93%). 또 헤드램프 테두리 같은 가는 움직이는 부분의 이중 윤곽은 ④, ERDB와 같이 남았다. 이 잔상까지 없애려면 velocity에 물체 움직임을 넣어야 했고, 그 실험은 `experiment/edge-t2xr-object-velocity`에서 했다.

## 한계

- 움직이는 물체는 스쿠터 한 대, 경로 하나다. 허용 오차 2/255는 sweep하지 않았다.
- ERSH는 6프레임 간격 표본만 보았다.
- 기준 영상은 프레임별 공간 기준이고 temporal 정답이 아니다. 시간은 RTX 3060 Ti 한 대의 결과다.

## 커밋

- 959ac9a `bistro-object-cam` 장면, 선택 규칙 6~9, 검증 모드 O/A-ERSM, ERSW, ERSH, ERSC, 분석 스크립트
- 이 문서 커밋
