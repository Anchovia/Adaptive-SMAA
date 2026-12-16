# 주제 5: 얇은 선과 subpixel 구조 보존

범위: TAA와 관련 AA가 1화소 이하 얇은 형상(전선, 울타리, 머리카락, 풀, 돌 이음매)을 이동 중에 어떻게 다루는가. neighborhood clamp가 얇은 선의 history를 지우는 문제, 공간 단계에서 선을 검출해 다음 단계에 넘기는 방식(coverage·weight 저장), 선 보존 비용.

## 출처

### T5-01 Wu 외, "Real-Time Neural Hair G-Buffer Anti-Aliasing", SIGGRAPH Asia 2026 (arXiv 2605.17557)
- 서지: Chenghao Wu, Yuefan Shen, Tao Huang, Kai Yan, Zahra Montazeri, Kui Wu / Real-Time Neural Hair G-Buffer Anti-Aliasing / SIGGRAPH Asia 2026 conference paper, arXiv v1 2026-05-17, v3 2026-08-31 / https://arxiv.org/abs/2605.17557 (HTML 판 https://arxiv.org/html/2605.17557v3)
- 종류: 논문
- 확인 범위: 초록 전체, HTML 본문의 요약본(4.1, 4.2, 6, 7절 내용). 원문 PDF는 크기 제한(10 MB 초과)으로 직접 못 읽음. 수식, 그림은 못 봄.
- 핵심: 이전 조사에서 인용된 논문이며 존재함을 열어서 확인했다. strand 기반 머리카락 G-buffer를 1 spp 입력에서 복원한다. 색이 아니라 화소당 coverage("fractional hair visibility")와 tangent를 신경망으로 공간 복원한 뒤, 이전 출력을 motion vector로 재투영하고 motion vector 차이 항을 넣은 순환 모듈로 residual을 더한다. support mask logit으로 머리카락 밖 예측을 억제하며, neighborhood clamp 같은 명시적 history 거부 규칙은 신경망 경로에 없다고 한다.
- 비용 정보: 1920×1080에서 공간 모듈 0.6 ms, temporal 누적 0.3 ms, analytic 필터 0.1 ms, 합 1.0 ms(동적 장면, 표 2). 표 1(정지 장면)은 0.8 ms. 비교 TAA 0.1/0.2 ms, DLSS·FSR 0.5~0.8 ms. GPU 이름은 원문에 없고 14,592 코어, 96 GB VRAM으로만 적혀 있다.
- 우리 파이프라인과의 관계: 머리카락 전용이며 신경망이라 ④ 대비 비용이 100배 이상이다. 직접 쓸 수는 없고, "얇은 구조는 색이 아니라 coverage를 별도 채널로 복원해 temporal 단계에 넘긴다"는 구조만 참고된다.
- 이미 시험했는지: 아니오
- 이전 조사: 있음(서지 인용만, 본문은 이번에 처음 읽음)

### T5-02 Karis, "High Quality Temporal Supersampling", SIGGRAPH 2014 Advances in Real-Time Rendering
- 서지: Brian Karis / High Quality Temporal Supersampling / SIGGRAPH 2014 Advances in Real-Time Rendering in Games course (Epic Games) / https://de45xmedrsdbp.cloudfront.net/Resources/files/TemporalAA_small-59732822.pdf
- 종류: 발표
- 확인 범위: 슬라이드 전체(PDF 텍스트 추출)
- 핵심: UE4 TAA의 원전. 입력의 aliasing 대부분이 subpixel 형상에서 오므로 MLAA/FXAA 같은 공간 필터는 subpixel 형상을 모른다고 주장한다. neighborhood clamp(3x3 min/max, YCoCg box, clip)를 쓰면 현재 프레임에서 빠진 subpixel 형상의 history가 clamp되어 사라진다고 하고, 이것이 지터와 결합하면 가로·세로 선이 톱니파처럼 깜빡인다고 설명한다. 대응은 clamp 직후 blend 비율을 낮추는 것(clamp 근처에서 feedback 감소)이며, 한때 clamp 이력을 alpha에 저장했으나 반응성 문제로 접었다. 완전히 풀리지 않았고 "극도로 어렵다"고 적었다.
- 비용 정보: 원문에 없음
- 우리 파이프라인과의 관계: ④·FR·ERSP 이동 중 1화소 선이 끊기는 현상의 원인 설명(이웃 3x3에 선이 없는 프레임에서 history가 버려짐)이다. 우리 resolve는 SMAA T2x 방식이라 clamp 대신 velocity 가중이지만, "선이 한 프레임 빠지면 신호가 충격으로 남는다"는 구조는 같다. 해결책은 history 읽기를 요구해 이동 구간 비용이 늘어난다.
- 이미 시험했는지: 아니오(누적 history 계열 AC/AVR/AVLG/T4~TF는 같은 문제를 history 누적으로 풀었고 6절에서 탈락)
- 이전 조사: 있음(서지만)

### T5-03 Salvi, 슬라이드 "temporal supersampling", NVIDIA GDC 2016
- 서지: Marco Salvi / (파일명 msalvi_temporal_supersampling.pdf, 제목 슬라이드는 이미지라 추출 텍스트에 제목 없음. 발표 제목을 확인하지 못했으므로 파일명으로 인용) / GDC 2016 NVIDIA GameWorks / https://developer.download.nvidia.com/gameworks/events/GDC2016/msalvi_temporal_supersampling.pdf
- 종류: 발표
- 확인 범위: 슬라이드 전체(발표자 노트 텍스트 포함, 도식은 못 봄)
- 핵심: variance clipping을 제안한다. 현재 3x3 색의 평균·표준편차로 AABB를 만들고(gamma=1) history를 그 안으로 clip한다. 얇은 선 관련 핵심 서술: 지터 때문에 "극히 얇은" 기하나 조명 형상이 샘플 사이로 빠지면 현재 색 분포에서 그 기여가 사라지고 분산이 줄어, 모든 과거 색이 현재 색으로 clip되어 EMA가 리셋된다. 이것이 반복되면 정지 화면에서도 깜빡인다. 해법으로 이 flicker는 공간 aliasing 과잉의 결과이므로 샘플을 늘리거나 선필터링 AA를 쓰라고 한다.
- 비용 정보: 원문에 없음. (분산 clip을 큰 창으로 확장할 때 첫 두 moment를 blur 패스로 선필터링해 싸게 하자는 제안이 있음)
- 우리 파이프라인과의 관계: 얇은 선 소실은 TAA 수준에서 풀지 않고 공간 단계로 넘기라는 방향이다. 우리 목표(공간 단계에서 선을 검출해 보존)와 같은 방향의 근거. moment 선필터링은 neighborhood 읽기를 줄이는 방법이다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T5-04 Marrs 외, "Adaptive Temporal Antialiasing", HPG 2018
- 서지: Adam Marrs, Josef Spjut, Holger Gruen, Rahul Sathe, Morgan McGuire / Adaptive Temporal Antialiasing / High-Performance Graphics 2018, Vancouver / https://research.nvidia.com/sites/default/files/pubs/2018-08_Adaptive-Temporal-Antialiasing/adaptive-temporal-antialiasing-preprint.pdf
- 종류: 논문
- 확인 범위: 본문 전체(프리프린트 텍스트 추출, 그림은 못 봄)
- 핵심: 전선·미세 재질 세부는 연속 지터 샘플 사이로 빠져 다음 프레임 motion vector에도 나타나지 않는다고 명시한다. 해결로 TAA 패스에서 화소별 분할 마스크(FXAA/TAA/ray tracing)를 만들고, 마스크 판정에 motion vector 불일치, 최근 ray trace 이력(깜빡임 방지용 화소 분류 이력), 이웃의 시간 휘도 변화, 3x3 Sobel depth 기울기를 쓴다. "Plant", "Boat" 확대에서 TAA가 얇은 지오메트리를 놓치거나 뭉개며 ATAA가 복원한다. 화소 분류 이력을 마스크에 저장해 다음 프레임에 넘기는 구조다.
- 비용 정보: Titan V, 1920×1080, UE4에서 ATAA 전체가 8x 18.4 ms, 4x 9.3 ms, 2x 4.6 ms(ray tracing 포함). 화면의 5.2%(107,881 화소)에 ray를 쏘고 FXAA는 이동 시 5% 미만, 최대 0.75 ms.
- 우리 파이프라인과의 관계: "이전 프레임의 화소 분류를 저장해 다음 프레임의 선택에 쓴다"는 구조는 판정에 history 색을 읽지 않는 방법으로 응용될 수 있다. 다만 얇은 선 복원에는 추가 샘플(ray)이 필요하고 이는 우리 비용 범위 밖이다. 마스크는 half 정수 두 개(방식, 분류 이력)를 32비트 하나에 묶어 저장한다. 마스크 쓰기 비용은 원문에 없음.
- 이미 시험했는지: 아니오(edge 패스 UAV 마스크 N은 6절에서 탈락했으나 목적이 다름)
- 이전 조사: 있음(일부만 읽음 → 이번에 본문 전체 읽음)

### T5-05 Jimenez 외, "SMAA: Enhanced Subpixel Morphological Antialiasing", Eurographics/CGF 2012
- 서지: Jorge Jimenez, Jose I. Echevarria, Tiago Sousa, Diego Gutierrez / SMAA: Enhanced Subpixel Morphological Antialiasing / Computer Graphics Forum 31(2), Eurographics 2012 / https://www.iryoku.com/smaa/downloads/SMAA-Enhanced-Subpixel-Morphological-Antialiasing.pdf
- 종류: 논문
- 확인 범위: 본문 전체(텍스트 추출)
- 핵심: 1x 후처리 AA는 실제 subpixel 형상을 복원할 수 없고 "MLAA는 얇은 선과 형상이 아니라 실루엣을 위해 설계되었다"고 한다(4.3절). 얇은 선(멀리 있는 격자)은 1x로는 연결이 끊긴 채 남으며(그림 10), 지터 T2x/4x로 샘플을 늘리고 샘플 위치에 맞는 coverage area 표를 써야 수렴한다고 한다. 날카로운 모서리 검출(2화소 길이 교차 edge)과 대각 패턴이 얇은 형상을 덜 뭉개게 하는 공간 쪽 장치다. FXAA는 subpixel 문제를 그 형상을 흐리게 해서 푼다고 평한다. T2x의 이동 처리는 velocity 차이 가중 w=0.5·max(0,1−K|vc−vp|)이며 clamp 없다.
- 비용 정보: GTX 470, 1080p에서 SMAA T2x 평균 1.3 ms, 4x 2.6 ms.
- 우리 파이프라인과의 관계: 우리 ④의 원형. SMAA T2x는 velocity 가중이고 neighborhood 색 범위 검사가 없어, Karis식 clamp 소거는 직접 일어나지 않는다. 대신 이동 중 지터가 선 위상을 매 프레임 바꾸고 history 비중이 velocity에만 의존해서 선이 조각난다. 논문은 1X 상태의 얇은 선 끊김을 한계로 인정한다.
- 이미 시험했는지: 아니오
- 이전 조사: 있음(서지, 본문은 이번에 읽음)
