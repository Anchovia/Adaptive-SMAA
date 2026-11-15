# Adaptive SMAA 단계 구분의 근거 측정

브랜치 `experiment/adaptive-tier-validation`은 `experiment/selected-temporal-reprojection-off`(db30281)에서 분기했다. Adaptive SMAA는 edge 픽셀의 국소 대비(finalDelta)를 세 단계로 나누고 단계마다 탐색 길이를 다르게 쓴다. 경계값 0.1, 1/3과 탐색 수(직교/대각) 4/3, 8/8, 32/16은 `main`의 README(ddb4aa4)에 표로만 있고 왜 그 값인지는 기록이 없었다. 이 브랜치에서 세 가지를 따졌다.

1. 단계를 나눌 이유가 있는가. 모든 edge에 같은 탐색 수를 쓰는 구성보다 나아야 단계 구분이 의미가 있다.
2. 경계값 0.1, 1/3은 적절한가.
3. 단계별 탐색 수 4/8은 적절한가.

모든 측정은 temporal 처리가 없는 SMAA 1X(O-1X, A-1X)로 했다. 단계 구분은 공간 탐색만 바꾸므로 temporal 누적과 섞지 않기 위해서다. 장면과 카메라 경로는 8-case 연구와 같은 240프레임 타임라인(정지 60, 이동 120, 정지 60, 1920×1061)이고 기준 영상은 같은 경로의 supersample 공간 기준 영상(`c20-adaptive-20261107/c20-ref`)이다. 기준 영상은 temporal 정답이 아니다.

## 구현

- `SMAA.hlsl`: 경계값과 단계별 탐색 수를 `SMAA_ADAPTIVE_T1/T2/STEPS0/DIAG0/STEPS1/DIAG1` 매크로로 뺐다. 기본값은 지금 값이다. `SMAA_RESEARCH_MAX_SEARCH_STEPS(_DIAG)`는 Original의 탐색 수를 바꿔 단계 없는 통제군을 만들고, Adaptive에서는 가장 높은 단계의 탐색 수가 된다. `SMAA_RESEARCH_COUNT_SEARCH`는 탐색 반복 횟수(edge 텍스처를 읽은 횟수)를 픽셀마다 세어 두 번째 weights 타깃에 쓴다.
- 기본 구성은 매크로를 하나도 넣지 않는다. FXC로 Original/Adaptive, reprojection Off/On의 40개 entry point를 컴파일해 db30281과 DXBC가 모두 같음을 확인했다(`Tools/SMAA/audit_adaptive_tier_shaders.py`).
- 래퍼에는 연구용 설정만 더했다. temporal 상태 없는 1X 실행, 단계 설정에 따른 SMAA 객체 재생성, edge 형식 강제(RG8/RGBA8), pass별 GPU 타이머, 진단용 staging readback이다. 기본값에서는 모두 꺼져 있다.
- 하니스 `AdaptiveTierValidation.inl`의 명령은 `-smaaAdaptiveTier{Capture,Diagnostic,Sample,Smoke,Benchmark,Profile} "<장면> <출력> <세트>"`이다. 세트는 `core`, `sweep`, 또는 모드 목록 파일(`file:<경로>`)이다. 목록 파일은 `modes/` 폴더에 있다. 실행은 `Tools/SMAA/run_adaptive_tier.ps1`로 명령마다 프로세스 하나씩 하고 영수증(`tmp/adaptive-tier-runs.json`)을 남긴다.

## 측정 도구 검증

- AA 전 입력 luma 덤프로 SMAA luma-raw edge 검출과 단계 판정을 float32로 다시 계산했다. 두 장면 24프레임씩에서 GPU edge와 단계 값이 픽셀 하나도 다르지 않았다. 이후 단계 비율과 finalDelta 분포는 이 계산으로 구했다.
- 탐색 반복 카운터를 넣은 셰이더도 weight와 출력이 그대로여야 한다. O-1X, A-1X, A-1X-NoReduce의 24프레임 weight와 PNG가 카운터 없는 진단 캡처와 모두 같았다. 카운터는 edge가 아닌 픽셀에서 항상 0이었다.
- 탐색 수 32/16을 직접 지정한 단계 없는 구성(U-S32-D16)은 O-1X와 출력이 같았다. 같은 구성을 두 번 실행한 출력도 같았다.
- 앱의 셰이더 컴파일러는 경고를 오류로 처리하고 실패하면 대화상자를 띄운다. 대각 탐색을 1로 두면 FXC 경고 X3557이 나서 숨김 창 뒤에서 실행이 멈췄다(st1u, 제외). 그 뒤로 대각 탐색은 2 이상으로 두고, 실행 전에 모든 구성을 FXC `/WX`로 미리 컴파일해 확인했다(`Tools/SMAA/check_adaptive_tier_modes.py`). 대각 1 구성은 이 검사에서 예상대로 실패한다.

## edge 형식 차이에 대한 정정

20·21번 문서와 8-case 문서는 "Original은 NVIDIA에서 RGBA8, Adaptive는 RG8이라 시간 차이에 형식 차이가 섞여 있다"고 적었다. 실제로는 그렇지 않았다. `SMAA.cpp`의 형식 선택은 `adapterDesc`가 있을 때만 NVIDIA를 판별하는데, 래퍼는 `baseline/original-smaa`(ee0020d) 때부터 `adapterDesc`를 넘기지 않는다. 그래서 이 데모의 Original도 처음부터 RG8 edge를 썼다. 이번 하니스가 모드마다 실제 형식을 기록했고 O-1X와 A-1X 모두 `R8G8_UNORM`(49)이었다. 지금까지 잰 Adaptive의 시간 감소는 탐색 축소와 meta 타깃 추가만의 결과다. RGBA8로 강제한 구성은 RG8과 출력이 240프레임 모두 같았다. 형식에 따른 시간은 아래 시간 측정에서 따로 잰다.

## Ultra 단계와 Original의 작은 차이

모든 edge를 가장 높은 단계(32/16)로 탐색하는 A-1X-NoReduce는 O-1X와 같을 것으로 예상했지만 edge 픽셀의 0.78%(Bistro), 0.19%(Minecraft)에서 weight가 달랐다. 원인은 탐색 끝 좌표다. Original은 끝 좌표를 vertex shader에서 `offset[2]`로 계산해 보간하고, 32번째 탐색 위치가 끝 좌표와 정확히 같아진다. 부동소수점 오차에 따라 33번째 탐색이 일어날 수 있다. Adaptive는 끝 좌표를 pixel shader에서 `texcoord ± 2·steps`로 계산하므로 이 동률이 없다. Bistro에서 달라진 픽셀의 99.9%가 60픽셀 이상 이어지는 긴 edge 위에 있어 이 설명과 맞는다. Minecraft는 86%가 그랬고 나머지 14%의 원인은 확인하지 못했다. 출력이 달라지는 픽셀은 프레임당 125개(Bistro), 409개(Minecraft)다.

## 지금 단계 구분이 실제로 하는 일

진단 캡처(d2)의 24프레임(10프레임 간격)으로 지금 값(0.1, 1/3, 4/3, 8/8, 32/16)을 분석했다. 원시 결과는 `D:/SMAAResearchCaptures/c24-adaptive-tier-20261115/analysis/core.json`, 그림은 같은 폴더의 `figures/`에 있다.

| 항목 | Bistro | Minecraft |
|---|---:|---:|
| 프레임당 edge 픽셀 | 52,545 | 346,768 |
| 0단계 비율 (finalDelta < 0.1) | 70.5% | 52.7% |
| 1단계 비율 (0.1~1/3) | 22.0% | 45.1% |
| 2단계 비율 (≥ 1/3) | 7.6% | 2.2% |
| 0단계 중 weight가 바뀐 비율 | 23.5% | 1.3% |
| 1단계 중 weight가 바뀐 비율 | 7.2% | 6.7% |
| 전체 edge 중 weight가 바뀐 비율 | 18.1% | 3.7% |
| 출력이 바뀐 픽셀 (프레임당) | 8,122 | 11,766 |
| 기준 영상 PSNR 변화 (정지/이동) | +0.003 / +0.001 dB | −0.020 / −0.018 dB |

finalDelta 분포는 두 장면 모두 검출 임계값 0.05 바로 위에 몰려 있다. Bistro는 edge의 절반 가까이가 0.05~0.07 사이다(`figures/finaldelta-histogram.png`).

edge 연속 길이는 SMAA 탐색 규칙을 따라 셌다. 같은 방향의 edge가 이어지고 교차 edge가 없을 때까지 센다. 이 추정이 맞는지는 weight 변화로 확인했다. 두 장면 모두 weight가 바뀌는 비율은 연속 길이가 탐색이 닿는 거리(0단계 8픽셀, 1단계 16픽셀)보다 짧으면 0에 가깝다. 그 거리에서 갑자기 올라간다(`figures/weight-change-by-run.png`).

| 연속 길이가 탐색 거리 이하인 비율 | Bistro | Minecraft |
|---|---:|---:|
| 0단계, 8픽셀 이하 | 72.6% | 93.7% |
| 1단계, 16픽셀 이하 | 92.6% | 92.4% |
| 2단계, 8픽셀 이하 (비교용) | 80.2% | 84.3% |
| 2단계, 16픽셀 이하 (비교용) | 97.6% | 89.1% |

Adaptive의 전제는 "대비가 낮은 edge는 짧게 끝난다"는 것이다. Minecraft에서는 전제대로 0단계 edge가 가장 짧았다. Bistro에서는 반대로 0단계 edge가 2단계보다 길었고, 0단계 edge의 27.4%가 탐색 거리를 넘었다. 그래도 Bistro의 품질이 떨어지지 않은 이유는 두 가지로 보인다. 하나는 저대비 edge에서 weight가 바뀌어도 색 변화가 작다는 점이다. 0단계로 바뀐 출력 픽셀의 채널 최대 차이는 37이고 1단계는 136이다. 다른 하나는 바뀐 픽셀이 기준 영상에 가까워지는 경우와 멀어지는 경우가 거의 같다는 점이다(0단계 48.9% 대 49.1%). Minecraft의 0단계는 탐색 거리를 넘는 긴 edge에서도 weight가 15~20%만 바뀌었다. 양 끝에 교차 edge가 없는 곧은 edge는 탐색 길이와 상관없이 blend가 0이기 때문이다.

정리하면 지금 단계 구분은 Bistro에서 edge의 18%, Minecraft에서 4%의 weight를 바꾸지만 화면 품질은 기준 영상 기준으로 거의 그대로다. 이것만으로는 0.1, 1/3, 4, 8이라는 값이 최선인지 알 수 없다. 그래서 아래 sweep으로 같은 품질에서 비용이 더 낮은 구성이 있는지 찾았다.

## 1단계 sweep: 단계 없음, 2단계, 3단계

비용은 GPU 시간 대신 탐색 반복 횟수로 쟀다. 픽셀마다 edge 텍스처를 읽은 횟수를 진단 셰이더가 세고, 한 프레임의 합을 O-1X에 대한 비율로 나타냈다. 결정적인 값이라 구성 사이의 작은 차이도 잡음 없이 비교할 수 있다. 이 값이 실제 GPU 시간과 얼마나 맞는지는 아래 시간 측정에서 확인한다. 품질은 기준 영상과의 PSNR과 edge 대역(O-1X edge 픽셀을 1픽셀 넓힌 영역) RGB MAE로 쟀다. 대상은 24프레임(10프레임 간격)이다. 각 구성은 모드 목록 파일 한 줄이고 `-smaaAdaptiveTierSample`로 한 프로세스 안에서 차례로 돌렸다(장면당 약 4초).

구성은 장면마다 301개다.

- 단계 없음 18개: 모든 edge에 같은 탐색 수를 쓰는 Original. 직교 S를 2~32로 바꾸고 대각은 S/2(최소 2)로 두었다. 대각만 줄이는 구성과 직교만 줄이는 구성도 넣었다.
- 2단계 105개: 경계값 하나(T1 = T2 = T)로 낮은 단계와 Ultra를 나눈다. T는 0.06~0.5와 1.01(모두 낮은 단계) 15개, 낮은 단계 탐색은 2/2~16/8 7개다.
- 3단계 175개: T1 0.06~0.15 5개, T2 0.2~0.5 5개, 낮은/중간 단계 탐색 조합 7개다.

그림은 `figures/pareto-stage1-psnr.png`(PSNR)와 `figures/pareto-stage1.png`(edge 대역 MAE)다.

| 장면 | 단계 없음의 경향 | 단계 구성의 위치 |
|---|---|---|
| Bistro | 탐색을 줄일수록 기준 영상에 가까워져 S4~S5에서 PSNR +0.038~+0.039 dB, 비용 64~68% | 모두 단계 없음 곡선보다 아래(나쁜 쪽). 지금 A-1X는 비용 65.1%, PSNR +0.003 dB |
| Minecraft | 탐색을 줄일수록 단조롭게 나빠짐. S16 −0.007 dB(95.2%), S8 −0.022 dB(89.0%), S4 −0.046 dB(82.2%) | 대부분 단계 없음 곡선보다 위(좋은 쪽). 비용 84~88%에서 0~−0.005 dB인 구성이 여럿 있음. 지금 A-1X는 86.4%, −0.020 dB |

단계를 나누는 이유는 이 차이에서 나온다. Bistro만 보면 단계 없이 탐색 4를 쓰는 편이 싸고 기준 영상에도 더 가깝다. 같은 설정을 Minecraft에 쓰면 PSNR이 0.046 dB 떨어진다. Minecraft에는 대비가 높고 길게 이어지는 블록 경계가 많아 탐색을 자르면 오차가 크게 생기기 때문이다. 단계 구분은 고대비 edge에만 긴 탐색을 남겨 이 손실을 막는다. Minecraft에서 비용 85% 근처를 비교하면 단계 없는 구성은 약 −0.035 dB, 단계 구성은 0~−0.005 dB다.

Bistro에서 탐색을 줄였는데 기준 영상에 더 가까워지는 현상은 예상과 반대였다. Bistro의 저대비 edge는 상당수가 텍스처나 조명 경계다. 긴 탐색과 대각 패턴 처리가 이런 경계를 번지게 하는 것으로 보인다. 대각 탐색만 2로 줄인 구성(U-S32-D2)도 PSNR이 +0.036 dB 올랐다. 간판 글자 구역을 7배로 확대해 보면 대각 탐색을 줄인 쪽의 대각 획이 기준 영상에 더 가까웠다(`inspection/bistro-mixed-tier-diff.png`). 반대로 가로 줄무늬 텍스처 한 곳에서는 탐색을 줄인 쪽에 계단이 조금 더 남았다(`inspection/bistro-muntin-zoom.png`). 연속 프레임 확인은 최종 후보로 따로 한다.

두 장면을 함께 보면 301개 중 87개가 어느 장면에서도 O-1X보다 나빠지지 않았다. 기준은 edge 대역 MAE 변화 0 이하, PSNR 변화 −0.005 dB 이상이다(`analysis/rank-stage1.json`). 지금 A-1X는 Minecraft에서 PSNR −0.020 dB, MAE +0.002라 이 87개에 들지 못한다. 87개 중 평균 비용이 가장 낮은 구성은 T1 0.15, T2 0.25, 낮은 단계 4/2, 중간 단계 8/4다. 평균 비용 76.1%(Bistro 64.3%, Minecraft 87.9%), PSNR 변화 Bistro +0.005, Minecraft −0.004 dB다. A-1X(평균 75.7%)와 비용은 거의 같고 Minecraft 손실이 없다. 상위 구성들은 공통으로 지금보다 T1이 높고(0.125~0.15) T2가 낮으며(0.2~0.25) 대각 탐색이 짧다(2/4). 이 값이 격자 가장자리라서 2단계 정밀 sweep을 따로 했다.

두 지표가 엇갈리는 구성도 있었다. 모든 edge를 2/2로 탐색하면 Minecraft의 edge 대역 MAE는 줄지만 PSNR은 −0.062 dB다. 작은 오차 여러 개가 줄고 큰 오차 몇 개가 생긴 경우다. 눈에 보이는 계단은 큰 오차 쪽이므로 판단은 PSNR과 MAE를 함께 보고 어느 쪽이든 나빠지면 제외했다.

Bistro에서 낮은 단계 2/2와 Ultra를 섞은 2단계 구성은 경계값 0.06~0.33에서 O-1X보다도, 모두 2/2로 탐색한 구성보다도 나빴다(edge 대역 MAE +0.006~+0.012). 같은 edge 위 픽셀들이 서로 다른 단계로 갈라져 탐색 거리가 맞지 않는 것이 원인 후보다. 확인하지는 못했다.

(작성 중)
