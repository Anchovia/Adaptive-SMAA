# 같은 위상 색 비교(Strict)에 3×3 depth 범위 검사 더하기

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(2026-12-12, 작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. 최종 조합(A+선택 경로+Cross5)의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

브랜치 `experiment/still-phase-depth-rescue`는 `experiment/still-phase-bistro-moving-object`(`da3d49a`)에서 분기했다. 그 브랜치는 정리 브랜치 `tooling/still-phase-strict-minimal`(`bf2c9a0`)에 Bistro 스쿠터 장면만 더한 것이다. 2026-12-12에 만들었고 push하지 않았다. 시간은 아직 재지 않았다. `-R`은 계속 camera/depth reprojection만 뜻한다.

## 고치려던 문제

Strict에는 두 문제가 남아 있었다.

1. 카메라가 멈춘 직후 교체 프레임 세 장(Bistro와 Minecraft의 f182~184, 시작할 때 f2~4)은 섞지 않은 지터 1X 영상이 그대로 나간다. 이 세 프레임은 화면 대부분이 2프레임 주기로 흔들리고 PSNR이 최종 조합보다 3~4 dB 낮다.
2. 카메라는 멈추고 물체만 움직일 때 물체 주변 정지 배경 일부가 2프레임 주기로 흔들린다(합성 장면 프레임당 약 216화소, 스쿠터 장면 약 21화소).

두 문제 모두 색 비교가 같은 위상의 두 프레임(t와 t−2)을 비교해야 해서 생긴다. 멈춘 직후에는 t−2가 아직 없고, 물체가 움직이면 t−2와 색이 달라진 배경 화소까지 섞지 않는다.

## 넣은 것

교체 프레임에서 depth가 움직이지 않은 화소도 섞는다. 판단은 다음과 같다.

- 직전 프레임 중심 화소의 depth가 지금 프레임 3×3 depth의 최솟값과 최댓값 사이에 있다.
- 지금 프레임 중심 화소의 depth가 직전 프레임 3×3 depth의 최솟값과 최댓값 사이에 있다.

depth는 장면 G-buffer의 D32 depth다. 짝 지터(±0.25픽셀)로 정적 경계가 반 픽셀 옮겨져도 이웃 3×3 범위 안에 들어가므로 통과한다. 색이 같아도 depth가 크게 바뀐 화소(물체가 지나간 자리)는 통과하지 못한다. 그림자처럼 색만 바뀌는 경우는 보지 못한다.

| 방식 | depth 검사를 하는 프레임 | 섞는 조건 |
|---|---|---|
| Strict+DepthEarly | 한 정지 구간의 첫 두 교체 프레임(색 비교 없이 섞지 않던 프레임) | depth 검사 통과. 이 결과를 다음 프레임이 보는 표시로 남긴다. |
| Strict+DepthAll | 모든 교체 프레임 | 기존 색 비교 통과 또는 depth 검사 통과 |

직전 프레임 depth는 velocity 패스를 건너뛴 정지 프레임 끝에 `CopyResource`로 복사한다. DepthEarly는 첫 두 교체 프레임 앞에서만 복사하고, 한 정지 구간에서 두 프레임을 교체한 뒤에는 복사하지 않는다. 그래서 정지가 이어지는 동안 DepthEarly가 Strict에 더하는 일은 없다. DepthAll은 정지 프레임마다 복사한다.

| 커밋 | 내용 |
|---|---|
| `a66e158` | 렌더러. 셰이더 `SelectedNeighborhoodStillPhaseDepthPS`, `SelectedNeighborhoodStillPhaseDepthUncheckedPS`, 스위치 `SetStillDepthRescue(0/1/2)`. 0은 Strict 그대로다. |
| `6e15a2c` | 하니스 mode 두 개와 FXC 검사. 매 프레임 depth 검사를 한 프레임이 mode의 정의와 맞는지 확인한다. |
| `2dfa172` | DepthEarly의 depth 복사를 필요한 프레임으로 줄였다. |
| (이 커밋) | 결과 문서와 분석 결과 |

코드는 정리 브랜치 `bf2c9a0`보다 65줄(셰이더 26, C++ 39) 많다. DepthAll 분기도 포함한 값이다. 최종 조합 정리 구현(`ccca7b5`)보다는 215줄, 기준선(`b6c3ebc`)보다는 348줄 많다. 셈 규칙은 `Tools/SMAA/count_smaa_lines.py`(공백과 주석 줄 제외)를 따랐다.

## 검사

- Release x64 빌드는 기존 경고(C4100, C4834, LNK4020)만 냈다.
- FXC(`Tools/SMAA/audit_still_phase_depth_shaders.py`, `fxc-audit.json`). `bf2c9a0`의 진입점 320개는 Original과 Adaptive, 네 preset, reprojection 유무 모두 DXBC가 같았다. 기존 Strict 셰이더는 depth 인자가 false라 바뀌지 않는다. 새 진입점 두 개는 32개 구성 모두 컴파일됐고 depth 없는 셰이더와 달랐다.
- 네 장면(bistro, minecraft, object-motion, bistro-object)을 각각 깨끗한 단일 프로세스로 캡처했다. 실행 전후 CMAA2는 0개였고 하니스의 mode 검사는 모두 PASS였다.
- 같은 이름의 기존 mode(④, 최종 조합, Swap, Strict)는 정리 브랜치 캡처와 스쿠터 캡처의 240장 모두와 바이트 단위로 같았다. object-motion의 SS-Reference도 240장 같았다.
- DepthEarly는 Strict와 정지 구간 첫 세 교체 프레임에서만 달랐다(Bistro와 Minecraft f2~4와 f182~184, 고정 카메라 장면 f2~4). 세 번째 프레임은 둘째 프레임이 남긴 표시가 바뀌어서 달라진다.
- depth 복사를 줄인 빌드(SHA-256 `b686ca60…c4b3`)로 네 장면을 다시 캡처했다. 여섯 mode 모두 처음 캡처(`fcd42530…3d36`)와 바이트 단위로 같았다. 고정 카메라 장면의 SS-Reference는 프레임당 최대 3화소가 1/255 달랐다. supersample 기준 영상의 GPU 누적 차이로 이전에도 본 크기다. object-motion 재캡처의 Strict f50 파일 하나는 462,089바이트 중 1바이트에서 비트 하나가 뒤집혀 PNG로 열리지 않았다. Strict 코드는 바꾸지 않았고 처음 캡처와 정리 브랜치 캡처의 같은 파일은 서로 같았다. 분석 컴퓨터의 메모리 오류(Windows 메모리 진단 2026-11-30)가 저장 중에 낸 것으로 보고 판정에서 뺐다.

## 결과

PSNR은 기준 영상 대비 RGB 값이다. 기준 영상은 SS-Reference(2배 해상도, 3×3 격자, 8×MSAA, history 없음)이고 시간 방향 정답 영상은 아니다. 흔들림 화소는 기준 영상이 f−2~f 동안 그대로인데 출력이 직전 프레임과 8단계 넘게 다르고 두 프레임 전과는 2단계 안쪽인 화소 수다(프레임당 평균).

### 멈춘 직후와 시작 직후 (문제 1)

| 장면, 구간 | ④ | 최종 조합 | Swap | Strict | DepthEarly |
|---|---:|---:|---:|---:|---:|
| Bistro 멈춘 직후 f182~184 PSNR (dB) | 41.86 | 39.84 | 41.38 | 37.01 | 39.97 |
| Bistro 정지 전환 f180~209 PSNR (dB) | 41.71 | 39.55 | 41.71 | 40.97 | 41.54 |
| Bistro 시작 f2~4 PSNR (dB) | 42.44 | 39.98 | 42.02 | 37.44 | 40.21 |
| Minecraft 멈춘 직후 f182~184 PSNR (dB) | 36.38 | 35.25 | 35.91 | 31.10 | 34.46 |
| Minecraft 정지 전환 f180~209 PSNR (dB) | 36.17 | 34.97 | 36.33 | 35.45 | 36.14 |
| Minecraft 시작 f2~4 PSNR (dB) | 38.74 | 36.61 | 38.25 | 34.02 | 36.80 |
| Bistro 멈춘 직후 흔들림 화소 | 2,350 | 0 | 328 | 40,479 | 6,649 |
| Minecraft 멈춘 직후 흔들림 화소 | 12,875 | 0 | 3,979 | 180,641 | 11,822 |
| 스쿠터 장면 시작 f2~4 PSNR (dB) | 42.44 | 39.98 | 42.02 | 37.44 | 40.21 |
| object-motion 시작 f2~4 PSNR (dB) | 38.63 | 41.21 | 38.54 | 39.50 | 41.54 |

DepthEarly는 멈춘 직후 흔들림 화소를 Strict보다 Bistro 83.6%, Minecraft 93.5% 줄였다. PSNR은 Bistro 2.96 dB, Minecraft 3.36 dB 올랐다. 정지 전환 30프레임 평균은 ④와 0.17 dB, 0.03 dB 차이다. 정지가 이어지는 구간(f220~239)은 Strict와 같다.

그래도 멈춘 직후 세 프레임만 보면 Minecraft는 최종 조합보다 0.79 dB 낮다(Bistro는 0.13 dB 높다). 원본 프레임을 nearest로 4배와 8배 확대해 봤다.

- Bistro 의자 다리 무리(화면 1370~1460, 570~660)와 Minecraft 풀(1250~1340, 930~1020)에서 Strict는 f182~184에 가는 선과 잎 가장자리가 프레임마다 다르게 그려졌다. DepthEarly는 대부분 ④처럼 부드럽게 이어졌다.
- 남은 흔들림은 의자 다리, 풀잎(alpha test), 먼 건물 벽의 세로선처럼 1픽셀보다 가는 구조에 몰려 있었다. 두 지터 위상 중 한쪽에서만 그려지는 선은 3×3 depth 범위에도 한쪽에만 나타나므로 검사를 통과하지 못한다. 이 경우는 depth 검사로 해결할 수 없었다.
- 남은 흔들림은 멈춘 직후 세 프레임(50 ms) 동안만 있고 넷째 프레임부터는 Strict와 같다.

### 물체가 움직일 때 (문제 2)

| 장면 | 지표 | ④ | 최종 조합 | Swap | Strict | DepthAll |
|---|---|---:|---:|---:|---:|---:|
| object-motion f6~239 | PSNR (dB) | 39.23 | 41.65 | 39.31 | 45.31 | 45.62 |
| object-motion f6~239 | 흔들림 화소 | 0 | 2.5 | 0 | 211.0 | 3.4 |
| object-motion f6~239 | 날개 고스트 화소 | 3,734 | 0 | 3,727 | 203 | 167 |
| 스쿠터 f62~180 | 흔들림 화소 | 0.03 | 0.19 | 0.03 | 20.9 | 4.4 |
| 스쿠터 f61~180 | 스쿠터 영역 오차 | 1.649 | 2.120 | 1.642 | 1.542 | 1.534 |

DepthEarly는 물체가 움직이는 동안 Strict와 출력이 같다.

DepthAll은 흔들림을 Strict보다 98%(합성 장면), 79%(스쿠터) 줄였다. 하지만 원본 프레임에서 새 잔상을 찾았다. object-motion에서 판이 프레임당 약 7픽셀씩 움직이는 f108~112를 nearest 12배로 보면, DepthAll은 판의 직전 가장자리 자리에 옅은 세로선 한 줄을 남겼다. f110의 화면 (1077, 585)는 DepthAll 191, Strict 213, 기준 영상 213이다. 이 자리는 f109에 판 가장자리가 지나던 곳이고 그때 값은 166이었다. 이 화소의 depth는 두 프레임 모두 배경이라 검사를 통과하고, 직전 프레임에서 SMAA가 판의 색을 일부 섞어 둔 값이 다시 섞인 것으로 보인다. depth 값을 직접 읽어 확인하지는 않았다. 최종 조합에도 같은 자리에 더 진한 선이 있고 Strict와 DepthEarly에는 없다. 스쿠터 장면에서는 느리게 움직이는 f68, f70, f173에 DepthAll이 Strict보다 기준 영상에서 8단계 넘게 멀어진 화소가 프레임당 약 300개 있었지만, 밝기를 3배로 올린 6배 확대에서도 눈에 띄는 선은 찾지 못했다.

Strict는 물체 잔상을 없애려고 만든 방식이므로 새 1픽셀 잔상을 만드는 DepthAll은 채택하지 않는다.

## 판단

- DepthEarly는 문제 1을 대부분 고쳤다. 물체가 움직이는 동안과 정지가 이어지는 동안은 Strict와 출력이 같다. 1픽셀보다 가는 선은 멈춘 직후 세 프레임 동안 여전히 흔들린다.
- DepthAll은 문제 2의 흔들림을 줄이지만 움직이는 물체의 이전 가장자리에 1픽셀 잔상을 남겨 탈락이다. 문제 2는 열린 채로 남는다.
- DepthEarly의 시간은 재지 않았다. 추가 비용은 멈출 때마다 depth 복사 두 번과 3×3 depth 읽기 두 프레임이다. ④보다 빠른지는 측정한 뒤 판단한다.

## 파일

- `quality.json` Bistro, Minecraft, object-motion의 PSNR, 고스트, 흔들림 화소와 기존 mode 대조. `quality-bistro-object.json`은 스쿠터 장면의 같은 지표다(`Tools/SMAA/analyze_still_phase_quality.py`). 분석은 처음 캡처(`C:\SMAA38\dr\dro`, `dso`, `drb`, `drm`)로 했고 다시 캡처한 `*2` 폴더는 위 대조에만 썼다.
- `roi.json` 스쿠터 영역 지표(`Tools/SMAA/analyze_bistro_object_roi.py`)
- `fxc-audit.json` FXC 검사
- 비교 시트는 `Tools/SMAA/still_phase_object_sheet.py`로 만들었고 `C:\SMAA38\dr\sheets`에 있다.
- 캡처 원본은 `C:\SMAA38\dr`에 있다.
