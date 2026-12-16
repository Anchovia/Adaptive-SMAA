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
