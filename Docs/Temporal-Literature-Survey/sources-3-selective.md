# 주제 3. 선택적·적응적 temporal

범위: 경계/움직임/신뢰도에 따라 일부 화소만 temporal 처리하는 방법, jitter를 켠 채 history를 읽지 않고 건너뛸 화소를 판정하는 방법.

### T3-01 Kim, "Temporally Stable Conservative Morphological Anti-Aliasing (TSCMAA)", Intel Code Sample v1, 2017년 4월
- 서지: Sungye Kim (기여: Alluru, David, Goyder, Karla, Khabiri, Lanka, Strugar, Xiao) / Temporally Stable Conservative Morphological Anti-Aliasing (TSCMAA) / Intel Developer Zone Code Sample v1, 2017-04 / https://www.intel.com/content/dam/develop/external/us/en/documents/tscmaa-codesample-v1.pdf
- 종류: 문서
- 확인 범위: 문서 전체(11쪽). 샘플 소스 코드(첨부 패키지)는 열지 못함. GameTechDev GitHub에는 TSCMAA 저장소가 없다(CMAA2 저장소에도 temporal 파일이 없음).
- 핵심: CMAA 패스와 TAA 패스를 이어 붙이고, 둘 다 edge 검출로 뽑은 후보 화소에만 indirect dispatch로 돌린다. TAA 후보는 CMAA 경계 후보의 50%만 쓰고(장면에서 맞춘 기본값, 조절 가능), 이 후보 화소만 history와 가중치 0.8로 섞는다. 나머지 화소는 CMAA 결과를 그대로 쓴다(가중치 0과 같다고 문서가 설명). history는 이전 TSCMAA 출력이고, 깊이 기반 reprojection과 5-tap Catmull-Rom 근사 샘플링, YCoCg 분산 클리핑을 쓴다. 문서에 서브픽셀 jitter(샘플 위치 흔들기)에 대한 서술이 없다("jitter"는 VR 머리 움직임 설명에만 나온다). 경계 후보를 어떤 기준으로 절반으로 줄이는지도 문서에 적혀 있지 않다.
- 비용 정보: Intel HD Graphics 630 1150 MHz, 눈당 1280×1280. 기본값에서 MSAA4x 품질 대비 약 40% 비용 감소, MSAA2x와 비슷한 성능이라고 적었다. 경계 화소 수 ±30%에 시간 10~15% 변화(Table 1), 해상도 2.56배·경계 수 동일에서 시간 1.59배, 경계 수도 1.91배일 때 2.12배(Table 2, 3). 절대 ms는 원문에 없음.
- 우리 파이프라인과의 관계: ERSP가 본뜬 구조의 원전이다. temporal 대상을 경계 화소로 한정하고 history 혼합도 그 화소에서만 한다. 문서에 jitter가 없으므로 "jitter를 켠 채 비경계 화소를 건너뛰어도 되는가"에 대한 답은 주지 않는다. 비경계 화소가 흔들리는 문제 자체가 이 설계에서 생기지 않는다(샘플 쪽 jitter 설정은 이 문서만으로 확인 불가).
- 이미 시험했는지: 예(ERDB/ERSP, 인계 문서 3, 4절 `experiment/final-smaa-demo-edge-t2xr` 계열)
- 이전 조사: 있음(Intel TSCMAA code sample)

### T3-02 Intel, "Conservative Morphological Anti-Aliasing 2.0" 문서와 CMAA2.hlsl 소스(Strugar 외 Intel GameTech)
- 서지: Intel (저자란 비어 있음; CMAA2는 Filip Strugar, Intel) / Conservative Morphological Anti-Aliasing 2.0 / Intel Developer Zone article, 2018-09-04 갱신 / https://www.intel.com/content/www/us/en/developer/articles/technical/conservative-morphological-anti-aliasing-20.html ; 소스 https://github.com/GameTechDev/CMAA2 (CMAA2.hlsl)
- 종류: 문서 + 소스
- 확인 범위: 문서 전체, 소스는 CMAA2.hlsl 한 파일(raw 읽음, 요약 단위로 확인; 라인 단위 정독은 아님)
- 핵심: 경계 검출은 sRGB(luma) 이웃 차이 문턱 + 국소 대비로 약한 경계 제거, 결과를 화소당 4비트 경계 플래그로 저장한다(소스 기본 문턱 0.07, 국소 대비 0.10). 모양을 시작할 수 있는 화소만 후보 목록에 원자적으로 추가하고, ComputeDispatchArgsCS가 그 개수로 indirect dispatch 인자를 만든다. 문서는 pixel shader 스텐실 마스크는 마스크된 화소에도 스레드가 떠서 낭비가 있다고 비교한다. 소스에 history, jitter, temporal 로직은 없고 TSCMAA는 별도 변형이라고만 언급된다.
- 비용 정보: Bistro 4,800프레임 평균, 추가 ms. GTX 1080 1080p: FXAA 0.11, CMAA2 0.15, SMAA 0.30. Vega 64 1080p: 0.09 / 0.10 / 0.23. 4K, NUC8i7HVK 등 다른 열도 문서에 있음(Table 2).
- 우리 파이프라인과의 관계: 경계 후보 리스트 + indirect dispatch는 우리가 시험한 "패킹 목록 방식"의 원형이다. 경계 화소 선택이 현재 프레임의 raw edge에서 나오므로 history를 읽지 않는 현재 프레임 판정의 예다. 다만 이 구조는 화소 목록을 만드는 패스(원자 append)와 dispatch 인자 패스가 필요하고, 빈 compute 패스가 약 51 µs인 우리 측정과 비교하면 패스 수 비용이 크다.
- 이미 시험했는지: 예(패킹 목록 대신 화면 전체 마스크 compute와 비교한 AGENTS.md 4절, 인계 문서 6절 마지막 줄)
- 이전 조사: 있음(Strugar·Lake CMAA2)

### T3-03 Marrs, Spjut, Gruen, Sathe, McGuire, "Adaptive Temporal Antialiasing", HPG 2018
- 서지: Adam Marrs, Josef Spjut, Holger Gruen, Rahul Sathe, Morgan McGuire / Adaptive Temporal Antialiasing / HPG '18, Vancouver, 2018-08 / https://doi.org/10.1145/3231578.3231579 (저자 사본 https://research.nvidia.com/sites/default/files/pubs/2018-08_Adaptive-Temporal-Antialiasing/adaptive-temporal-antialiasing-preprint.pdf)
- 종류: 논문
- 확인 범위: 본문 전체(4쪽, 저자 사본을 텍스트로 추출해 읽음)
- 핵심: 대부분의 화소에 일반 TAA를 그대로 돌리고, TAA가 실패할 화소를 보수적으로 가르는 분할 마스크(FXAA / TAA / ATAA 세 값)를 TAA 후처리 패스 안에서 만든다. 판정 순서는 (1) motion vector로 disocclusion 검사(결과가 다른 기준을 덮어쓰고 early exit 가능), (2) 이전 프레임들에서 ray tracing을 받았는지 저장한 "pixel classification history"(받았다면 몇 프레임 더 같은 분류 유지, 마스크가 깜빡이는 것을 막음, motion vector가 크게 바뀌면 초기화, 여기서도 early exit), (3) 현재·이전 프레임 작은 이웃의 휘도 변화, (4) 현재 프레임 깊이의 3×3 Sobel 크기 비교(깊이와 시간 휘도 변화에 같은 가중). 마스크는 half 정수 두 개를 32비트 하나에 묶어 저장한다. 필요한 화소에는 8×/4×/2× n-rooks 패턴으로 광선을 쏘며 이 레이는 temporal jitter를 쓰지 않는다. 광선 결과를 TAA history에 되먹여 다음 프레임에 그 화소가 다시 선택될 가능성을 낮춘다. 화면 밖에서 새로 들어온 disocclusion 화소에는 history가 필요 없는 FXAA를 그 화소에만 돌린다(카메라가 일반적으로 움직일 때 5% 미만의 화소, 전체가 새 프레임이면 최대 0.75 ms).
- 비용 정보: Titan V, 1920×1080, UE4 장면(Figure 1): ATAA 8× 18.4 ms, 4× 9.3 ms, 2× 4.6 ms(표준 TAA, 마스크, 적응 ray tracing, 그림자 ray 1개/광원 포함). Figure 3 시점에서 107,881 화소(5.2%)가 ray tracing 대상. 마스크 생성 비용을 따로 낸 수치는 원문에 없음.
- 우리 파이프라인과의 관계: (b) 이전 프레임 판정 저장의 직접 사례. 마스크 자체가 이전 프레임 판정을 history로 들고 오며 판정 첫 단계(motion vector 검사, early exit)는 history 샘플 없이 현재 프레임 데이터로 한다. 다만 판정 3번(시간 휘도 변화)은 이전 프레임 색을 읽는다. 이 논문의 대상은 TAA를 돌린 뒤 일부에만 추가 작업을 하는 구조라서, "TAA resolve를 건너뛴다"는 우리 목표와 방향이 반대다. 판정 기준과 pixel classification history 저장 방식만 참고 대상.
- 이미 시험했는지: 아니오(이전 프레임 분류 저장은 인계 문서 4, 6절에 없음)
- 이전 조사: 있음(Marrs 외 Adaptive Temporal Antialiasing, 일부만 읽음). 이번에 본문 전체를 읽음.

### T3-04 NVIDIA, "What is NVIDIA Adaptive Shading? Demystifying The Turing Feature That Boosts FPS Up To 15%" (Yang 외 I3D 2019 논문의 NVIDIA 해설)
- 서지: NVIDIA GeForce News (저자 표기 없음) / What is NVIDIA Adaptive Shading? / 연도 페이지에 없음(Turing 시기, Wolfenstein: Youngblood 기준) / https://www.nvidia.com/en-us/geforce/news/nvidia-adaptive-shading-a-deep-dive . 해설이 가리키는 원논문은 Lei Yang, Dmitry Zhdan, Emmett Kilgariff, Eric B. Lum, Yubo Zhang, Matthew Johnson, Henrik Rydgård, "Visually Lossless Content and Motion Adaptive Shading in Games", Proc. ACM Comput. Graph. Interact. Tech. (I3D 2019).
- 종류: 블로그(원논문 본문은 열지 못함, "확인 못 한 출처" 참조)
- 확인 범위: 블로그 전체
- 핵심: 화면을 16×16 타일로 나누고 타일마다 VRS 셰이딩 속도를 정한다. 현재 프레임을 래스터화하기 전에 타일 위치를 이전 프레임으로 reprojection하고, 그 영역의 내용에서 속도별 품질 손실을 추정해 문턱 아래인 가장 낮은 속도를 고른다(content adaptive). 카메라가 움직이거나 회전하면 모션 블러와 디스플레이 잔상 때문에 오차가 가려지는 점을 써서 속도를 더 낮춘다(motion adaptive). 기하 경계는 VRS를 켜도 항상 풀 해상도로 샘플링되고 줄어드는 것은 텍스처·조명 디테일뿐이라고 적었다. TAA와 호환된다고만 쓰고 TAA history와 낮은 속도의 상호작용은 설명이 없다.
- 비용 정보: 4K, GeForce RTX 2080 Ti, 정지 장면, Wolfenstein: Youngblood: Garage 98.4 기준 대비 Quality +6%, Balanced +9%, Performance +13%; Interior 98.7 대비 +8% / +12% / +17%(단위는 원문 표 기준, fps로 보임). 판정 패스 자체의 비용은 원문에 없음.
- 우리 파이프라인과의 관계: (c) 타일 단위 판정이면서 이전 프레임 데이터(reprojection)에서 판정하는 사례. 우리와 달리 이쪽은 셰이딩을 줄이는 쪽이고 temporal resolve를 건너뛰는 용도가 아니다. 타일 단위에서 "움직이는 구간일수록 오차가 가려진다"는 논리는 우리 정지 구간(jitter만 움직이는 화면)에는 거꾸로 적용된다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음(원논문은 있음, 초록만)

### T3-05 du Bois, Kraft, Alston, "Integrating XeSS with Velocity and Luminance Adaptive Rasterization (VALAR)", Intel
- 서지: Marissa du Bois, Aria Kraft, Ani Alston / Integrating XeSS with Velocity and Luminance Adaptive Rasterization / Intel Developer article, 2024-11-21 갱신 / https://www.intel.com/content/www/us/en/developer/articles/technical/xess-velocity-and-luminance-adaptive-rasterization.html
- 종류: 문서
- 확인 범위: 문서 전체
- 핵심: Yang 2019의 content/motion adaptive shading을 바탕으로 한 Intel 구현. 이전 프레임 입력 이미지의 휘도(와 선택적으로 velocity)에서 compute 셰이더가 타일(Intel 8×8, 다른 업체 16×16)별 VRS Tier 2 shading rate 이미지를 쓴다. 타일 안 X, Y 휘도 차이 평균에서 축별 오차를 구해 JND 문턱과 비교하고 축마다 1x/2x/4x를 정한다. XeSS는 지터된 입력을 받는데 문서는 jitter와 타일 판정의 상호작용을 따로 설명하지 않는다.
- 비용 정보: Intel Arc A370M, 4K, XeSS-VALAR-Demo: pixel shader 호출 감소 약 1~2%(민감도 0.25), 15~20%(0.50), 30~34%(0.75). ms 수치는 없음. Weber-Fechner 모드는 근사 모드보다 VALAR 셰이더가 최대 30% 느림. 판정 compute 패스 비용은 native 버퍼 크기에 비례(원문).
- 우리 파이프라인과의 관계: (c) 타일 판정이 이전 프레임 입력으로 만들어진다는 점이 핵심. 문서가 밝힌 실패 모드는 쿼터 레이트(4×4 등)에서 coarse 화소가 temporal 정보를 덜 담아 XeSS와 함께 깜빡이거나 깨질 수 있다는 것, 셰이딩 속도 자체가 깜빡이면 temporal 불안정이 생긴다는 것이다. 판정이 프레임마다 바뀌는 방식은 jitter 아래에서 위험하다는 증거로 쓸 수 있다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T3-06 Drobot, "Hybrid Reconstruction Antialiasing" (HRAA), SIGGRAPH 2014 Advances in Real-Time Rendering 발표 노트
- 서지: Michal Drobot (Ubisoft Montreal, Far Cry 4) / Hybrid Reconstruction Antialiasing / SIGGRAPH 2014 Advances in Real-Time Rendering in Games / https://www.advances.realtimerendering.com/s2014/drobot/HRAA_notes_final.pdf . 같은 내용의 책 장은 GPU Pro 6 (CRC Press, 2016) "Hybrid Reconstruction Antialiasing"(본문은 열지 못함). 저자·소속은 검색 결과와 노트 앞뒤 맥락으로 확인했고, 노트 PDF 안에는 제목 쪽 텍스트가 추출되지 않았다.
- 종류: 발표
- 확인 범위: 노트 PDF(86쪽)의 슬라이드 노트 텍스트 전체. 슬라이드 그림은 이미지라서 읽지 못했다.
- 핵심: 한 샘플 coverage에서 뽑은 공간 재구성(CRAA)과 시간적 supersampling을 합친다. temporal 부분은 Killzone Shadow Fall 방식의 확장으로 "실제 supersampling에는 서로 다른 두 프레임만 쓴다"(노트 50쪽). Motion flow 제약(disocclusion 정합)과 color flow 제약(색 신선도)을 걸고, color flow 제약은 정지 상태에서 jitter가 없는 결과를 보장한다고 적었다. 정지 위치에서 지수 history 방식은 누적 가중치 때문에 수렴하지 못한다고 지적한다. 유사성 검사는 SAD 등 이웃 비교로 하고 AMD GCN의 msad4를 쓸 수 있다고 적었다. 지수 history는 안정화에 편하지만 유한 길이 패턴에서 수렴하지 않아 고대비 디테일이 서서히 나타났다 사라지는 fizzing이 생긴다고 설명한다. 71쪽 노트에는 3×3 이웃에서 쓰는 빈도 기반 수용 기준(history가 평균에 가까우면 새 정보가 없고, 너무 멀면 변동으로 취급)이 있다. 이 노트에는 어느 화소가 temporal을 건너뛰는지에 대한 규칙, 경계에서만 temporal을 켜는 규칙, 비용 수치는 없다.
- 비용 정보: 원문(노트)에 없음
- 우리 파이프라인과의 관계: 2-phase로 두 프레임만 섞는 구조가 SMAA T2x와 같은 계열이고, 정지 구간에서 jitter 없이 안정되는 조건을 명시했다는 점이 resolve 비교 기준(같은 위상 비교, 우리 ERSP의 t와 t−2 검사)과 관련 있다. 화소 건너뛰기에 대한 직접 근거는 아니다.
- 이미 시험했는지: 부분적으로(같은 위상 색 비교, `experiment/edge-t2xr-phase-check` 3066d58)
- 이전 조사: 없음

### T3-07 Mcferron, Lake, "Checkerboard Rendering for Real-Time Upscaling on Intel Integrated Graphics", Intel white paper, 2018-08-09
- 서지: Trapper Mcferron, Adam Lake / Checkerboard Rendering for Real-Time Upscaling on Intel Integrated Graphics / Intel white paper, 2018-08-09 / https://intel.com/content/dam/develop/external/us/en/documents/checkerboard-rendering-for-real-time-upscaling-on-intel-integrated-graphics.pdf (샘플 https://github.com/GameTechDev/DynamicCheckerboardRendering)
- 종류: 문서
- 확인 범위: 본문 전체(28쪽, 텍스트 추출). 그림 안의 수치 막대는 읽지 못함.
- 핵심: 1/4 해상도 2x MSAA 렌더 타깃에 프레임마다 viewport를 지터해 두 프레임의 샘플이 체커보드로 합쳐지게 하고, 재구성 셰이더가 화소별로 판정한다. 의사코드: (1) 이번 프레임에 렌더된 화소면 그대로 읽고 끝, (2) 움직임이 없으면 이전 프레임 값을 읽고 끝, (3) motion vector로 이전 위치를 찾았는데 지터가 상쇄되어 정보가 없으면 현재 프레임의 상하좌우 평균으로 대체, (4) 선택적으로 이전 깊이와 현재 깊이 평균을 비교해 가려졌는지 판정하고(CSO) 가려졌으면 현재 프레임 이웃 평균, (5) 아니면 이전 프레임 값을 motion vector 오프셋으로 읽는다. 판정 입력이 motion vector, 현재/이전 깊이이며 이전 색 자체를 읽기 전에 거의 다 끝난다는 점이 특징이다. 가려짐 검사를 생략하는 방식(ASO)은 더 빠르고 화면이 움직이는 중이라 눈에 띄지 않는다고 설명한다. 미세한 카메라 이동에서는 색 대비가 큰 경계에 가장자리 crawl이 보이고, 이는 CMAA/FXAA/TAA가 줄여 준다고 적었다.
- 비용 정보: Intel Iris Pro 580(Skull Canyon, i7-6770HQ), 1080p, Atrium Sponza 비행 경로: 움직임이 1/4 해상도 texel보다 작은 구간에서 프레임 시간 약 5 ms 감소, 카메라 비행 평균 ASO +15%, CSO +12%, 셰이딩이 병목인 구간 최대 30% 감소(여기서 CSO 검사 비용이 이득을 깎음). 재구성 패스 단독 µs 수치는 원문에 없음.
- 우리 파이프라인과의 관계: temporal 처리 시간 줄이기가 아니라 셰이딩 비용 줄이기다. 관련 있는 부분은 판정 순서다. "움직임이 없으면 이전 값을 읽고 끝"이라는 단계와 "현재 프레임 깊이 이웃으로 가려짐 판정" 단계가 현재 프레임 데이터(motion vector, depth)로 이루어진다. 우리 ④의 velocity 패스 생략(정지 프레임)과 같은 발상.
- 이미 시험했는지: 일부(정지 프레임 velocity 생략은 FR/ERDB/ERSP에 있음). 현재 프레임 깊이만으로 가려짐을 거르는 방식은 아니오.
- 이전 조사: 없음

### T3-08 Jimenez, Echevarria, Sousa, Gutierrez, "SMAA: Enhanced Subpixel Morphological Antialiasing", Computer Graphics Forum (Eurographics 2012)
- 서지: Jorge Jimenez, Jose I. Echevarria, Tiago Sousa, Diego Gutierrez / SMAA: Enhanced Subpixel Morphological Antialiasing / CGF 31(2), Eurographics 2012
- 종류: 논문
- 확인 범위: 본문 전체(저자 사본을 텍스트로 추출해 T2x, 4.4절 temporal reprojection, 결과·논의절 위주로 읽음)
- 핵심: SMAA T2x는 프레임마다 MSAA 2x 패턴(−0.25, 0.25)/(0.25, −0.25)에 해당하는 서브픽셀 지터를 걸고, 면적 계산을 지터 방향에 맞춰 ∓0.25 오프셋한다. 두 프레임 값의 평균이 화소 중앙 색이 되도록 하기 위해서다. resolve는 이전 프레임을 reprojection한 뒤, 현재와 이전 velocity 차이로 가중치 w = 0.5·max(0, 1−K|vc−vp|)(K=30)를 정해 c = (1−w)·cc + w·cp로 섞는다. 가중치가 최대 0.5인 단순 2프레임 평균이다. velocity 크기를 color alpha에 거칠게 저장해 SMAA가 velocity도 같이 번지게 한다. 읽은 범위(T2x, 4.4절, 논의)에서는 화소를 건너뛰는 규칙이나 "경계가 아닌 화소는 지터가 영향을 주지 않는다"는 서술을 찾지 못했고, resolve는 화면 전체에 적용되는 것으로 설명된다.
- 비용 정보: GeForce GTX 470, 1080p, Crysis 2: SMAA T2x 평균 1.3 ms, SMAA 4x 2.6 ms(보충 자료 비교는 GTX 480). T2x resolve만의 비용은 원문에 없음.
- 우리 파이프라인과의 관계: ④의 원형. 지터로 두 프레임 값이 달라지는 것은 경계 화소뿐이라는 가정을 이 논문이 쓰지 않는다. resolve 판정 전부가 이전 프레임 색과 현재 프레임 색을 읽어야 한다는 구조(resolve 비용의 대부분이 history 읽기)가 여기서 나온다.
- 이미 시험했는지: 예(④ 자체, 인계 문서 2절)
- 이전 조사: 있음(SMAA CGF 2012)

### T3-09 AMD, "FidelityFX Super Resolution 2 (FSR 2) Temporal Upscaling" 기술 문서 (FidelityFX SDK manual)
- 서지: AMD GPUOpen / FidelityFX Super Resolution 2.x 기술 문서(Super Resolution (Temporal)) / FidelityFX SDK manual, 연도 페이지에 명시 없음(FSR 2.2 자동 마스크 설명 포함) / https://gpuopen.com/manuals/fidelityfx_sdk/techniques/super-resolution-temporal/
- 종류: 문서
- 확인 범위: 문서 전체(앞 100,000자 + 뒤 88,898자). 셰이더 소스는 열지 못함(GitHub 직접 경로가 404였다).
- 핵심: 판정에 쓰는 정보가 세 갈래로 나뉜다. (1) 현재 프레임 데이터로 만드는 것: 3×3에서 가까운 depth와 motion vector를 고르는 dilation, 현재 깊이와 "재투영한 이전 깊이"를 비교하는 depth clip(차이가 Akeley 분리 상수 kSep 이상이면 disocclusion=1, 마스크를 0~1로 저장). 여기서 이전 프레임 색은 읽지 않고 이전 깊이만 쓴다. (2) 이전 프레임에서 저장한 상태: R16G16 float "lock" 텍스처(R=남은 수명, G=만들 때 휘도)를 이중 버퍼로 유지하고 재투영해 읽는다. 수명은 프레임마다 (초기 수명 / 지터 시퀀스 길이)씩 줄고, 락 휘도가 현재와 크게 다르면 신뢰하지 않는다. 락은 3×3 휘도 검사로 만들며 얇은 선(전선, 철망)이 rectification에 지워지지 않게 한다. (3) 응용이 주는 마스크: reactive mask(R8, 0~1, 현재 프레임 비중을 올림), transparency & composition mask(락과 휘도 불안정 요소를 줄임). 문서에 "건너뛰는" 화소나 early-out 규칙은 없고, 모든 화소가 이전 출력과 lock을 읽는다.
- 비용 정보: 문서 표, DX12, 렌더 해상도 기준 업스케일 비용(RCAS 제외): 4K Quality 모드 RX 7900 XTX 0.7 ms, RX 6800 XT 1.2 ms, RX 5700 XT 2.4 ms, RX 590 5.4 ms; 1080p 목표 Quality 모드 RX 7900 XTX 0.2 ms, RX 590 1.3 ms. 표는 0.1 ms 단위로 반올림, 변경될 수 있다고 명시. NVIDIA RTX 3060 Ti 수치는 없음.
- 우리 파이프라인과의 관계: 업스케일러라 구조가 다르지만 판정 입력 구분이 참고가 된다. depth clip은 이전 색 없이 현재 깊이와 재투영된 이전 깊이만으로 "이 화소의 history를 믿을 수 없다"를 판정한다. 즉 history 색을 읽지 않아도 현재 프레임 + 이전 깊이로 일부 화소(disocclusion)의 rejection이 가능하다. 반대 방향인 "history가 안전하다"를 보증하는 판정은 이 문서에 없고, lock은 history를 더 믿는 방향이라 오히려 이전 프레임 저장 상태를 요구한다.
- 이미 시험했는지: 아니오(이전 깊이 기반 판정은 DepthEarly 계열이 부분적으로 시도, 인계 문서 6절 "DepthEarly")
- 이전 조사: 없음

### T3-10 Jimenez, "Dynamic Temporal Antialiasing and Upsampling in Call of Duty", SIGGRAPH 2017 Advances in Real-Time Rendering
- 서지: Jorge Jimenez (Activision) / Dynamic Temporal Antialiasing and Upsampling in Call of Duty / SIGGRAPH 2017 Advances in Real-Time Rendering in Games (Digital Dragons 2018 재발표) / https://www.activision.com/cdn/research/Dynamic_Temporal_Antialiasing_and_Upsampling_in_Call_of_Duty_v4.pdf
- 종류: 발표
- 확인 범위: 슬라이드 PDF 전체(슬라이드 본문 텍스트 추출, 그림은 읽지 못함)
- 핵심: Filmic SMAA T2x를 해상도가 변하는 temporal upsampler(TU2x, TU4x)로 확장한 발표다. 우리 주제와 관련 있는 부분은 "Dynamic Subpixel Jittering"이다. 화면 움직임이 이미 서브픽셀 샘플을 바꿔 주므로 속도에 따라 지터를 다르게 쓰는 편이 낫다고 분석한다. 1x AA에서 속도 약 0.5 px면 지터를 끄는 편이 샘플 착지가 좋고(3 샘플), 속도 약 1 px면 2배 지터가 좋으며, T2x에서 1 px 속도는 잘 되지만 0.5 px에서는 안 좋다(1 샘플). 정점 셰이더에서 속도에 따라 지터 크기를 코사인으로 조절하는 식을 제시하고, 16개 Halton 지터가 움직일 때 1x나 2x 지터보다 꼭 낫지 않다고 결론한다("최적 샘플링은 속도에 따라 다르다"). 또 5-sample bicubic 대신 현재 프레임 이웃(이미 neighborhood clamp 때문에 읽어둔 값)으로 history 이웃을 추정하는 1-sample spatio-temporal bicubic을 소개한다.
- 비용 정보: PlayStation 4, 1920×1080 입력 T2x 0.8~0.99 ms(범위는 장면 구간), 1440×1080 TU2x 0.75~0.94 ms, TU4x 1.0~1.26 ms, 960×1080 TU2x 0.67~0.9 ms, TU4x 0.95~1.2 ms. 패스별 분해 없음.
- 우리 파이프라인과의 관계: 움직이는 구간에서 지터를 끄거나 줄이는 방식의 근거 문헌이다. 움직이는 화면에서 지터 없이도 샘플 착지가 괜찮다는 분석은 우리 선택 경로("이동 중 jitter가 없어 1X 모양")의 배경이 된다. 정지 구간(속도 0)에서는 지터가 필요하므로 이 방식으로 jitter를 끄고 resolve를 건너뛸 수는 없다. 1-sample spatio-temporal bicubic은 history 읽기를 줄이는 쪽(topic 1/2의 resolve 비용 감소)과 관련.
- 이미 시험했는지: 일부(선택 경로의 이동 중 jitter 없음, 인계 문서 3절 A-SEL)
- 이전 조사: 없음

### T3-11 Hollander, Boubekeur, Eisemann, "Adaptive Supersampling for Deferred Anti-Aliasing", JCGT 2013
- 서지: Matthias Hollander, Tamy Boubekeur, Elmar Eisemann / Adaptive Supersampling for Deferred Anti-Aliasing / Journal of Computer Graphics Techniques 2(1), 2013 / http://jcgt.org/published/0002/01/01/
- 종류: 논문
- 확인 범위: 본문 전체(논문 PDF 텍스트 추출)
- 핵심: 확대 G-buffer에서 화소마다 필요한 샘플 수 k를 현재 프레임 데이터만으로 정한다. 샘플 창 안 깊이 분산(k_d), 법선 원뿔 크기(k_n), 먼저 1샘플로 셰이딩한 결과 S의 4-이웃 휘도 범위(shading metric)를 쓰고 k = max(k_d, k_n)로 정한 뒤 shading 항을 함께 쓴다. 기하 항은 shading 항이 놓치는 서브 Nyquist 기하 디테일을 잡아 준다. 같은 k의 화소를 모아서 셰이딩하려고 stencil에 k를 쓰는 방안을 제시하지만, stencil과 depth 비교를 이용한 그룹화는 모든 테스트에서 약 20% 느렸고(shader stencil export가 표준이 아님), 스레드 divergence와 비일관 텍스처 접근 때문에 샘플 수를 절반으로 줄여도 시간이 절반이 되지 않는다고 밝혔다. temporal coherence는 후속 연구 과제로 남겼다.
- 비용 정보: GeForce GTX 480, 1024×768, Sponza(OpenGL): 2×2 기준 프레임 26.0 ms에서 22.9 ms, 샘플 비율 57.8%, PSNR 91.14 dB; 3×3 34.9에서 30.69 ms(샘플 53.4%); 4×4 57.48에서 51.68 ms(53.14%). 같은 표의 "stalled" 열도 있음.
- 우리 파이프라인과의 관계: (a) 현재 프레임 데이터만으로 건너뛸 화소를 판정하는 사례(깊이 분산, 법선 원뿔, 휘도 범위). SMAA의 edge 패스가 이미 현재 프레임 휘도 대비로 비슷한 판정을 한다는 점에서 새 정보는 아니다. 비용 면에서 교훈이 되는 부분은 화소를 걸러내도 GPU divergence 때문에 절감이 판정 비율만큼 나지 않는다는 점과, stencil/depth 마스크로 화소를 모으는 방식이 20% 느렸다는 보고다. 이 논문은 temporal을 다루지 않으며 지터 아래 깜빡임에 대한 분석이 없다.
- 이미 시험했는지: 아니오(현재 프레임 깊이·법선 기반 판정은 인계 문서에 없음. 경계 선택 자체는 ER/ERDB에서 함)
- 이전 조사: 없음

### T3-12 Marrs, Spjut, Gruen, Sathe, McGuire, "Improving Temporal Antialiasing with Adaptive Ray Tracing", Ray Tracing Gems 22장 (2019)
- 서지: Adam Marrs, Josef Spjut, Holger Gruen, Rahul Sathe, Morgan McGuire / Improving Temporal Antialiasing with Adaptive Ray Tracing / Ray Tracing Gems (Haines, Akenine-Möller 편), Apress 2019, Chapter 22 / https://doi.org/10.1007/978-1-4842-4427-2_22 (저자 사본 https://research.nvidia.com/sites/default/files/pubs/2019-03_Improving-Temporal-Antialiasing//Marrs2019_Chapter_TemporalAntialiasingWAdaptiveRays.pdf)
- 종류: 논문(책 장, HPG 2018 ATAA의 확장판)
- 확인 범위: 장 전체(텍스트 추출). 표 22-1, 22-2의 숫자는 그림이라 추출되지 않아 읽지 못함.
- 핵심: T3-03을 확장해 판정 기준을 자세히 쓴다. 자동 분할은 (1) motion vector로 화면 밖 disocclusion과 물체 disocclusion을 판정(결과가 다른 기준을 덮어씀, early exit), (2) 3×3 컨볼루션으로 법선, 깊이, mesh ID, 휘도의 도함수를 구하는데 각각 단독으로는 부족하다고 평가한다(법선은 층진 물체와 undersampled 재질을 놓침, 깊이는 비스듬한 평면에서 false positive, mesh ID는 물체 내부를 놓침, 휘도는 휘도가 비슷한 경계를 놓침). (3) 현재 휘도와 history 위치 휘도의 비교. 중요한 부분은 "분할 history가 마스크를 시간적으로 안정시키는 데 중요하다. TAA에 매 프레임 서브픽셀 jitter가 걸리기 때문"이라는 설명이다(UE4 구현 절). 즉 현재 프레임 데이터로만 만든 화소 마스크는 jitter 때문에 프레임마다 흔들리고, 한 번 선택된 화소는 몇 프레임 더 같은 분류를 유지하게 해서 막는다. 대안으로 마스크를 ray tracing 전에 필터링하는 방법을 든다(광선이 더 늘어남). 한계 절은 마스크가 jitter 1샘플 기하만 보므로 서브픽셀 기하가 마스크에서 나타났다 사라지는 공간적 번갈음이 생긴다고 적었다.
- 비용 정보: GeForce RTX 2080/2070, 1080p, Modern House: 103,838 화소(5%)를 ray tracing 대상으로 선택, FXAA 패스 최대 0.75 ms(전체 새 프레임일 때), 카메라 이동 시 5% 미만 화소가 FXAA 대상. SSAA 대비 2~4배 빠르고, ray workload compaction(선택 화소 위치를 1차원 버퍼에 모아 dispatch)으로 13~29% 추가 개선, 다만 마스크가 프레임마다 달라 compaction이 항상 이득은 아니라고 밝혔다. 표의 ms 값은 읽지 못함.
- 우리 파이프라인과의 관계: (a)와 (b)를 한 곳에서 다룬 가장 직접적인 문헌. 현재 프레임 기반 판정(깊이, 법선, ID, 휘도)이 jitter 아래에서 프레임마다 바뀐다는 실패 모드와, 저장된 이전 프레임 분류로 막는 해법(마스크 32비트 하나에 두 정수)이 명시되어 있다. 저장 방식 비용은 마스크 텍스처 읽기·쓰기 한 번씩이라 우리 경계 raw edge 읽기 3곳과 같은 크기의 읽기이다(추정). 우리 ERSP는 현재와 이전 raw edge를 읽는 판정이라 이 방식과 유사한 위치에 있다.
- 이미 시험했는지: 부분적으로(ERDB의 차이 band가 정지 중 깜빡임을 막는 것, 인계 문서 4절). 이전 프레임 판정 저장을 지터 안정화에 쓰는 시험은 아니오.
- 이전 조사: 있음(Marrs 외 Adaptive Temporal Antialiasing, 일부만 읽음)의 확장판. 이번에 본문 전체를 읽음.

### T3-13 Yang, Liu, Salvi, "A Survey of Temporal Antialiasing Techniques", Computer Graphics Forum 39(2) (Eurographics 2020 STAR)
- 서지: Lei Yang, Shiqiu Liu, Marco Salvi / A Survey of Temporal Antialiasing Techniques / CGF 39(2), 2020 (Eurographics STAR) / http://behindthepixels.io/assets/files/TemporalAA.pdf (NVIDIA Research 출판물 페이지에서 연결)
- 종류: 논문(STAR)
- 확인 범위: 본문 중 history 검증·rectification, 불안정성, 체커보드(5.3), VRS(8.1), 결론 절을 읽음. 전체를 정독하지는 않음.
- 핵심: 이 주제에 직접 관련된 서술이 세 군데 있다. (1) "매 프레임 다른 jitter를 쓰므로 카메라가 정지해도 한 화소의 샘플 색이 매 프레임 바뀌고, history 거부·rectification이 이 변화를 잘못 무효화할 수 있다"고 설명한다. 저주파 Moiré 때문에 이웃의 색 범위가 프레임마다 바뀌면 history가 매 프레임 새 값으로 잘려 누적이 사실상 꺼지고, rectification을 끄면 깜빡임은 사라지지만 ghosting이 생긴다. 깜빡임과 ghosting 방지는 서로 상충한다. (2) 완화책: motion coherency 검사로 history 보존 쪽으로 clamp를 기울이기(Sousa 2011, Drobot 2014, Epic Games 발표), Karis 2014의 clamp 근처 blend 완화, Jimenez 2016(Filmic SMAA)의 프레임 간 공간 대비 변화로 깜빡임을 감지해 수렴 시간을 늘리기, Quantum Break의 움직임이 작은 물체에서 color bounding box를 완화. (3) 화소별 선택 규칙: UE4는 반투명 재질에 "responsive AA" 플래그를 stencil에 써서 TAA가 blend 계수를 높이게 하고, Uncharted 4도 stencil 마스크(dilated)로 ghosting이 생기기 쉬운 재질을 걸러낸다. VRS 절은 coarse pixel 때문에 공간·시간 아티팩트가 생기며 TAA의 시공간 필터로 재구성한다고 요약하고, 체커보드 절은 매 프레임 쿼드의 반만 셰이딩하고 다음 프레임에 뒤집는 결정적 패턴이라고 설명한다.
- 비용 정보: 해당 부분에 µs/ms 수치 없음(서베이 후반부 TAAU 실험은 읽지 않음).
- 우리 파이프라인과의 관계: 핵심 질문의 실패 모드를 일반 문헌으로 확인해 준다. 정지 중 지터 때문에 화소 색이 바뀌므로 "history 없이 이 화소는 필요 없다"를 현재 프레임만으로 판정하면 jitter 위상에 따라 판정이 바뀌어 깜빡임이 생긴다는 점이 (1)에서 간접적으로 나오고, Marrs 외(T3-12)가 이를 직접 확인한다. stencil 마스크는 UE4, Uncharted 4에서 "history를 덜 믿을 화소"를 고르는 용도이고 "resolve를 건너뛸 화소"를 고르는 용도는 아니다. 서베이는 TSCMAA를 SMAA와 함께 "TAA와 형태학적 AA를 결합한 예"로 한 문장 언급할 뿐 화소를 건너뛰는 구조를 따로 논하지 않는다.
- 이미 시험했는지: 아니오(문헌 요약)
- 이전 조사: 있음(Yang·Liu·Salvi TAA STAR, 본문 미확인). 이번에 일부 절의 본문을 읽음.

### T3-14 Salvi, 시간 supersampling 발표(variance clipping), NVIDIA, GDC 2016
- 서지: Marco Salvi (NVIDIA) / GDC 2016 슬라이드 파일명 `msalvi_temporal_supersampling.pdf`. 슬라이드 제목 문구는 텍스트로 추출되지 않아 확인하지 못했다(STAR 서베이는 같은 저자의 GDC 2016 발표를 인용) / https://developer.download.nvidia.com/gameworks/events/GDC2016/msalvi_temporal_supersampling.pdf
- 종류: 발표
- 확인 범위: 슬라이드 노트 텍스트 전체(그림은 읽지 못함)
- 핵심: history를 현재 프레임 이웃의 색 분포(AABB, variance clipping)로 잘라 ghosting을 막는 설명이다. 본 주제와 관련된 서술은 실패 모드 부분이다. 노트에 따르면 viewport jitter 때문에 가는 선이나 조명 특징이 샘플 사이로 빠지면 현재 색 분포의 분산이 크게 줄어들고, 이때 과거 색이 모두 현재 샘플 색으로 잘려 지수 평균이 초기화된다. 이 일이 jitter로 반복되면 "화면에 움직임이 없는데도" 깜빡임이 생긴다. 해법으로는 샘플을 더 얻거나 사전 필터링 AA로 공간 aliasing을 줄이는 것을 든다.
- 비용 정보: 원문(노트)에 없음
- 우리 파이프라인과의 관계: 정지 구간에서 jitter 때문에 특정 화소의 현재 프레임 샘플이 번갈아 달라지면 어떤 현재 프레임 판정(이웃 범위, 차이 임계값)도 프레임마다 뒤집힐 수 있다는 근거다. 우리 ERDB가 쓴 "차이 band"와 ERSP의 같은 위상 비교(t와 t−2)가 같은 문제를 푸는 방식이다.
- 이미 시험했는지: 부분적으로(ERDB, ERSP)
- 이전 조사: 없음

### T3-15 Wihlidal, "4K Checkerboard in Battlefield 1 and Mass Effect Andromeda", GDC 2017 (슬라이드 일부)
- 서지: Graham Wihlidal (Frostbite Labs, EA) / 4K Checkerboard in Battlefield 1 and Mass Effect Andromeda / GDC 2017(파일명과 슬라이드 설명으로 추정, 슬라이드 텍스트에 학회 표기 없음) / https://www.slideshare.net/slideshow/4k-checkerboard-in-battlefield-1-and-mass-effect-andromeda/72810615
- 종류: 발표
- 확인 범위: 일부(슬라이드 약 100/154장분의 텍스트가 제공됨, SlideShare 텍스트를 도구가 요약한 결과). 일부만 확인했으므로 이 항목의 "없음"은 "읽은 범위에서 안 보임"이다.
- 핵심: 객체 ID와 primitive ID(31비트: 객체 14비트, primitive 17비트)를 색보다 높은 해상도로 만들고 EQAA로 depth와 ID를 색 샘플 수의 2배로 저장해, 체커보드 해상도의 색을 기하 인지 방식으로 재구성하는 설명이다. 읽은 범위에는 motion vector 처리, history 수용/거부, 정지 화소 처리, jitter에 대한 설명이 없었다.
- 비용 정보: PlayStation 4 Pro: 2160p 29.07 ms, 1800p 21.07 ms, 1800p 체커보드 15.99 ms. EQAA depth/stencil resolve 약 0.1 ms씩, HTILE 패치 복사 약 6 µs, 이 기법으로 단순 복사 대비 약 1 ms 절감. resolve에 FP16 명령을 쓰면 약 30% 개선(해당 패스 기준).
- 우리 파이프라인과의 관계: 체커보드 렌더링은 셰이딩을 절반으로 줄이는 기술이라 temporal resolve 시간과 직접 관련이 적다. 판정이 ID와 depth 같은 현재 프레임 데이터를 쓴다는 점만 참고한다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

## 핵심 질문에 대한 답

질문: jitter를 켠 상태에서 history를 읽지 않고도 "이 화소는 resolve가 필요 없다"고 판정하는 방법이 있는가?

**한 줄 결론.** 읽은 범위의 문헌에는 jitter가 켜진 채로 history를 읽지 않고 "건너뛰어도 깜빡이지 않는다"를 보증하는 방법이 없다. 화소를 건너뛰는 사례(TSCMAA)는 문서에 jitter 서술이 없고, jitter를 다루는 문헌(T3-12, T3-13, T3-14)은 현재 프레임만으로 만든 판정이 jitter 때문에 프레임마다 흔들린다는 실패 모드를 보고하며 그 해법으로 이전 프레임 판정 저장이나 history 비교를 쓴다.

### (a) 현재 프레임 정보만 쓰는 판정
- **TSCMAA(T3-01):** 현재 프레임 luma 차이 문턱으로 경계 후보를 뽑고, 그 중 50%만 TAA 후보로 쓴다. 후보가 아닌 화소는 CMAA 결과를 그대로 낸다. 선택된 화소의 history는 읽지만 선택 판정은 현재 프레임이다. 문서에 서브픽셀 jitter 서술이 없어서 비경계 화소가 jitter로 흔들리는지 알 수 없다. 50%를 고르는 기준은 문서에 없다.
- **Marrs 외(T3-03, T3-12):** motion vector로 disocclusion을 판정하는 단계가 다른 기준을 덮어쓰고 early exit한다(이전 색을 읽지 않음). 이어서 깊이, 법선, mesh ID, 휘도의 3×3 도함수를 쓴다. 휘도 도함수는 현재와 history 위치 휘도 비교를 포함한다. 저자들은 법선, 깊이, ID, 휘도 각각이 놓치는 경우가 다르다고 평가하고 조합해 쓴다.
- **FSR 2(T3-09):** depth clip은 현재 깊이와 재투영한 이전 깊이만 비교해 disocclusion 마스크를 만든다. 이전 색은 읽지 않는다. 이쪽은 "history가 틀렸다"를 판정하는 방향이고 "history 없이 안전하다"를 판정하는 방향이 아니다.
- **Checkerboard(T3-07):** 재구성 셰이더가 "이번 프레임에 렌더된 화소면 그대로, 움직임이 없으면 이전 프레임 값을 그대로 읽고 끝"으로 판정한다. 입력이 motion vector와 깊이다.
- **Hollander 외(T3-11):** 깊이 분산, 법선 원뿔, 휘도 범위로 화소별 샘플 수를 정한다. temporal이 아니다.
- **실패 모드(jitter가 켜진 경우):** Salvi(T3-14)와 STAR(T3-13)가 같은 말을 한다. jitter가 매 프레임 다르면 정지 상태에서도 한 화소의 현재 샘플이 프레임마다 바뀌고, 현재 프레임 분포로 만든 판정(clamp 범위, 분산)이 번갈아 달라져 깜빡임이 생긴다. Marrs 외(T3-12)는 이를 마스크 자체에서 확인한다. 서브픽셀 기하가 jitter 한 샘플에만 잡히면 마스크에 나타났다 사라진다.
- **jitter에 둔감한 화소 조건:** 비경계 화소가 두 jitter 위상에서 같은 색을 낸다고 서술하거나 그 가정으로 건너뛰는 출처는 찾지 못했다. SMAA T2x 논문(T3-08)은 resolve를 화면 전체에 적용하는 것으로 설명하고, STAR(T3-13)는 jitter 때문에 모든 화소의 샘플 색이 바뀐다고 쓴다. (추정) 색 기울기에 jitter 이동량(약 0.25 화소)을 곱한 값이 허용 오차(예: 1/255) 이하인 화소만 두 위상에서 같다고 볼 수 있다. 이 조건은 평탄한 화소에만 성립하고, 텍스처 디테일과 스페큘러가 있는 화소는 비경계여도 위상마다 달라질 수 있다. 우리 ERDB의 차이 band(정지 중 세부 화소가 오가던 비율 Bistro 2.09%에서 0.004%)가 이 문제의 실측이다.
- **비용:** 현재 프레임 판정은 추가 history 읽기가 없다. TSCMAA는 후보 목록을 만들고 indirect dispatch를 쓴다(T3-01, T3-02). 우리 측정에서 빈 compute 패스 약 51 µs, edge 패스 UAV 쓰기 +23~29 µs라서 후보 목록이나 마스크를 만드는 비용이 따로 든다.

### (b) 이전 프레임 판정을 저장해 쓰는 방식
- **Marrs 외(T3-03, T3-12):** 마스크를 half 정수 두 개로 32비트 한 텍스처에 묶어 저장한다(방식 값, 이전 프레임 분류 history). 한 번 ray tracing으로 분류된 화소는 몇 프레임 더 같은 분류를 유지하고, motion vector가 크게 바뀌면 초기화한다. 저자 설명은 jitter가 매 프레임 걸리므로 이 history가 마스크를 안정시키는 데 중요하다는 것이다. 대안으로 마스크를 필터링할 수 있지만 광선이 더 늘어난다고 적었다. 마스크 생성은 기존 TAA 패스 안에서 하며 별도 패스가 없다.
- **FSR 2 lock(T3-09):** 화소별 R16G16 float(남은 수명, 생성 시 휘도)를 이중 버퍼로 두고 재투영해 읽는다. 수명은 프레임마다 (초기 수명 / jitter 시퀀스 길이)씩 줄고, 휘도가 크게 달라지면 무효다. 락은 history를 더 믿게 하는 방향이다.
- **VALAR와 NVIDIA Adaptive Shading(T3-04, T3-05):** 다음 프레임의 셰이딩 속도를 이전 프레임 입력의 휘도로 만든다. 판정이 지난 프레임 데이터라서 reprojection이나 한 프레임 지연이 따른다.
- **비용과 실패 모드:** 저장 방식은 판정용 텍스처 한 번 읽기와 한 번 쓰기를 더한다(추정, 우리 측정으로 화면 전체 texel 읽기 약 2.5 µs). 판정이 한 프레임 늦으므로 갑자기 움직이는 물체에 반응이 늦고, ATAA는 motion vector 변화를 초기화 조건으로 둔다. VALAR는 판정이 프레임마다 흔들려도 temporal 불안정이 생긴다고 경고한다.

### (c) 타일 단위 판정
- **VALAR와 NVIDIA Adaptive Shading(T3-04, T3-05):** 16×16 타일(Intel 8×8)별로 이전 프레임 입력의 휘도/velocity에서 shading rate를 정한다. 판정은 compute 패스로 하며 비용이 화면 크기에 비례해 고정이다. 타일 판정이 하드웨어 VRS에서는 셰이딩 호출 수 감소로 이어진다(Arc A370M 4K에서 호출 15~34% 감소, 민감도 설정별). 쿼터 레이트에서는 coarse 화소가 temporal 정보를 덜 가져 XeSS와 함께 깜빡이거나 깨질 수 있다고 한다.
- **CMAA2(T3-02):** 후보 목록과 DispatchIndirect를 쓴다. 문서는 pixel shader 스텐실 마스크 방식이 마스크된 화소에도 스레드를 띄워 낭비한다고 비교한다. Hollander 외(T3-11)는 stencil/depth로 같은 k 화소를 모으는 방식이 모든 테스트에서 약 20% 느렸다고 보고했다. 같은 맥락에서 STAR 검색 결과의 특허 서술은 화소 단위 stencil이 2×2 quad 셰이딩 때문에 이득이 적다고 한다(검색 결과 요약, 본문은 열지 않았으므로 근거로 쓰지 않음).
- **STAR(T3-13):** UE4의 responsive AA와 Uncharted 4의 stencil 마스크는 "history를 덜 믿을 화소"를 고르는 것이고 화소 단위 stencil이다. resolve 자체를 건너뛰는 타일 판정은 확인하지 못했다.
- **판정:** 타일 단위 판정에서 비용을 줄이려면 판정이 compute 패스 없이 이미 있는 패스 안에서 나와야 한다. 우리 측정에서 compute 패스 하나만으로 51 µs이고 edge 패스 UAV 쓰기가 23~29 µs이므로, 문헌 속 구현(T3-04, T3-05, T3-02)을 그대로 쓰면 이득보다 비용이 크다. 타일 판정이 가능하다면 그 마스크는 기존 패스의 출력 텍스처에서 얻거나 아주 작은 해상도의 pixel shader 패스로 얻어야 한다(인계 문서 6절 "패킹 목록 대신 화면 전체 마스크 compute", "edge 패스에서 경계 근처 마스크 작성(N)"과 같은 방식은 제외).

## 이 주제의 후보 아이디어

µs 추정은 우리 측정(화면 전체 texel 읽기 약 2.5 µs, 빈 compute 패스 약 51 µs, edge 패스 UAV 쓰기 +23~29 µs, camera velocity 패스 약 25 µs)에서 낸 것이다. 모두 추정이며 시험하지 않았다.

1. **정지 구간 선택 판정을 N프레임마다 한 번만 하고 결과를 저장해 재사용(이전 프레임 판정 저장 + 수명).**
   - 바뀌는 비용 요소/구간: 정지 구간의 경계 선택과 같은 위상 검사(ERSP 38.8 µs와 FR 15.4 µs의 차이 약 23 µs, 인계 문서 7절).
   - 근거: ATAA의 분류 history와 FSR 2 lock의 수명 감소(T3-03, T3-12, T3-09). 판정을 매 프레임 다시 하지 않고 수명이 남은 동안 저장된 판정을 읽는다.
   - 예상 방향(추정): 판정 비용 약 23 µs를 N=4면 약 6 µs로 나누고 판정 텍스처 읽기·쓰기를 더해도 정지 구간이 ERSP보다 약 10~13 µs 짧아질 수 있다. 판정 텍스처 읽기·쓰기가 각 약 2.5 µs라는 가정이다.
   - ④ 품질 위험: 갱신 사이 프레임에 카메라 정지 중 물체가 움직이면 최대 N−1프레임 잔상이 돌아올 수 있다(ERSP가 풀었던 문제). 수명을 속도(OV) 판정과 연동해야 한다.
   - 시험 방법: ERSP-OV에 판정 텍스처를 붙이고 정지 프레임에서만 수명 N=2, 4를 시험. 바이트 비교로 ERSP와 다른 화소 수, 이동 물체 영역 PSNR, 정지 구간 µs를 비교.
   - 근거 출처: T3-03, T3-12, T3-09.

2. **8×8 타일 단위 "안정" 플래그를 이전 프레임에서 만들어 neighborhood 셰이더에서 동적 분기로 history 읽기를 건너뜀(타일 판정).**
   - 바뀌는 요소/구간: 정지 구간과 이동 구간의 neighborhood 패스 history 읽기(화소당 약 2.5 µs 단위).
   - 근거: VALAR의 8×8 타일 판정과 타일 단위 shading rate(T3-05). 타일 안 화소가 모두 같은 분기를 타면 GPU 분기가 균일하다(Hollander 외, T3-11이 화소 단위 분기는 divergence 때문에 절감이 판정 비율만큼 나지 않는다고 보고).
   - 예상 방향(추정): 평탄한 큰 영역에서 history 읽기가 사라져 그 영역의 resolve 비용이 거의 0이 된다. 타일 마스크는 edge 텍스처를 작게 줄이는 pixel shader 패스 1회가 필요하고 그 패스 비용은 모른다. 빈 compute 패스 약 51 µs와는 별개의 비용이며, pixel shader 패스가 compute 패스보다 얼마나 싼지는 우리가 측정하지 않았다(미해결).
   - ④ 품질 위험: 타일 경계에서 판정이 뒤집힐 때 깜빡임(T3-05의 쿼터 레이트 실패, T3-12의 마스크 번갈음). 이력(수명)을 같이 써야 한다. 타일에 경계가 하나라도 있으면 타일 전체를 resolve해야 하므로 경계가 많은 장면(Minecraft)에서는 효과가 적을 것이다.
   - 시험 방법: 타일 크기 8, 16에서 평탄 타일 비율을 Bistro, Minecraft에서 먼저 센다(측정 없이 정지 이미지 분석만 가능). 이득이 있는 비율이 나오면 구현.
   - 근거 출처: T3-05, T3-04, T3-11, T3-12.

3. **neighborhood 패스가 이미 읽은 현재 프레임 이웃 색의 기울기로 "jitter에 둔감한 평탄 화소"를 판정하고 그 화소는 history를 읽지 않음(현재 프레임만 쓰는 판정).**
   - 바뀌는 요소/구간: 정지·이동 구간의 history 읽기. 추가 읽기가 없어서 판정 비용이 0에 가깝다.
   - 근거: 비경계 화소가 두 jitter 위상에서 같은 색을 내는 조건을 문헌이 서술하지 않는다(핵심 질문의 답 (a)). 기울기 × 0.25 화소 ≤ 허용 오차라는 우리 쪽 추정 조건이다.
   - 예상 방향(추정): 하늘, 벽 같은 평탄 영역에서 history 읽기 제외. 허용 오차를 1/255 수준으로 하면 해당 비율이 낮을 것이다.
   - ④ 품질 위험: 6절의 "이웃 색 범위 검사(ERD, ERD5)"가 정지 중 세부 깜빡임이 남았다고 하므로 같은 실패가 반복될 수 있다. ERD가 어떤 입력으로 범위를 쟀는지는 인계 문서만으로 확인하지 못해서, 시험 전에 브랜치 문서를 확인해야 한다. 이 아이디어가 ERD와 같으면 폐기.
   - 시험 방법: ERD 브랜치 설계와 비교한 뒤, 같지 않으면 ERDB 위에 평탄 조건만 추가하고 정지 중 깜빡임 화소 비율을 비교.
   - 근거 출처: T3-13, T3-14, T3-08.

4. **속도에 따라 jitter 크기를 연속으로 줄임(Dynamic Subpixel Jittering).**
   - 바뀌는 요소/구간: 이동 구간. 움직임이 클수록 jitter 크기를 줄여서 비경계 화소의 위상 간 색 차이를 줄이므로 건너뛸 화소 판정의 허용 오차가 쉬워진다.
   - 근거: Jimenez(T3-10)는 속도 약 0.5 px에서 jitter를 끄는 편이 샘플 착지가 좋다고 분석하고 정점 셰이더에서 속도에 따라 코사인으로 jitter를 줄이는 식을 보인다. 우리 선택 경로(A-SEL)는 이동 중 jitter를 끄는 이진 방식이다.
   - 예상 방향: 시간 이득 직접 없음. 다른 건너뛰기 아이디어(2, 3)의 허용 오차를 완화하는 보조. 정점 셰이더 비용은 미미(추정).
   - ④ 품질 위험: 카메라 정지 직후 jitter 복원이 잔상·번쩍임과 얽힌다(A-SEL에서 사용자가 확인한 "마우스를 조금씩 움직일 때 번쩍임").
   - 시험 방법: 이진 대신 연속 스케일을 SEL에 넣었을 때 번쩍임이 줄어드는지 확인. 시간 측정은 필요 없음.
   - 근거 출처: T3-10.

5. **판정 마스크에 이력을 넣어 번갈음을 막음(선택 안정화).** 우리 ERSP가 이미 현재와 이전 raw edge를 읽어 쓰는 것과 같은 구조이므로 새로운 시간 이득은 없다. ATAA가 이력 대신 마스크 필터링도 가능하다고 한 점(T3-12)만 참고한다. 인계 문서 4절의 ERDB 차이 band와 같은 방향이라 "6절/4절과 같음"으로 분류한다.

## 확인 못 한 출처

- **Yang, Zhdan, Kilgariff, Lum, Zhang, Johnson, Rydgard, "Visually Lossless Content and Motion Adaptive Shading in Games", Proc. ACM CGIT 2019 (I3D 2019):** 서지는 검색 결과에서 확인했고 ACM 페이지가 403이어서 본문을 열지 못했다. NVIDIA 해설(T3-04)과 Intel VALAR 문서(T3-05)로 대체했다. 판정식(타일 손실 추정)의 세부는 읽지 못했다.
- **Stappen, Unterguggenberger, Kerbl, Wimmer, "Temporally Stable Content-Adaptive and Spatio-Temporal Shading Rate Assignment for Real-Time Applications", Pacific Graphics 2021 단신(65~66쪽):** 서지는 검색에서 확인. diglib.eg.org와 TU Wien 서버가 접속 시간 초과여서 본문을 못 읽었다. 타일 판정의 시간 안정성에 직접 관련되는 후보다.
- **Vaidyanathan 외, "Coarse Pixel Shading", HPG 2014:** Intel 호스팅 PDF가 403(또는 10 MB 한도 초과), 룬드 대학 서버 접속 실패로 본문을 못 읽었다. 검색 결과로는 서지(DOI 10.2312/hpg.20141089)만 확인.
- **Jimenez, "Filmic SMAA: Sharp Morphological and Temporal Antialiasing", SIGGRAPH 2016 Advances:** Activision 연구 페이지는 PPTX만 제공하고 크기가 약 217 MB여서 열지 못했다. STAR(T3-13)가 인용한 "공간 대비 변화로 깜빡임을 감지" 규칙의 원문을 확인하지 못했다.
- **Karis, "High Quality Temporal Supersampling", SIGGRAPH 2014 Advances (UE4 TAA, responsive AA stencil):** pptx 주소가 406을 돌려줘 못 열었다. responsive AA 설명은 STAR(T3-13)의 인용으로만 알고 있다.
- **Wihlidal, "4K Checkerboard in Battlefield 1 and Mass Effect Andromeda" GDC 2017 전체 슬라이드:** SlideShare 텍스트 약 100/154장분만 확인(T3-15, 일부로 표시). EA Frostbite 원본 링크는 404.
- **Drobot, GPU Pro 6 "Hybrid Reconstruction Antialiasing" 장:** 책 본문은 열지 못했고 SIGGRAPH 노트만 읽었다(T3-06).
- **El Mansouri, "Rendering Rainbow Six Siege", GDC 2016:** GDC Vault 페이지에 초록만 있다. 내용은 Intel 백서(T3-07)의 서술로만 안다.
- **Valient, Killzone Shadow Fall (SIGGRAPH 2014):** 인용된 경로가 404.
- **Intel TSCMAA 샘플 소스(ColorDepthIn/TSCMAA 셰이더):** 코드 샘플 PDF에는 첨부 패키지로만 언급되고 GameTechDev GitHub에는 TSCMAA 저장소가 없다. 따라서 "TAA 후보를 50%로 줄이는 기준"과 "샘플이 jitter를 끄는지"는 소스로 확인하지 못했다. 지침에서 언급한 "TSCMAA는 jitter를 끈다"는 서술도 문서 PDF에서는 확인되지 않는다(문서는 jitter를 언급하지 않을 뿐이다).
- **Unreal Engine TSR 문서, Unity HDRP TAA, UE 소스(TemporalAA 셰이더):** 검색에서 화소 분류·타일 판정에 관한 공개 자료를 찾지 못했다. 소스 저장소는 비공개로 열지 못했다.
- **화소 단위 stencil 마스크 resolve 특허 서술(US10319064 등):** 검색 결과 요약만 보았고 본문을 열지 않아 근거로 쓰지 않았다.
