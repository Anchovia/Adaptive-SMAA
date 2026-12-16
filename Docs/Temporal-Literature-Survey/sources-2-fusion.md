# 주제 2: 패스 융합과 대역폭

범위: TAA/SMAA resolve를 다른 전체 화면 패스에 합치는 방법, render target 읽기·쓰기와 대역폭, DCC, history 읽기의 texture cache 동작, DX11에서 compute 대 pixel shader 후처리 비용(UAV 쓰기, 전환, 빈 dispatch), GPU 벤더 최적화 문서.

참고용 우리 측정: 화면 전체 texel 읽기 약 2.5 µs, 빈 compute 패스 약 51 µs, edge 패스 UAV 쓰기 +23~29 µs, Gather 같은 texel 읽기 +6.5~7.5 µs.

---

### T2-01 Deligiannis, "Advanced API Performance: Shaders", NVIDIA Technical Blog, 2023
- 서지: Johannes Deligiannis / Advanced API Performance: Shaders / NVIDIA Technical Blog, 2023-09-01 / https://developer.nvidia.com/blog/advanced-api-performance-shaders
- 종류: 블로그(벤더 공식)
- 확인 범위: 본문 전체(WebFetch로 열어 읽음)
- 핵심: 전체 화면 패스에서 warp 간 지연 차이가 크면 compute shader 변환을 고려하라고 한다. pixel shader에서 UAV에 쓰면 드라이버가 Early-Z를 끄는 경우가 있는 패턴으로 나열한다(clip/discard, depth 쓰기와 같은 목록). 전체 화면 compute 패스에는 thread group ID swizzling으로 L1/L2 적중률을 높이라고 하고, 단일 채널 texture quad는 Gather가 연속 Sample보다 지연을 거의 4배 줄인다고 한다. 점 필터는 TEX 유닛 빠른 경로라 최대 2배라고 한다.
- 비용 정보: 수치는 "Gather 지연 약 4배 감소", "점 필터 최대 2배", 그 밖에 원문에 GPU별 µs 없음. ROP, render target 쓰기, 대역폭은 다루지 않음.
- 우리 파이프라인과의 관계: edge 패스에 UAV 쓰기를 넣었을 때 +23~29 µs가 나온 것과 같은 방향의 경고(UAV 쓰기가 pixel 경로의 최적화를 끈다). Gather 이득은 단일 채널 가정이라 4채널 색을 같은 texel에서 읽는 우리 경우(+6.5~7.5 µs)와 조건이 다르다. neighborhood 패스를 compute로 바꾸면 swizzle로 캐시 적중을 올릴 수 있다는 점은 새 정보지만, 빈 compute 패스 51 µs가 이를 상쇄한다.
- 이미 시험했는지: 일부 겹침. UAV 쓰기(964238f, N), Gather(G, c333459). thread group swizzle은 아니오.
- 이전 조사: 없음

### T2-02 Choi, "Advanced API Performance: Barriers", NVIDIA Technical Blog, 2021
- 서지: Jiho Choi / Advanced API Performance: Barriers / NVIDIA Technical Blog, 2021-10-22 / https://developer.nvidia.com/blog/advanced-api-performance-barriers
- 종류: 블로그(벤더 공식, DX12)
- 확인 범위: 본문 전체(WebFetch)
- 핵심: 불필요한 barrier와 그에 따른 wait-for-idle이 DX11에서 DX12로 옮길 때 흔한 성능 문제라고 한다. 중복 전환, read-to-read barrier, COMMON 상태 사용을 피하라고 한다. UAV barrier와 compute-graphics 전환 자체는 다루지 않는다.
- 비용 정보: 원문에 µs 없음.
- 우리 파이프라인과의 관계: 우리는 DX11이라 barrier는 드라이버가 넣는다. 이 글은 "패스가 하나 늘면 드라이버가 의존성 때문에 wait-for-idle을 넣을 수 있다"는 일반 근거 정도만 준다. 빈 compute 패스 51 µs의 직접 설명은 아님.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T2-03 Brennan, "Getting the Most Out of Delta Color Compression", AMD GPUOpen, 2016
- 서지: Chris Brennan / Getting the Most Out of Delta Color Compression / AMD GPUOpen, 2016-03-14 / https://gpuopen.com/dcc-overview/
- 종류: 블로그(벤더 공식)
- 확인 범위: 본문 전체(WebFetch)
- 핵심: 셰이더로 UAV 쓰기가 가능하다고 표시한 texture는 (당시 드라이버에서) 압축이 아예 불가능하고, 일부 드라이버는 UAV로 바인드되는 순간 압축 해제한다고 한다. 압축된 target을 동시에 읽고 쓰면 드라이버가 일관성을 보장 못해 해제한다. 부분 채널 쓰기는 읽기-해제-갱신-쓰기가 필요해 비싸니 모든 채널을 같이 쓰라고 한다. RDNA에서는 해제 시점이 다르므로 RGP로 확인하라고 한다.
- 비용 정보: "costly"라고만 하고 수치 없음.
- 우리 파이프라인과의 관계: edge 패스(색 target에 UAV 마스크 쓰기 추가) +23~29 µs와 직접 관련된 설명 후보. 단 RTX 3060 Ti(NVIDIA)에는 AMD 설명이 그대로 적용되지 않는다. 같은 target을 pixel shader 읽기와 RT 쓰기로 동시에 쓰는 ping-pong을 피하라는 점은 FR의 history/출력 MRT 설계에 해당.
- 이미 시험했는지: 일부 겹침(UAV 쓰기 N, 964238f)
- 이전 조사: 없음

### T2-04 AMD GPUOpen, "RDNA Performance Guide"
- 서지: AMD GPUOpen(저자 표기 없음) / RDNA Performance Guide / 2020-05-14 공개, 2021-10-14 갱신(안내 글 기준) / https://gpuopen.com/performance/ (안내: https://gpuopen.com/read-our-new-rdna-performance-guide/)
- 종류: 문서(벤더 공식)
- 확인 범위: 본문 전체(WebFetch로 열어 읽음)
- 핵심: 전체 화면 패스는 compute로 하고 8×8 그룹이 8×8 화소 블록을 쓰게 하라고 한다(full-screen quad 대비 최대 약 2%, helper lane 제거, 캐시 적중 개선). 그러나 render target에 UAV/STORAGE 사용 플래그를 붙이지 말고, 일부 채널만 쓰면 압축이 꺼지며, wave당 256바이트 블록으로 쓰기를 모으라고 한다. Gather4는 대역폭을 줄이지 않지만 텍스처 유닛 트래픽과 주소 VGPR(8→2)을 줄인다고 한다. barrier는 GPU를 비우게 하므로 프레임당 최소화하라고 한다.
- 비용 정보: compute가 full-screen quad보다 "최대 약 2%"(GPU·해상도 명시 없음), fast clear가 일반 clear의 약 100배. 그 외 µs 없음.
- 우리 파이프라인과의 관계: compute로 합치는 선택지가 AMD에서는 이득이라고 하지만 이득 크기가 작다(약 2%). 우리 NVIDIA/DX11에서는 빈 compute 패스만 51 µs라 반대. Gather가 "대역폭 절감 아님, 주소 계산 절감"이라는 설명은, 같은 texel을 Gather로 읽어도 4채널이면 이득이 없을 수 있다는 근거(+6.5~7.5 µs 설명 후보). neighborhood+resolve 융합(FR)은 render target 2개 쓰기이므로 "모든 채널 쓰기" 조건은 만족.
- 이미 시험했는지: 일부 겹침(Gather G, UAV 쓰기 N, 빈 compute)
- 이전 조사: 없음

### T2-05 Sigg and Hadwiger, "Fast Third-Order Texture Filtering", GPU Gems 2, ch. 20
- 서지: Christian Sigg, Markus Hadwiger / Fast Third-Order Texture Filtering / GPU Gems 2 (Addison-Wesley), 2005, ch. 20 / https://developer.nvidia.com/gpugems/gpugems2/part-iii-high-quality-rendering/chapter-20-fast-third-order-texture-filtering
- 종류: 논문(책 장)
- 확인 범위: 본문 전체(WebFetch로 열어 읽음, 요약본)
- 핵심: 이중 3차(bicubic) 필터 출력을 16 texel 대신 하드웨어 bilinear 4번으로 계산한다. 가중치와 offset은 작은 1D 룩업 텍스처에서 읽는다. 8비트 텍스처의 선형 보간은 정밀도가 부족해 3차 필터에는 부족하다고 쓰고, 16비트 이상 텍스처를 쓴다. B-spline은 번지므로 번지지 않으려면 Catmull-Rom 같은 보간 필터를 쓴다고 한다.
- 비용 정보: 원문에 GPU, 해상도, 프레임 시간 없음. 텍스처 캐시 동작도 다루지 않는다.
- 우리 파이프라인과의 관계: history를 reprojection으로 읽을 때 resolve의 history 읽기 횟수(bilinear 1번 vs bicubic 4번 또는 5번 Catmull-Rom 탭)를 줄이는 표준 출처다. 우리 ④의 history 읽기가 resolve 비용 대부분이라는 점에서, 읽기 수를 줄이는 방향의 근거. 이미 bilinear 하나라면 해당 없음. 정지 구간(velocity 0)에서는 history가 정수 texel이라 보간이 필요 없다.
- 이미 시험했는지: 아니오(탭 수 변경 시험은 인계 문서에 없음)
- 이전 조사: 없음

### T2-06 Intel, "Conservative Morphological Anti-Aliasing 2.0"
- 서지: Intel(저자란 비어 있음, 문서 ID 672405) / Conservative Morphological Anti-Aliasing 2.0 / 2018-09-04 갱신 / https://www.intel.com/content/www/us/en/developer/articles/technical/conservative-morphological-anti-aliasing-20.html
- 종류: 문서(벤더 공식)
- 확인 범위: 본문 전체(WebFetch)
- 핵심: 이전 pixel shader + stencil 방식은 마스크된 화소 thread도 dispatch되어 비효율이라고 설명하고, compute로 옮긴 이유로 async compute, shared local memory, indirect dispatch를 든다. edge 정보를 4비트/화소로 압축해 shared memory에서 처리하고, 결과는 필요한 곳만 제자리에서 고쳐 쓰며 전체 화면 복사를 피한다. dispatch는 5개이며 그중 2개는 indirect 인자 계산용 작은 패스다.
- 비용 정보: 추가 비용(ms) Bistro 4,800프레임 평균, CMAA2: GTX 1080 1080p 0.15 / 4K 0.38, Vega 64 0.10 / 0.24, NUC8i7HVK 0.22 / 0.59, NUC6i7KYK 1080p 0.73.
- 우리 파이프라인과의 관계: edge 패스 이후 선택된 화소만 처리하는 구조의 선례. 단, 화소 목록을 만들고 indirect dispatch로 도는 구조라 우리가 이미 본 "빈 compute 패스 51 µs"와 같은 고정비를 별도로 갖는다(원문에는 없음). tone mapping 단계에서 luma 텍스처를 미리 만들어 edge 검출 입력 읽기를 줄이는 방법(8bpp log-luma, 첫 패스 대역폭 약 1/4)은 neighborhood의 읽기 줄이기와 같은 방향이다.
- 이미 시험했는지: 일부 겹침(패킹 목록 compute, AGENTS.md 4절의 Direct 비교)
- 이전 조사: 있음(Strugar·Lake CMAA2, 이번에 본문을 읽음)

### T2-07 Charitos, "Solving the Multi-sampling Problem in Deferred Shading with Temporal Anti-Aliasing", Arm Community blog, 2017
- 서지: Panagiotis Christopoulos Charitos / Solving the Multi-sampling Problem in Deferred Shading with Temporal Anti-Aliasing / Arm Community 블로그, 2017-07-31 / https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/temporal-anti-aliasing
- 종류: 블로그(벤더 공식)
- 확인 범위: 본문 전체(WebFetch)
- 핵심: TAA resolve 패스가 다른 후처리보다 대역폭이 무겁다고 말한다. depth, history, 현재 색을 읽고 네 번째 버퍼에 쓴다. 이웃 4개 AABB clamp와 5탭 variance clipping을 비교하고, tile 기반 GPU에서는 TAA가 MSAA보다 on-chip tile buffer를 덜 쓴다는 점을 강조한다.
- 비용 정보: Galaxy S7(Mali-T880 MP12) 720p에서 variance clipping resolve 약 2.4 ms(직렬 제출 캡처). 셰이더 명령어: 산술 29, load-store 1, texture 7.
- 우리 파이프라인과의 관계: resolve가 읽기(depth+history+현재)와 쓰기 1개로 구성되며 대역폭 중심 패스라는 정성적 근거. 모바일 tile GPU 수치라 RTX 3060 Ti(IMR 구조)와 직접 비교 불가. resolve 비용이 history 읽기 중심이라는 우리 관찰과 같은 방향.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T2-08 Epic Games, "Temporal Super Resolution FAQ", Unreal Engine documentation
- 서지: Epic Games(저자 표기 없음) / Temporal Super Resolution Frequently Asked Questions for Unreal Engine / UE 5.4 문서 / https://dev.epicgames.com/documentation/unreal-engine/temporal-super-resolution-frequently-asked-questions-for-unreal-engine
- 종류: 문서(공식)
- 확인 범위: 본문 전체(WebFetch 요약)
- 핵심: TSR history를 R11G11B10으로 저장해도 색 정밀도 문제가 크지 않고, 오래된 플랫폼에서 메모리 대역폭을 아낀다고 쓴다(`r.TemporalAA.R11G11B10History`, 기본 켜짐). UV 좌표는 16비트 셰이더 변형에서도 32비트 float로 계산한다. UE 5.4부터 history를 Texture2DArray로 둬 지속 프레임을 복사 없이 유지한다. tonemapper 패스는 TSR 뒤에 따로 돌고 sharpening만 선택 사양이다(두 패스 합침 여부는 문서에 없음).
- 비용 정보: history resurrection 평균 0.24 ms(동적 해상도 60% 고정 성능 리플레이, Fortnite, GPU와 출력 해상도 원문에 없음). 패스별 분해 없음.
- 우리 파이프라인과의 관계: history 형식 선택(R11G11B10 대 RGBA16F/RGBA8)이 history 읽기 대역폭에 닿는다는 근거. 우리 history는 sRGB RGBA8 계열로 이미 작다고 가정하면 더 줄일 여지는 적다(실제 포맷은 확인 필요). resolve 읽기 대역폭 쪽 아이디어이며 µs 수치는 없음.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T2-09 Jimenez 외, SMAA 참조 구현 `SMAA.hlsl` (iryoku/smaa)
- 서지: Jorge Jimenez, Jose I. Echevarria, Tiago Sousa, Diego Gutierrez / SMAA.hlsl 공개 소스 / https://raw.githubusercontent.com/iryoku/smaa/master/SMAA.hlsl (논문: SMAA, Computer Graphics Forum 2012)
- 종류: 소스
- 확인 범위: 소스 파일(SMAA.hlsl 전체, WebFetch 요약)
- 핵심: 주석 기준으로 SMAAResolvePS는 선택 패스이며 현재 색과 이전 색을 읽고(reprojection 시 velocity 추가 1번) alpha에 담긴 velocity 차이로 이전 프레임 비중을 낮춘다. 텍스처 읽기는 resolve가 2번(reprojection 없이) 또는 3번이다. NeighborhoodBlending이 reprojection 시 blend된 velocity를 alpha에 써서 다음 resolve가 쓰게 한다. 주석은 SMAASeparatePS(S2x용)를 기존 tone mapping 같은 패스 안에서 돌릴 수 있다고 적는다. 참조 구현은 neighborhood와 resolve를 합치지 않는다.
- 비용 정보: 원문에 없음. 텍스처 읽기 횟수만 있음.
- 우리 파이프라인과의 관계: ④의 resolve(31~41 µs)가 읽기 2~3회라는 구조의 원본이다. 여기서 resolve 읽기 중 이전 색은 reprojection 좌표라 비정렬 읽기, velocity는 정렬 읽기다. FR이 이미 이 둘을 neighborhood에 합친 형태. "다른 패스(tone mapping)에 합치는" 선례는 SMAASeparate 한 줄뿐.
- 이미 시험했는지: 예(FR이 이 합치기). velocity alpha 계산 제거는 인계 4절.
- 이전 조사: 있음(Jimenez 외 SMAA, 서지만. 이번에 소스를 읽음)

### T2-10 Bondarev and Niverty, "Advanced API Performance: Async Compute and Overlap", NVIDIA Technical Blog, 2021
- 서지: Vladimir Bondarev, Sriharsha Niverty / Advanced API Performance: Async Compute and Overlap / NVIDIA Technical Blog, 2021-10-22 / https://developer.nvidia.com/blog/advanced-api-performance-async-compute-and-overlap
- 종류: 블로그(벤더 공식, DX12/Vulkan)
- 확인 범위: 본문 전체(WebFetch 요약)
- 핵심: 같은 queue의 UAV barrier는 wait-for-idle(WFI)을 일으킨다고 명시한다. graphics, compute, copy 작업 종류가 바뀌는 subchannel 전환도 WFI 원인이며, draw/dispatch/copy를 번갈아 부르는 것도 마찬가지다. WFI는 queue의 모든 warp가 끝나기를 기다리므로 처리량 공백과 SM 점유율 저하를 만든다.
- 비용 정보: 원문에 µs 없음(WFI 비용은 수치 없음). 예시 처리량 퍼센트만 있음.
- 우리 파이프라인과의 관계: "빈 compute 패스 약 51 µs"와 "edge 패스 UAV 쓰기 +23~29 µs"의 구조적 이유를 설명할 가장 가까운 NVIDIA 공식 근거. 픽셀 패스 중간에 compute를 끼우거나 UAV를 쓰면 subchannel 전환이나 UAV barrier로 WFI가 생긴다는 설명이다. 단 이 글은 DX12/Vulkan 기준이며 DX11 드라이버가 같은 규칙으로 WFI를 넣는지는 원문에 없다.
- 이미 시험했는지: 일부 겹침(빈 compute 패스 51 µs, 기준 문서 3.14절)
- 이전 조사: 없음

### T2-11 Bavoil, "Optimizing Compute Shaders for L2 Locality using Thread-Group ID Swizzling", NVIDIA Technical Blog, 2020
- 서지: Louis Bavoil / Optimizing Compute Shaders for L2 Locality using Thread-Group ID Swizzling / NVIDIA Technical Blog, 2020-07-16 / https://developer.nvidia.com/blog/optimizing-compute-shaders-for-l2-locality-using-thread-group-id-swizzling
- 종류: 블로그(벤더 공식)
- 확인 범위: 본문 전체(WebFetch 요약)
- 핵심: thread group ID를 가로(또는 세로) 타일로 다시 매겨 연속 실행되는 그룹이 겹치는 메모리를 읽게 한다. 효과 조건은 VRAM이 가장 바쁜 유닛이고, L2 적중률이 80%보다 한참 낮으며, 이웃 그룹의 texture 읽기 범위가 많이 겹칠 때다. 넓은 커널의 convolution(denoiser)에 해당한다.
- 비용 정보: RTX 2080, 1440p, Battlefield V DXR의 전체 화면 denoise compute 패스 47% 단축(N=16 가로 타일). L2 읽기 적중률 63%→86%, VRAM 처리량 0.54배. ms 값은 원문에 없음. L1과 texture cache는 다루지 않음.
- 우리 파이프라인과의 관계: 우리 resolve와 neighborhood는 pixel shader이고 읽기 범위가 3x3~5탭으로 좁아 조건에 안 맞을 가능성이 크다. VRAM 병목인지 확인하는 판정 기준(L2 적중률 80%, 최대 처리량 유닛)은 우리 history 읽기가 DRAM 때문인지 캐시 때문인지 가릴 때 쓸 수 있다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T2-12 Jimenez, Echevarria, Sousa, Gutierrez, "SMAA: Enhanced Subpixel Morphological Antialiasing", Eurographics 2012 (CGF 31(2))
- 서지: Jorge Jimenez, Jose I. Echevarria, Tiago Sousa, Diego Gutierrez / SMAA: Enhanced Subpixel Morphological Antialiasing / Computer Graphics Forum 31(2), Eurographics 2012 / https://graphics.unizar.es/papers/SMAA-Enhanced-Subpixel-Morphological-Antialiasing.pdf
- 종류: 논문
- 확인 범위: 본문 전체(PDF를 내려받아 텍스트만 추출해 읽음, 그림은 못 봄. 4.4절 temporal reprojection, 5절 결과 확인)
- 핵심: T2x는 SMAA1x 위에 temporal supersampling을 더한 모드다. 이전 프레임을 reprojection해 읽고, 현재와 이전 velocity 차이로 비중을 낮춘다(상수 K=30). velocity 맵은 aliasing되어 있어 SMAA가 블렌딩한 화소에는 velocity가 퍼지지 않으므로, velocity 크기를 색 buffer의 알파 채널에 거칠게 저장해 SMAA가 "공짜로" 같이 처리하게 한다.
- 비용 정보: NVIDIA GTX 470, 1080p 평균. SMAA 1x 1.02 ms, T2x 1.32 ms, S2x 2.04 ms, 4x 2.34 ms. 즉 T2x의 temporal 몫은 약 0.30 ms이고 패스별 분해는 본문에 없음(보충 자료 표 1에 있다고 함, 열지 못함).
- 우리 파이프라인과의 관계: ④의 원형. velocity를 alpha 채널에 실어 neighborhood 패스가 다룬다는 설계가 "별도 패스 없이 velocity 전파"의 원형이다(우리 FR과 19번이 비슷한 방향). 원문의 alpha 경유 velocity 전파가 neighborhood 패스 읽기 증가 없이 되는지는 우리 구현에서 이미 velocity alpha 계산으로 +6.6~7.9 µs로 측정됨(인계 4절).
- 이미 시험했는지: 일부 겹침(velocity alpha 제거)
- 이전 조사: 있음(SMAA CGF 2012, 서지만. 이번에 본문을 읽음)

### T2-13 Hodes, "Temporal Upscaling: Past, Present, and Future", AMD, GDC 2023
- 서지: Stephan Hodes / Temporal Upscaling: Past, Present, and Future / GDC 2023(2023-03), AMD / https://gpuopen.com/gdc-presentations/2023/GDC-2023-Temporal-Upscaling.pdf
- 종류: 발표
- 확인 범위: 슬라이드 전체(PDF 텍스트만 추출, 그림과 수식 일부 누락)
- 핵심: FSR 2.2는 SPD(luminance 피라미드), previous depth 재구성, depth clip, lock, accumulate, reactive mask 생성, RCAS 순서의 compute 패스들로 나뉜다. depth clip 패스가 color 준비(exposure 적용, RGB→YCoCg 변환, disocclusion mask를 알파에 저장, reactive mask dilate)를 같이 한다. 즉 부수 작업을 이미 도는 패스 안에 얹는 구조다. depth clip은 4번의 bilinear 읽기로 이전 depth를 비교한다. 이동 벡터는 3×3 이웃 중 가장 가까운 화소 것을 쓴다. Lanczos는 ALU가 무거우나 LUT로 바꿀 수 있고, 읽기 대역폭 병목인지 ALU 병목인지에 따라 선택하라고 한다.
- 비용 정보: 원문(슬라이드 텍스트)에 ms 수치 없음.
- 우리 파이프라인과의 관계: temporal 처리 비용의 큰 몫이 여러 패스로 갈라진 구조(velocity/depth 준비)를 이미 다른 패스에 합치는 방식을 쓰는 선례. 우리의 "velocity를 edge 패스에서 계산(19번)"과 같은 발상이다. 단, 얹히는 쪽이 compute 패스이고 우리는 pixel 패스라서 UAV 쓰기 비용 문제는 따로 있다.
- 이미 시험했는지: 일부 겹침(19번)
- 이전 조사: 없음

### T2-14 Kramer, "RDNA 3: Beyond the Current Gen", AMD, Reboot Develop Blue 2023
- 서지: Lou Kramer / RDNA 3: Beyond the Current Gen / Reboot Develop Blue, 2023-04, AMD / https://gpuopen.com/presentations/2023/RDNA3_Beyond-the-current-gen-v4.pdf
- 종류: 발표
- 확인 범위: 슬라이드 전체(PDF 텍스트만 추출, 그림 누락)
- 핵심: UAV 대상에도 shader write compression(DCC)이 RDNA 1부터 있고, 압축 오버헤드와 대역폭 절감의 trade-off라고 한다. 표면은 2D 256바이트 블록으로 압축되며 wave 하나의 store가 블록 전체를 덮어써야 한다. 일부만 덮는(partial) 쓰기는 압축 오버헤드를 크게 늘리고, 4바이트/화소 표면은 8×8 블록이라 wave32나 16×16 그룹은 블록을 완전히 덮지 못한다. 최선은 wave64와 8×8 그룹이고, 모든 채널을 쓰고 부분 쓰기를 피하라고 한다. 더 일반적으로 작은 작업을 직렬화하는 barrier를 줄이고 작업을 모아서 제출하라고 한다.
- 비용 정보: 원문에 µs/ms 수치 없음(GPU 사양 표만 있음).
- 우리 파이프라인과의 관계: edge 패스에서 UAV로 near mask를 쓰고 `discard`되는 화소가 있을 때 +23~29 µs가 난 것과 "부분 쓰기가 압축 오버헤드를 키운다"는 설명이 같은 방향이다. 다만 AMD 하드웨어 설명이고 RTX 3060 Ti에서 같은 메커니즘이라는 근거는 이 자료에 없다.
- 이미 시험했는지: 일부 겹침(edge-pass UAV mask 964238f)
- 이전 조사: 없음

### T2-15 Giesen, "A trip through the Graphics Pipeline 2011, part 9", The ryg blog
- 서지: Fabian Giesen(블로그 소유자, 본문에 byline 없음) / A trip through the Graphics Pipeline 2011, part 9 / The ryg blog, 2011-07-12 / https://fgiesen.wordpress.com/2011/07/12/a-trip-through-the-graphics-pipeline-2011-part-9/
- 종류: 블로그
- 확인 범위: 본문 전체(WebFetch 요약). 같은 시리즈 part 8(2011-07-10)도 열어 UAV 관련 문장만 확인함.
- 핵심: ROP의 blend와 late-Z는 read-modify-write라 대역폭을 많이 쓰고 API 순서를 지켜야 한다. 색 압축은 MSAA 표본이 전부 같은 화소를 한 색으로 저장하는 플래그 방식이고, 쓰기 시점에 감지하며 태그는 on-chip SRAM에 둔다. 경계처럼 표본이 다른 곳과, 한 블록에서 clear가 아닌 화소가 한 번이라도 쓰이면 clear 플래그가 사라진다. blend가 꺼져 있으면 기존 render target 읽기를 건너뛸 수 있다. part 8에서는 pixel shader가 UAV에도 쓸 수 있으나 암묵적 순서 보장이 없고, 출력 depth 쓰기는 early-Z, hierarchical Z, Z 압축을 끈다고 한다.
- 비용 정보: 원문에 µs 없음(2011년 일반 설명).
- 우리 파이프라인과의 관계: render target 두 개(MRT)를 blend 없이 쓰는 FR은 ROP의 읽기-수정-쓰기를 거치지 않는 쪽이라는 정성적 근거. 반대로 UAV 쓰기는 ROP 경로가 아니라는 점과 `discard`를 섞은 edge 패스의 비용 증가(+23~29 µs)의 직접 설명은 이 글에 없다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T2-16 Giesen, "A trip through the Graphics Pipeline 2011, part 4", The ryg blog
- 서지: Fabian Giesen / A trip through the Graphics Pipeline 2011, part 4 / The ryg blog, 2011-07-04 / https://fgiesen.wordpress.com/2011/07/04/a-trip-through-the-graphics-pipeline-2011-part-4/
- 종류: 블로그
- 확인 범위: 본문 전체(WebFetch 요약)
- 핵심: texture sampler 파이프라인은 지연이 400~800 cycle이라 throughput 중심으로 만들어지고, L1 texture cache는 샘플러당 약 4~8 KB로 작다. bilinear는 texel 4개 읽기를 4채널 동시 곱셈-누적으로 처리하고, 캐시가 있으면 bilinear 하나에 메모리 접근이 약 4번에서 약 1.25번으로 줄어든다고 경험적으로 말한다. 압축 texture는 캐시 채움 때 풀리고, sRGB texel은 16비트 선형으로 풀려 캐시 점유가 늘 수 있다고 한다.
- 비용 정보: 원문에 µs 없음. 요청 payload 약 3.3 GB/s(720p, 30 fps, 프레임당 약 1,100만 샘플, 저자의 거친 하한 추정).
- 우리 파이프라인과의 관계: history를 reprojection 좌표로 읽는 것은 정렬되지 않은 bilinear 읽기이고, 정지 구간(velocity 0)에서는 정수 좌표라 캐시 적중이 좋아진다는 추론 근거가 된다. Gather 한 번이 별도 Sample 4번보다 비싸졌다는 우리 측정(+6.5~7.5 µs)을 직접 설명하지는 않는다(gather 비용은 원문에 없음). 2011년 설명이라 현행 NVIDIA 구조와 다를 수 있다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T2-17 Nehab, Sander, Lawrence, Tatarchuk, Isidoro, "Accelerating Real-Time Shading with Reverse Reprojection Caching", Graphics Hardware 2007
- 서지: Diego Nehab, Pedro V. Sander, Jason Lawrence, Natalya Tatarchuk, John R. Isidoro / Accelerating Real-Time Shading with Reverse Reprojection Caching / SIGGRAPH/Eurographics Workshop on Graphics Hardware 2007, pp. 25-36 / DOI 10.2312/EGGH/EGGH07/025-036 / https://gfx.cs.princeton.edu/pubs/Nehab_2007_ARS/NehEtAl07.pdf
- 종류: 논문
- 확인 범위: 본문 전체(PDF를 내려받아 텍스트만 추출해 읽음, 그림과 표 누락). 3.4절(제어 흐름)과 3.5절(오버헤드)을 자세히 읽음.
- 핵심: history 적중 여부를 색이 아니라 viewport 크기 off-screen buffer에 저장한 깊이를 재투영 위치에서 한 번 읽어 판정한다(깊이 비교로 적중/실패). 적중이면 저장된 값을 쓰고 실패면 처음부터 계산한다. 적중 경로와 실패 경로를 한 셰이더에서 분기하면 GPU가 블록 단위로 lock-step 실행하므로 블록 안에 실패 화소가 하나만 있어도 블록 전체가 비싼 쪽 시간을 쓴다. 대안으로 첫 패스에서 적중 화소만 처리하고 실패 화소는 깊이를 밀어 early-Z를 준비한 뒤, 두 번째 패스에서 early-Z가 실패 화소만 실행시키는 2패스 방식을 쓴다. 이 방식은 첫 패스의 early-Z가 막히는 단점이 있으나 적중 셰이더가 싸서 손해가 크지 않다고 한다.
- 비용 정보: 매 프레임 추가 비용은 나눗셈 1번과 텍스처 읽기 2번(저장 깊이, 값). 한 장면에서 35 fps 대 60/67 fps(약 100% 향상)라는 결과가 있으나 GPU와 해상도는 추출한 텍스트에서 확인하지 못함. 출력은 최대 8개 render target 동시 쓰기를 쓸 수 있다고 언급.
- 우리 파이프라인과의 관계: 핵심 질문과 직접 관련. "history 색을 읽지 않고, 저장된 깊이 한 개를 읽어 이 화소가 재사용 가능한지 판정"하는 방식의 원형이다. 우리 판정이 history 색 읽기를 요구해서 느린 점(ERSP)에 대해, 깊이 같은 더 싼 보조 buffer로 판정을 분리하는 방향의 근거다. 또 lock-step 블록 비용 설명은 ERSP에서 선택 화소가 화면에 흩어져 있을 때 건너뛰기 이득이 작은 이유와 같은 방향이다. 단 2007년 GPU 구조 기준이고 TAA가 아니라 shading cache다.
- 이미 시험했는지: 아니오(깊이 기반 선판정은 없음. 인계 6절의 ER3, ERD 등과 다름)
- 이전 조사: 없음

### T2-18 Microsoft, "gather4 (sm5 - asm)", Direct3D 11 HLSL 문서
- 서지: Microsoft Learn / gather4 (sm5 - asm) / Win32 apps 문서(2021-03-09 갱신) / https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/gather4--sm5---asm-
- 종류: 문서(API 명세)
- 확인 범위: 본문 전체
- 핵심: gather4는 bilinear에 쓰일 texel 4개를 한 레지스터에 담아 주되, 소스 texture의 채널은 r/g/b/a 중 하나만 선택된다(sampler의 select_component). 일반 bilinear가 가중치 0인 texel 읽기를 생략하는 최적화는 gather4에서는 쓸 수 없고 항상 4개를 모두 읽는다고 명시한다.
- 비용 정보: 원문에 없음.
- 우리 파이프라인과의 관계: 4채널 색을 같은 texel 네 개에서 모두 읽으려면 gather4가 채널당 한 번씩, 최대 3~4번(RGB면 3번) 필요하다는 구조다. "Gather로 같은 texel을 읽으면 +6.5~7.5 µs 느렸다"는 우리 측정의 설명 후보로 쓸 수 있다(Sample 4번 대비 이득 없음). 이 해석은 명세에서 추론한 것이며 명세 자체가 비용을 말하지는 않는다. 또 NVIDIA 문서(T2-01)가 말한 Gather 이득은 단일 채널 가정이다.
- 이미 시험했는지: 일부 겹침(Gather G, c333459)
- 이전 조사: 없음

### T2-19 AMD, FidelityFX FSR2 셰이더 `ffx_fsr2_reproject.h`, `ffx_fsr2_accumulate.h`
- 서지: AMD GPUOpen / FidelityFX-FSR2 공개 소스, src/ffx-fsr2-api/shaders/ffx_fsr2_reproject.h 및 ffx_fsr2_accumulate.h / https://raw.githubusercontent.com/GPUOpen-Effects/FidelityFX-FSR2/master/src/ffx-fsr2-api/shaders/ffx_fsr2_accumulate.h
- 종류: 소스
- 확인 범위: 소스 파일 두 개(WebFetch 요약. 샘플러와 helper 구현 헤더는 열지 못함)
- 핵심: accumulate 패스 하나가 입력 업샘플, history 재투영, lock 상태 갱신, 색 보정을 하고 history 색+반응도, lock 상태, luma history, 새 lock, (선택) 최종 출력을 한 번에 UAV 여러 개에 쓴다. 비싼 읽기는 조건부로 건너뛴다: 새 화소와 reset 프레임에서는 history 재투영을 생략하고, luma history는 depth clip, accumulation mask, 밝기 차가 낮을 때만 샘플하며, history가 clipping box 밖일 때만 RectifyHistory를 돈다. lock 상태는 기본 경로에서 bicubic 대신 bilinear로 읽는다. history 색은 FP32 4채널(rgb=YCoCg, w=반응도, 부호로 "지난 프레임에 움직였음" 표시)이며 half precision 샘플러 변형이 선택적으로 있다.
- 비용 정보: 원문에 없음(탭 수와 그룹 크기는 열지 못한 파일에 정의됨).
- 우리 파이프라인과의 관계: "출력 + 다음 history를 한 패스에서 여러 target에 동시에 쓰기"의 선례(FR의 render target 2개와 같은 구조). 판정에 필요한 값(depth clip, reactive mask)은 이전 패스가 만든 저해상도/단채널 buffer에서 읽고, 값비싼 history 색 읽기는 그 판정 뒤에 조건부로 한다는 순서가 핵심 질문(history를 읽지 않고 판정)에 대한 실제 구현 예다. 단 FSR2는 jitter를 항상 쓰는 upscaler이고 건너뛴 화소도 이미 정렬된 입력이 있어서, "jitter를 켠 채 건너뛰면 흔들림" 문제는 별개다.
- 이미 시험했는지: 아니오(depth clip류 선판정 buffer는 없음)
- 이전 조사: 없음(FSR2 문서와 달리 소스를 읽음)

### T2-20 NVIDIA, "NVIDIA Ampere GA102 GPU Architecture" 백서 v2.0
- 서지: NVIDIA / NVIDIA Ampere GA102 GPU Architecture (Second-Generation RTX), V2.0 / https://www.nvidia.com/content/PDF/nvidia-ampere-ga-102-gpu-architecture-whitepaper-v2.pdf
- 종류: 문서(벤더 백서)
- 확인 범위: 일부(PDF 텍스트 추출. 아키텍처 개요, L2, ROP, SM의 L1/shared 절 확인. 그림은 못 봄)
- 핵심: GA10x부터 ROP가 memory controller와 L2에서 떨어져 GPC 안으로 들어오고 GPC당 16 ROP(파티션 2개)다. 그래픽 작업용 SM의 L1 data/texture cache는 Turing의 32 KB에서 64 KB로 늘었고(shared memory 48 KB, 그래픽 파이프라인 예약 16 KB), L2는 32비트 memory controller당 512 KB다(GA102 전체 6,144 KB).
- 비용 정보: 원문에 패스별 µs 없음. RTX 3060 Ti는 GA104이고 이 문서는 GA102 기준이라 L2 총량 등은 그대로 쓸 수 없다(GA104 값은 이 문서에 없음).
- 우리 파이프라인과의 관계: 1080p RGBA8 한 장은 약 8.3 MB라 L2에 다 들어가지 않으므로 history 읽기는 DRAM에 닿는 구조라는 추정 근거(L2 용량은 GA104 사양으로 따로 확인 필요). ROP가 L2와 분리된 구조라 pixel shader RT 쓰기와 UAV 쓰기가 서로 다른 경로를 쓴다는 설명의 배경이지만, UAV가 ROP를 우회한다는 직접 문장은 백서에 없다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T2-21 Unity Technologies, HDRP `TemporalAntiAliasing.shader`
- 서지: Unity Technologies / Packages/com.unity.render-pipelines.high-definition/Runtime/PostProcessing/Shaders/TemporalAntiAliasing.shader (Unity-Technologies/Graphics master) / https://raw.githubusercontent.com/Unity-Technologies/Graphics/master/Packages/com.unity.render-pipelines.high-definition/Runtime/PostProcessing/Shaders/TemporalAntiAliasing.shader
- 종류: 소스
- 확인 범위: 소스 파일(셰이더 파일 하나, WebFetch 요약. 포함된 .hlsl 구현은 열지 못함)
- 핵심: 이 TAA는 pixel shader 하나가 resolve 색을 SV_Target0에 쓰고 다음 history는 UAV(`_OutputHistoryTexture`)로 따로 쓴다(MRT가 아님). 속도 history도 UAV로 쓴다. 품질 등급에 따라 history를 bilinear(LOW, POST_DOF)로 읽거나 5탭 bicubic(MEDIUM, HIGH, TAAU)으로 읽고, 이웃 색은 Fetch4(gather)로 모은다. TAA 제외 화소는 stencil test로 건너뛰고 별도 passthrough 패스가 jitter를 제거한 색을 낸다. TAA는 다른 패스와 합쳐지지 않으며 history 복사도 별도 패스다.
- 비용 정보: 원문에 없음.
- 우리 파이프라인과의 관계: 상용 엔진이 "pixel shader + RT 하나 + history는 UAV" 구조를 쓰고, 저사양 등급에서 history 읽기를 bilinear 1탭으로 낮추며, 제외 화소를 stencil로 걸러낸다는 점이 확인된다. 우리 edge 패스 UAV 쓰기가 +23~29 µs였던 것과 달리 전체 화면 resolve 패스에서는 UAV 쓰기를 문제 삼지 않는 설계이므로, UAV 비용이 "패스 구조(discard 포함, 화소 일부만 쓰기)"에서 나온 것인지 구분할 근거가 된다. 해당 비용은 이 소스에 없다.
- 이미 시험했는지: 일부 겹침(stencil 선택 경로, UAV 쓰기 N)
- 이전 조사: 없음

### T2-22 AMD, FidelityFX Super Resolution 2 문서(2.3.4)의 성능 표
- 서지: AMD GPUOpen / AMD FidelityFX Super Resolution 2.3.4 (technique docs, 버전 이력 2025-08-20) / https://gpuopen.com/manuals/fsr_sdk/techniques/super-resolution-temporal/
- 종류: 문서(벤더 공식)
- 확인 범위: 일부(성능 표, 리소스 형식, 메모리 표. 패스별 상세는 문서에 없음)
- 핵심: 업스케일 전체(여러 compute 패스 합) 비용을 GPU와 모드별로 표로 준다. 내부적으로 동작 벡터에 16비트를 쓴다고 쓰고, 입력 mask는 R8_UNORM이다. 패스별 비용, 탭 수, 대역폭 수치는 없다.
- 비용 정보: DX12, 합계 ms. 1080p Quality(1.5x): RX 7900 XTX 0.2, RX 6800 XT 0.3, RX 590 1.3. 1080p Performance(2x): 0.2 / 0.3 / 1.1. 1440p Quality: 0.3 / 0.5 / 2.3. 4K Quality: 0.7 / 1.2 / 5.4. 작업 메모리(RX 9070XT, 1080p): Quality 113 MB.
- 우리 파이프라인과의 관계: 여러 패스로 갈라진 temporal 업스케일러 전체가 1080p에서 RX 6800 XT 기준 0.3 ms 정도라는 규모 참고. 우리 ④의 temporal 63.5 µs는 같은 자릿수 아래이지만 upscaler는 입력 해상도 변환을 포함하므로 직접 비교는 안 된다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T2-23 Pettineo, "Rendering the Alternate History of The Order: 1886", SIGGRAPH 2015 Advances in Real-Time Rendering
- 서지: Matt Pettineo (Ready At Dawn) / Rendering the Alternate History of The Order: 1886 / SIGGRAPH 2015 Advances in Real-Time Rendering in Games / https://advances.realtimerendering.com/s2015/rad_siggraph_advances_2015.pptx
- 종류: 발표
- 확인 범위: 슬라이드 전체와 발표자 노트(PPTX의 텍스트를 추출해 읽음, 그림 누락)
- 핵심: temporal AA를 MSAA resolve와 같은 compute shader에 합쳤다. resolve가 이미 이웃을 방문하므로 neighborhood min/max를 같은 단계에서 계산해 따로 읽지 않았다. 필터링되지 않은 subsample로 min/max를 구해 bilinear 표본보다 품질이 좋았다고 한다. 지터는 쓰지 않았고(카메라가 항상 움직여서, 지터는 카메라가 완전히 정지했을 때만 도움이 된다는 이유), 속도 buffer로 이전 프레임을 재투영해 지수 이동평균으로 누적했다.
- 비용 정보: PS4 GPU 시간표(해상도는 추출한 텍스트에 없음). resolve 단계 시간(ms): 색 fragment 2/coverage 2에서 custom resolve temporal 끔 0.41 → 켬 0.78, 2/4에서 0.61 → 1.02, 4/4에서 0.63 → 1.03. 즉 temporal을 합쳐 켰을 때 resolve가 +0.37~0.41 ms 늘었다(HW resolve 0.50~0.56 ms와 별도). 출하한 구성의 AA 총비용은 약 2.5 ms.
- 우리 파이프라인과의 관계: resolve를 다른 이미 도는 패스(여기서는 MSAA resolve)에 합쳐 neighborhood 읽기를 공유하는 설계의 선례다(FR이 하는 일과 같은 구조). 합친 뒤에도 temporal 몫이 약 0.4 ms 남았다는 점은 합치기가 history 읽기와 재투영 비용을 없애지 못한다는 참고. 우리 jitter 문제는 해당 없음(지터를 쓰지 않음).
- 이미 시험했는지: 일부 겹침(FR)
- 이전 조사: 없음

### T2-24 Drobot, "Hybrid Reconstruction Anti-Aliasing" 발표 노트, SIGGRAPH 2014 Advances in Real-Time Rendering
- 서지: Michal Drobot (Ubisoft Montreal) / Hybrid Reconstruction Anti-Aliasing (발표 노트판 PDF) / SIGGRAPH 2014 Advances in Real-Time Rendering in Games / https://advances.realtimerendering.com/s2014/drobot/HRAA_notes_final.pdf
- 종류: 발표
- 확인 범위: 일부(PDF에서 노트 텍스트만 추출. 슬라이드 그림과 수식, 성능 표는 못 봄. 49~75번 슬라이드 부근 노트를 읽음)
- 핵심: 지수 history buffer는 stabilization에 편하지만 history에서 표본 하나를 빼지 못해 유한 패턴이 수렴하지 않는다고 한다. 대안으로 서로 다른 두 프레임만 supersampling에 쓰고 "Motion Flow" 제약(가림 해제 정확성)과 "Color Flow" 제약(색 신선도, 정지 위치에서 흔들림 없음)을 둔다. 유사도 검사는 SAD 같은 이웃 유사도 지표를 쓰고, AMD GCN은 packed 8비트 SAD 명령을 하드웨어로 지원한다고 적는다. history 재샘플링은 bilinear가 안정적이지만 과하게 번지고(상대 속도가 0.5 texel/프레임이면 최대로 번짐), 보정 방식 중 일부는 메모리 접근 수와 대역폭을 줄인다고 쓴다.
- 비용 정보: 원문(추출한 노트)에 ms 수치 없음.
- 우리 파이프라인과의 관계: 새 프레임과 이전 프레임의 유사도를 SAD로 비교하는 방식(Color Flow 제약)이라 판정에 history 읽기가 필요하므로 핵심 질문의 해법은 아니다. 두 프레임만 쓰고 정지 위치에서 노이즈가 남지 않게 하는 구조는 우리 T2x의 같은 위상 색 비교와 닮았다. packed 8비트 SAD 하드웨어 명령은 AMD 전용이라 RTX 3060 Ti에는 해당 없음.
- 이미 시험했는지: 일부 겹침(같은 위상 색 비교 ERSP)
- 이전 조사: 없음

### T2-25 Karis, "High Quality Temporal Supersampling", SIGGRAPH 2014 Advances in Real-Time Rendering
- 서지: Brian Karis (Epic Games) / High Quality Temporal Supersampling / SIGGRAPH 2014 Advances in Real-Time Rendering in Games / https://advances.realtimerendering.com/s2014/epic/TemporalAA.pptx
- 종류: 발표
- 확인 범위: 슬라이드 전체와 발표자 노트(PPTX 텍스트 추출, 그림 누락)
- 핵심: 이 발표의 대역폭·융합 관련 내용은 세 가지다. (1) 후처리 앞에서 입력을 tone map한 뒤 누적하고 출력을 역 tone map해, 후처리에 안티에일리어싱된 입력을 준다. (2) tone mapping 대신 휘도로 가중치를 매기고, 가중치를 저장하지 않고 다시 유도해 GPR을 아낀다. (3) 불꽃 같은 작은 투명 입자의 "Responsive AA" 재질은 stencil을 켜서 TAA 패스가 stencil을 검사하고 history 반영을 최소로 하게 한다. 모든 화소가 같은 jitter를 공유하므로 필터 가중치는 CPU에서 계산해 uniform으로 넘긴다.
- 비용 정보: 원문에 ms 수치 없음("높은 성능", NVIDIA K1 태블릿에서도 충분히 빠르다는 정성 서술).
- 우리 파이프라인과의 관계: stencil로 화소별 TAA 경로를 나누는 선례(우리 선택 경로의 stencil과 같은 계열). 발표 노트는 TAA 뒤에서 쓰는 색 이외의 값(depth 등)은 jitter 때문에 흔들린다고 경고하는데, jitter를 켠 채 건너뛴 화소가 흔들리는 우리 문제와 같은 종류의 제약이다. history 읽기 비용 자체는 다루지 않는다.
- 이미 시험했는지: 일부 겹침(stencil 선택 경로)
- 이전 조사: 있음(Karis 2014, 서지. 이번에 본문을 읽음)

### T2-26 Sousa, "Graphics Gems from CryENGINE 3", SIGGRAPH 2013 Advances in Real-Time Rendering
- 서지: Tiago Sousa (Crytek) / Graphics Gems from CryENGINE 3 / SIGGRAPH 2013 Advances in Real-Time Rendering in Games / https://advances.realtimerendering.com/s2013/Sousa_Graphics_Gems_CryENGINE3.pptx
- 종류: 발표
- 확인 범위: 슬라이드 전체와 발표자 노트(PPTX 텍스트 추출, 그림 누락)
- 핵심: SMAA 1TX는 현재 색, 재투영된 누적 색, 현재 프레임 이웃 4개(네 모서리)만 읽어 min/max로 누적 색을 clamp하는 구조이고, 슬라이드가 "겨우 텍스처 읽기 4번 추가와 약간의 ALU"로 요약한다. render target 쓰기 비용은 NVIDIA와 AMD(GCN)에서 RT 개수만큼 더해진다(Export Cost = Cost(RT0)+Cost(RT1)+…)고 적고, GCN에서 fat format의 bilinear 샘플링은 half rate이므로 R11G11B10F를 권한다. 다른 후처리와 비용을 합치는 예로 DOF의 첫 downscale을 bloom용 HDR downscale에 합치고 near/far HDR 입력을 R11G11B10F로 한 패스에서 만든다.
- 비용 정보: AMD HD 7970, 1080p. DOF 분리 필터 1회차 0.426 ms + 2회차 0.094 ms = 0.52 ms, motion blur 분리 필터 0.236 ms ×2 = 0.472 ms. TAA 자체 ms는 원문에 없음.
- 우리 파이프라인과의 관계: (1) 이웃 읽기를 4개로 줄이는 설계의 선례로, 우리 neighborhood 판정에서 3×3 대신 4~5탭으로 줄이는 근거가 된다. (2) render target 둘 이상을 쓸 때 쓰기 비용이 RT 수만큼 더해진다는 서술은 FR의 render target 2개 쓰기 비용의 성격을 설명한다(FR은 neighborhood +18.8~19.6 µs, 이 중 쓰기 몫은 분리 측정되지 않음). (3) history 형식을 R11G11B10F처럼 작게 하라는 권고(TSR FAQ와 같은 방향).
- 이미 시험했는지: 아니오(이웃 4탭 clamp, history 형식 축소는 시험 안 함)
- 이전 조사: 없음

---

## 이 주제의 후보 아이디어

문헌에서 jitter를 켠 채 history를 읽지 않고 "resolve가 필요 없다"를 판정하는 방법은 찾지 못했다. 가장 가까운 것은 깊이 하나로 재사용 여부를 판정하는 Nehab(T2-17)과 판정용 R8 mask를 먼저 읽고 history 읽기를 조건부로 하는 FSR2(T2-19)이며, 둘 다 jitter를 켠 채 건너뛴 화소가 흔들리는 문제는 다루지 않는다. 아래는 패스 융합과 읽기·쓰기 비용 쪽에서 우리 측정과 이어지는 후보다. µs는 모두 우리 측정(화면 전체 texel 읽기 약 2.5 µs 등)에서 뺀 추정이다.

1. **경계 판정 읽기를 단채널로 묶어 Gather 1번으로**
   - 바뀌는 비용 요소: ERSP의 경계 선택 비용(현재와 이전 raw edge 3곳씩, 읽기 6번 ≈ 15 µs 추정). 이동과 정지 모두.
   - 방향과 근거: gather4는 채널 하나의 texel 4개만 돌려주므로(T2-18) 2채널(RG8) 텍스처는 위치당 gather가 2번 필요하고, 기존 Gather 시험(G, +6.5~7.5 µs)이 느렸던 이유가 이것일 수 있다. NVIDIA는 단일 채널 Gather가 연속 Sample보다 지연을 거의 4배 줄인다고 하고(T2-01), AMD도 Gather4가 주소 계산과 텍스처 유닛 트래픽을 줄인다고 한다(T2-04). CMAA2는 edge를 4비트/화소로 묶어 둔다(T2-06). edge를 R8 하나에 비트로 묶으면 위치당 Gather가 1번이 되어 읽기 6번이 2번이 될 수 있다. 이득이 있다면 상한은 읽기 4번 × 2.5 µs ≈ 10 µs 안팎이고, weight 패스의 edge 해독 비용이 더해진다. 해독이 weight 패스 비용을 늘리면 상쇄된다.
   - ④ 품질 위험: 없음(같은 판정, 출력 동일해야 함). 단 SMAA edge 텍스처 형식이 바뀌어 weight 패스 수정이 필요하다.
   - 시험 방법: G가 읽은 텍스처의 채널 수를 먼저 확인한다. 2채널이면 edge 패스 출력만 R8 비트 패킹으로 바꾸고 ERSP 선택부만 Gather로 바꿔 O-ERSP와 비교한다. 6절의 G("같은 texel Gather")와 대상 텍스처가 다르면 6절과 겹치지 않는다. 6절의 N과도 다르다(UAV 마스크 아님).
   - 근거 출처: T2-18, T2-01, T2-04, T2-06.

2. **정지 프레임에서 history를 Load(점 읽기)로**
   - 바뀌는 비용 요소: resolve 또는 FR neighborhood의 history 읽기. 정지 구간만(카메라 행렬이 같으면 CPU가 이미 안다).
   - 방향과 근거: 정지 프레임은 재투영 좌표가 화소 중심이므로 bilinear 보간이 필요 없다. NVIDIA는 native 해상도로 읽는 텍스처에서 점 필터가 TEX 유닛 빠른 경로를 타 최대 2배라고 한다(T2-01). 같은 texel이므로 출력은 그대로여야 한다(고정 소수점 가중치 반올림 차이는 확인 필요). 이득 크기는 읽기 1번 비용(약 2.5 µs) 이하로 추정하며, 정지 구간 FR(15.4 µs)과 ERSP(38.8 µs)에 적용할 수 있다.
   - ④ 품질 위험: 거의 없음(같은 texel). 반올림 차이가 있으면 최대 1/255.
   - 시험 방법: 정지 프레임 전용 셰이더 변형에서 history `Sample`을 `Load`로 바꾸고 FR 정지 시간을 비교한다. 7절의 "정지 프레임만 다른 처리" 조합 중 가장 값싼 것이다.
   - 근거 출처: T2-01, T2-16.

3. **판정용 단채널 보조 buffer(R8)를 따로 두고 history 읽기를 조건부로**
   - 바뀌는 비용 요소: 선택 화소가 아닌 화소의 history 읽기. 이동·정지 모두.
   - 방향과 근거: 재투영 위치의 깊이 하나만 읽어 history 재사용 여부를 판정하는 Nehab 방식(T2-17), 판정용 R8 mask를 앞 패스에서 만들고 비싼 history 색 읽기는 그 뒤 조건부로 하는 FSR2 accumulate(T2-19, T2-13)와 같은 구조다. 우리 경우 이전 프레임의 "정지, 평탄" 판정을 neighborhood 패스가 R8 render target으로 함께 쓰고 다음 프레임이 먼저 읽는다. 그러나 우리 측정으로는 history 색 한 번 읽기가 약 2.5 µs이고 R8 쓰기(MRT 추가, T2-26)와 R8 읽기가 새로 들어가므로, 순이득은 많아야 몇 µs로 추정되고 ERSP와 FR의 격차(이동 16~19, 정지 23 µs)를 메우지 못할 가능성이 크다. 또 건너뛴 화소는 jitter된 현재 색을 그대로 내므로 평탄하지 않은 화소는 흔들린다(인계 문서의 핵심 문제는 그대로 남는다).
   - ④ 품질 위험: 판정이 한 프레임 늦다. 새로 생긴 세부가 한 프레임 동안 history 없이 나온다.
   - 시험 방법: 실제 구현 전에 정지 구간에서 "판정 buffer 읽기만" 추가한 최소 변형으로 비용 상한부터 잰다.
   - 근거 출처: T2-17, T2-19, T2-13, T2-26.

4. **edge 패스 마스크 쓰기를 UAV 대신 render target으로, 전 채널 쓰기로**
   - 바뀌는 비용 요소: 6절의 N(edge 패스 UAV 마스크 +23~29 µs)이 늘린 edge 패스 시간.
   - 방향과 근거: UAV로 부분 쓰기를 하면 압축 오버헤드가 커진다는 AMD 설명(T2-03, T2-14)과 UAV 쓰기가 Early-Z를 끌 수 있다는 NVIDIA 설명(T2-01)이 있다. 반대로 Unity HDRP는 전체 화면 pixel shader에서 UAV로 history를 쓴다(T2-21). 마스크를 render target 하나로 쓰되 `discard` 없이 모든 화소를 쓰면 쓰기 경로가 달라진다. 단 N의 절감분이 9~11 µs였으므로, 쓰기 증가를 14 µs 아래로 낮춰야 이득이 난다. 근거가 다른 GPU 설명이어서 확신은 낮다.
   - ④ 품질 위험: 없음(마스크만 바뀜).
   - 시험 방법: N 브랜치에서 UAV를 render target으로 바꾼 변형 하나를 edge 패스 시간만 비교한다. 이미 N이 탈락했으므로 사용자 판단으로 시험한다.
   - 근거 출처: T2-03, T2-14, T2-01, T2-21.

5. **history 형식과 캐시 점유**
   - 바뀌는 비용 요소: history 읽기. 이동·정지 모두.
   - 방향과 근거: UE TSR은 history를 R11G11B10으로 두어 대역폭을 아끼고(T2-08), Sousa는 fat format의 bilinear가 GCN에서 half rate이니 R11G11B10F를 권한다(T2-26). Giesen은 sRGB texel이 캐시에서 더 넓은 형식으로 풀려 점유가 늘 수 있다고 한다(T2-16). 우리 history가 sRGB RGBA8이면 이미 4바이트라 줄일 여지가 작고, sRGB 뷰를 UNORM 뷰로 바꾸면 보간 공간이 달라져 출력이 바뀐다. 효과 추정은 불가능하다.
   - ④ 품질 위험: sRGB 보간을 바꾸면 출력이 ④와 다를 수 있다(1/255 보장 안 됨).
   - 시험 방법: 먼저 history 텍스처가 어떤 형식과 뷰를 쓰는지 확인한다. 바뀔 여지가 있을 때만 읽기 비용 시험을 한다.
   - 근거 출처: T2-08, T2-26, T2-16.

6절과 같은 것으로 쓰지 않은 항목: 빈 compute 패스 51 µs를 피하려는 방향(NVIDIA는 subchannel 전환과 UAV barrier가 WFI를 일으킨다고 하므로 T2-10, 전체 화면 후처리를 pixel shader로 유지하는 것이 맞다. 인계 6절의 선택 경로 정지 처리와 같은 결론), thread group swizzle(T2-11, 우리는 pixel shader라 해당 없음).

## 왜 그런지에 대한 문헌 정리 (우리 측정 4개)

- **빈 compute 패스 약 51 µs:** NVIDIA는 graphics↔compute 전환(subchannel switch)과 UAV barrier를 wait-for-idle 원인으로 든다(T2-10, DX12/Vulkan 기준). DX11 드라이버가 같은 규칙을 쓴다는 문장은 없다. AMD도 barrier가 GPU를 비우게 하니 줄이라고 한다(T2-04, T2-14).
- **edge 패스 UAV 쓰기 +23~29 µs:** UAV 쓰기가 Early-Z를 끌 수 있다(NVIDIA, T2-01), UAV로 지정된 표면은 압축이 불가능하거나 부분 쓰기 때 압축 오버헤드가 커진다(AMD, T2-03, T2-14). NVIDIA 하드웨어에서 같은 압축 메커니즘이라는 근거는 없다. ROP는 GA10x에서 GPC 안으로 들어왔고(T2-20) UAV가 ROP를 우회한다는 문장은 열어 본 자료에 없다.
- **Gather가 별도 fetch보다 느림(+6.5~7.5 µs):** gather4는 한 번에 채널 하나만 읽으므로 다채널 texel에는 여러 번 필요하고, bilinear의 0 가중치 생략 최적화를 쓸 수 없다(T2-18). NVIDIA의 "지연 4배 감소"는 단일 채널 가정이다(T2-01). 이 설명은 명세에서 추론한 것이고 측정으로 확인된 것은 아니다.
- **화면 전체 texel 읽기 약 2.5 µs:** 같은 크기의 문헌 수치는 없다. 캐시와 대역폭 쪽 일반 설명은 T2-16(2011), T2-11(L2 적중률 80% 기준)에 있다.

## 확인 못 한 출처

본문 전체를 열지 못했거나 읽은 내용이 목적과 맞지 않아 위 목록에 넣지 않은 것.

- Jimenez 외, Call of Duty Infinite Warfare 동적 TAA 슬라이드(Activision PDF): 두 번 연결이 초기화되어(ECONNRESET) 내려받지 못함. advances s2017 색인에도 슬라이드 링크가 없었음.
- Jimenez, Filmic SMAA(SIGGRAPH 2016, PPTX 약 230 MB)와 Xu, Temporal Antialiasing in Uncharted 4(SIGGRAPH 2016, PPTX 약 200 MB): 내려받은 파일이 중간에 끊겨 열리지 않음.
- Sousa·Geffroy, idTech 666(PDF)와 de Carpentier·Ishiyama, Decima(PDF)와 Intel TSCMAA 코드 샘플 PDF, Intel checkerboard 백서: 내려받았으나 슬라이드 그림 위주여서 텍스트를 추출하지 못함.
- Salvi, 시간적 supersampling GDC 2016 슬라이드(NVIDIA PDF): 발표자 노트만 추출되어 variance clipping 설명만 확인했고, 제목 표기를 슬라이드에서 확인하지 못해 목록에 넣지 않음. 대역폭과 비용 내용은 없었음.
- Yang·Liu·Salvi, TAA STAR(CGF 2020): Eurographics 서버 시간 초과, 저자 사이트는 인증서 오류로 열지 못함.
- Marrs 외, Adaptive Temporal Antialiasing(HPG 2018): 프리프린트 텍스트를 추출해 봤으나 패스 융합과 대역폭 내용이 없어 넣지 않음. (TAA 비용은 ray tracing이 지배한다고 쓰여 있음.)
- Pedersen, Temporal Reprojection Anti-Aliasing in INSIDE(GDC 2016): GDC Vault 유료 접근.
- Wihlidal, Optimizing the Graphics Pipeline with Compute(GDC 2016): 저자 사이트의 슬라이드 URL이 404, GDC Vault 유료.
- Čech, TAA 보고서(TU Wien 2023): 파일이 10 MB를 넘어 WebFetch가 거부, 내려받은 PDF에서 텍스트를 추출하지 못함. 검색 요약에는 이중 3차 보간 탭 수(B-spline 4, Catmull-Rom 9)가 있었으나 본문 확인 못 함.
- Csébfalvi, Fast Catmull-Rom Spline Interpolation for High-Quality Texture Sampling(CGF 2018): 검색 요약만 봄. 본문과 PDF 서버가 열리지 않음.
- Gubran 외, Surface Compression Using Dynamic Color Palettes(arXiv 1903.06658): 초록만 확인. 모바일 UI/2D 표면 압축 대상이라 목적과 맞지 않아 제외.
- Arm, Bjørge, Bandwidth-Efficient Rendering(SIGGRAPH 2015): PDF 텍스트가 짧아 일부만 확인, 모바일 tile GPU 중심이라 제외.
- Wicked Engine 블로그, Unreal Engine `TemporalAA.usf`, Unity URP TAA, Frostbite FrameGraph 발표, Intel GPU 최적화 가이드, NVIDIA Nsight 문서: 검색에서 해당 글을 찾지 못했거나 열지 못함(Unreal 소스는 GitHub 접근 제한).
- gamedev.net의 "compute 후처리가 pixel shader보다 느리다, 색 출력이 압축된다"는 포럼 글(Microsoft 엔지니어 답변): 페이지가 403이라 열지 못함. 검색 요약으로만 보아 근거로 쓰지 않음.
