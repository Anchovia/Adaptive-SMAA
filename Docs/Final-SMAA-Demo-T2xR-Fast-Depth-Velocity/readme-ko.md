# T2x-R Fast의 velocity를 neighborhood blending 패스에서 계산하는 시험 (2026-12-13, 이어 가지 않음)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. Adaptive SMAA와 temporal 구성의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

`experiment/final-smaa-demo-fused-t2xr-depth-velocity`. T2x-R Fast(`experiment/final-smaa-demo-fused-t2xr`, 문서 `Docs/Final-SMAA-Demo-T2xR-Fast/readme-ko.md`)의 3e7115c에서 갈라졌다. T2x-R Fast는 카메라가 직전 프레임과 같을 때만 velocity 패스를 건너뛴다. 이 브랜치는 움직이는 프레임에서도 velocity 패스를 없애려고 neighborhood blending 패스 안에서 velocity를 계산했다.

## 변형

`FUSED_VELOCITY`로 고른다(de14781).

| 값 | mode | velocity |
|---|---|---|
| 0 | O-FR, A-FR | velocity 텍스처를 읽음(T2x-R Fast와 같음) |
| 1 | O-FRD, A-FRD | depth와 이전·현재 행렬로 계산. velocity 텍스처의 float16 반올림과 bilinear 읽기를 흉내 냄 |
| 2 | | 정지 프레임에서 0 |
| 3 | O-FRP, A-FRP | 그 화소의 depth로만 계산 |

## 결과

Bistro 240프레임 캡처(`D:/SMAAResearchCaptures/c41/exact2-bistro/capture/bistro/20261213_085827`, 측정 반올림 표 c4814ae)에서 O-FR과 A-FR은 ④와 240/240 같았다. O-FRD는 움직이는 121프레임이 달랐고(평균 518화소, 최대 78단계) O-FRP는 평균 7,955화소가 최대 78단계 달랐다. velocity의 작은 차이가 alpha를 바꾸고 alpha가 resolve 비중을 크게 바꾸기 때문이다.

Bistro Smoke(240프레임 1회, 1920×1080 borderless 전체 화면, immediate constant buffer 표)에서 AA 시간의 ④ 대비 변화는 O-FR +27.9%, O-FRD +20.6%, O-FRP +20.0%, A-FR +21.9%, A-FRD +15.0%, A-FRP +15.2%였다. 이동 구간만 보면 O-FR +35.5%, O-FRD +22.5%, O-FRP +20.7%로 velocity 패스를 없앤 몫이 약 0.02 ms였다. 이때는 표 읽기 비용 때문에 모두 ④보다 길었다. 이후 T2x-R Fast 브랜치에서 표를 한 번만 읽게 바꿔 ④보다 짧아졌지만(55c3105) 이 브랜치에는 옮기지 않았다.

03ee047의 `FUSED_ROUNDTRIP` 시험은 O-FR의 반올림 흉내만 바꿔 쟀다. 반올림 없음 −24.1%, 정확한 sRGB 곡선 −20.4%, 측정 표 +27.9%였다.

## 이어 가지 않은 이유

FRD와 FRP는 움직이는 프레임에서 ④와 최대 78단계 달라 ④와 같은 품질이라고 할 수 없다. 이 차이를 원본 프레임에서 확인하지 않았다. T2x-R Fast만으로 두 장면 모두 ④보다 짧아져서 이 방향은 멈췄다. 다시 하려면 55c3105의 표 읽기를 옮기고 velocity 계산을 velocity 패스와 비트 단위로 맞춰야 한다.
