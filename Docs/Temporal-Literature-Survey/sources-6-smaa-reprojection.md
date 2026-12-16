# 주제 6: SMAA T2x 자체와 재투영 기초

범위: SMAA T2x의 원 설계와 비용, 재투영 캐싱·시간적 일관성 계열 논문(Nehab, Yang, Scherzer 외), 공개 TAA 해설과 history 샘플링 정밀도, TAA 패스 비용 자료.

### T6-01 Jimenez, Echevarria, Sousa, Gutierrez, "SMAA: Enhanced Subpixel Morphological Antialiasing", Computer Graphics Forum (Eurographics 2012)
- 서지: Jorge Jimenez, Jose I. Echevarria, Tiago Sousa, Diego Gutierrez / SMAA: Enhanced Subpixel Morphological Antialiasing / Eurographics 2012, CGF 31(2) / https://www.iryoku.com/smaa/downloads/SMAA-Enhanced-Subpixel-Morphological-Antialiasing.pdf , https://diglib.eg.org/items/a3a20587-e6cb-4685-acba-4b325bafe0a9
- 종류: 논문
- 확인 범위: 본문 전체(PDF를 텍스트로 변환해 4.3~4.4절, 5절 결과·비교 절 읽음)
- 핵심: 논문은 T2x를 "SMAA 1x 기능에 temporal supersampling을 더한 모드", 4x를 "S2x를 temporal로 흔든 모드"로 정의한다(1TX/2TX라는 이름은 논문에 없고 1x/T2x/S2x/4x만 쓴다). 두 프레임을 반 화소씩 흔들어(±0.25) 렌더하고, 모드별로 area 텍스처를 subsample 위치만큼 오프셋한다. 이전 프레임은 재투영하고, 이전 화소의 가중치를 w = 0.5·max(0, 1−K|v_c−v_p|)로 줄이며 K=30이다(식 6, 7). 재투영만으로는 disocclusion 잔상이 남아 velocity 가중이 필요하고, 이 경우 그 화소는 temporal AA가 안 되고 morphological 부분이 대신 처리한다고 쓴다. morphological AA가 화소를 섞으면 velocity map은 계단 그대로라 trail이 남으므로, velocity 크기를 color 버퍼 alpha에 넣어 SMAA가 color와 함께 처리하게 한다("공짜"로 처리된다고 서술).
- 비용 정보: NVIDIA GTX 470, 1080p에서 SMAA 1x 1.02 ms, T2x 1.32 ms, S2x 2.04 ms, 4x 2.34 ms. temporal supersampling의 추가 비용은 "0.3 ms"(논문 5절 Discussion). velocity 생성과 resolve 패스를 따로 나눈 수치는 없다.
- 우리 파이프라인과의 관계: ④의 설계 원본. 가중 w의 입력인 이전/현재 velocity 차이를 alpha에 실어 전달하는 구조가 우리 neighborhood 패스의 velocity alpha(인계 4절 "velocity alpha 계산 제거" 항목)에 해당한다. 원 설계는 모든 화소에서 resolve(이전 프레임 읽기)를 하는 구조이며, 건너뛰는 화소 판정은 다루지 않는다. 이동/정지 구분 없음.
- 이미 시험했는지: ④ 자체(O-T2X-R). velocity alpha 제거는 인계 4절에 있음.
- 이전 조사: 있음(서지만)

### T6-02 iryoku/smaa, `SMAA.hlsl` 참조 구현 (SMAAResolvePS, SMAA_REPROJECTION)
- 서지: Jimenez 외 / SMAA.hlsl / 공개 소스 https://github.com/iryoku/smaa (raw: https://raw.githubusercontent.com/iryoku/smaa/master/SMAA.hlsl)
- 종류: 소스
- 확인 범위: 소스 파일(SMAA.hlsl 전체를 내려받아 temporal 관련 줄 190~230, 455~485, 1250~1340 확인)
- 핵심: T2x는 헤더 주석상 jitter (0.25,−0.25)/(−0.25,0.25)(y축 아래에서 위), subsampleIndices float4(1,1,1,0)/(2,2,2,0)로 정한다. SMAAResolvePS는 재투영을 켜면 velocity를 point 샘플해 부호를 뒤집고, 현재 화소와 `texcoord+velocity`의 이전 화소를 point 샘플해 alpha에 담긴 velocity 크기의 차이(`abs(a_c²−a_p²)/5`)로 가중 0.5·saturate(1−sqrt(delta)·SCALE)(기본 SCALE 30, 범위 0~80)을 정해 lerp한다. 재투영을 끄면 화소별 위치 그대로 50/50 혼합이다. neighborhood 블렌딩 패스는 blend weight가 전부 0인 화소(분기 `dot(a,1)<1e-5`)에서 color 한 번과 velocity 한 번만 읽고 alpha에 sqrt(5·|v|)를 넣는다. 헤더는 이전 depth 버퍼를 저장하는 방식이 정적 지오메트리에는 velocity 버퍼의 대안이라고 적는다.
- 비용 정보: 원문에 없음
- 우리 파이프라인과의 관계: resolve 패스 자체의 정확한 원형. 화소 한 개당 읽기가 velocity 1 + 현재 1 + 이전 1이고 이 읽기들이 resolve 비용의 대부분이다(인계 5절). neighborhood 패스가 이미 "blend weight 0이면 일찍 반환"하는 분기를 갖고 있어, 그 분기를 resolve 건너뛰기 판정의 입력으로 쓸 수 있는지가 쟁점이다. 그 판정에는 jitter 때문에 현재 프레임이 이전 위상과 다른 화소로 흔들리는 문제가 남는다.
- 이미 시험했는지: ④가 이 구현. 경계 선택(ER/ERDB/ERSP)은 인계 6절.
- 이전 조사: 없음

### T6-03 Jimenez, "Filmic SMAA: Sharp Morphological and Temporal Antialiasing", SIGGRAPH 2016 Advances in Real-Time Rendering course
- 서지: Jorge Jimenez (Activision) / Filmic SMAA: Sharp Morphological and Temporal Antialiasing / SIGGRAPH 2016, Advances in Real-Time Rendering in Games course / https://advances.realtimerendering.com/s2016/Filmic%20SMAA%20v7.pptx
- 종류: 발표
- 확인 범위: 슬라이드 143장 텍스트와 발표자 노트 전체(pptx를 내려받아 슬라이드 XML의 텍스트만 추출해 읽음)
- 핵심: Filmic SMAA T2x는 두 단계로 나뉜다. (1) jitter를 푸는 temporal resolve(현재 N, 이전 N-1, 색 비교는 N과 N-2), (2) 그 뒤에 지수 history를 적용하는 temporal filter. 입력이 jitter에서 이미 안정된 뒤에 filter를 걸기 때문에 neighborhood clamp가 jitter 깜빡임을 만들지 않고, 같은 jitter 위상끼리(N과 N-2, N-1과 N-3) 비교하는 "color weighting"으로 disocclusion·무 velocity 물체의 잔상을 줄인다. temporal filter는 temporal contrast(현재와 history 차이)가 문턱 이하인 화소를 아예 건너뛰고, 처리할 화소를 deferred queue("temporal edges")에 넣어 소비한다. 노트에는 "temporal bilateral filter"로 설명된다. color weighting은 휘도를 프레임마다 저장하고 2×2 블록을 Gather로 비교해 읽기를 18개에서 2개로 줄였다고 한다. velocity는 8비트 두 구간 선형 인코딩, compute로 합성과 반해상도 다운샘플을 하면 7.91 MB에서 0.98 MB로 줄고, 가장 가까운 velocity 찾기를 10 샘플에서 gather 3번으로 줄인다. history는 Catmull-Rom 9탭(모서리 4개 생략한 5탭도 오차 작음)으로 샘플하되 temporal edge에서만 쓴다. jitter resolve의 재투영에는 Iñigo Quilez식 smoothstep 분수 좌표를 쓴 값싼 보간을 제안한다.
- 비용 정보: PS4, 1080p에서 Filmic SMAA 전체 0.75~1.05 ms(공간+temporal), 원본 구현보다 약 2배 빠르다고 함. 공간 부분만 0.774 ms에서 0.475 ms로(deferred queue, LDS 등). contrast-aware quincunx 0.02 ms(PS4 1080p). temporal 패스만의 시간은 원문에 없음.
- 우리 파이프라인과의 관계: 핵심 질문과 가장 가깝다. (a) "temporal contrast 문턱 아래 화소는 filter 생략 + 처리 화소 deferred queue"는 resolve 건너뛰기의 선례지만, jitter resolve 자체는 전 화소에 하고 건너뛰기는 그 뒤의 exponential filter에만 적용한다. 즉 jitter를 켠 채 jitter resolve를 건너뛰는 방법은 제시하지 않는다. (b) 같은 위상 비교(N, N-2)는 우리 ERSP의 "같은 위상 색 비교"와 같은 발상이다. (c) 반해상도 8비트 velocity와 velocity 합성은 camera velocity 패스(약 25 µs)와 velocity 읽기 비용에 닿는다. 적용은 이동/정지 모두.
- 이미 시험했는지: 같은 위상 색 비교는 ERSP(3066d58)에서 시험함. 반해상도 velocity, deferred queue로 temporal 소비, color weighting의 Gather 2×2는 아니오(인계 6절의 Gather G는 경계 선택 읽기에 대한 것이라 다름).
- 이전 조사: 없음

### T6-04 Nehab, Sander, Lawrence, Tatarchuk, Isidoro, "Accelerating Real-Time Shading with Reverse Reprojection Caching", Graphics Hardware 2007
- 서지: Diego Nehab, Pedro V. Sander, Jason Lawrence, Natalya Tatarchuk, John R. Isidoro / Accelerating Real-Time Shading with Reverse Reprojection Caching / Graphics Hardware 2007 (Eurographics) / DOI 10.2312/EGGH/EGGH07/025-036 , https://gfx.cs.princeton.edu/pubs/Nehab_2007_ARS/NehEtAl07.pdf
- 종류: 논문
- 확인 범위: 본문 전체(PDF 11쪽을 텍스트로 변환해 3~6절 읽음, 7절 결과는 요약 수준)
- 핵심: 현재 화소의 이전 프레임 위치(vertex shader가 이전 행렬로 변환해 보간)에서 이전 depth와 비교해 cache hit/miss를 정한다(bilinear로 재구성한 depth가 맞지 않으면 miss). hit 경로와 miss 경로를 나누는 방법으로 동적 분기, 또는 2패스 early-Z(hit 패스에서 miss 화소만 depth를 밀어 두고 둘째 패스에서 miss 화소에만 비싼 셰이더를 실행)를 쓴다. lock-step 때문에 블록 안에 miss가 하나만 있어도 블록 전체가 느려지므로 공간적 일관성이 중요하다고 설명한다. 캐시를 주기적으로 갱신하는 정책(타일 단위, 무작위 2×2 단위)과, 같은 값을 여러 번 resample하면 고주파가 감쇠된다는 점을 서술한다.
- 비용 정보: 화소당 나눗셈 1회와 텍스처 읽기 2회(캐시 depth, payload)가 추가된다고 서술. 정점 변환이 두 배. 성능 이득은 효과별 fps로만 제시(예: 입체 렌더 28 fps에서 39~44 fps, 타일/무작위 갱신으로 35 fps에서 60~67 fps). µs 수치는 원문에 없음.
- 우리 파이프라인과의 관계: resolve의 depth 기반 disocclusion 판정(우리 ④ reprojection의 "depth" 쪽)과 같은 구조. hit 판정이 이전 프레임 depth 읽기를 요구하므로 "history를 읽지 않고 판정"하는 경우는 아니다. 다만 (1) miss 화소만 따로 비싼 경로로 보내는 early-Z/stencil 2패스 방식, (2) 블록 단위 분기 비용은 resolve 건너뛰기를 stencil이나 타일로 구현할 때 참고가 된다. 이동/정지 모두 해당.
- 이미 시험했는지: 아니오(인계 문서의 stencil 선택 경로는 edge 화소 대상이며 depth hit/miss 분기는 아님)
- 이전 조사: 없음

### T6-05 Yang, Nehab, Sander, Sitthi-amorn, Lawrence, Hoppe, "Amortized Supersampling", ACM TOG (SIGGRAPH Asia 2009)
- 서지: Lei Yang, Diego Nehab, Pedro V. Sander, Pitchaya Sitthi-amorn, Jason Lawrence, Hugues Hoppe / Amortized Supersampling / ACM Trans. Graph. 28(5), SIGGRAPH Asia 2009 / DOI 10.1145/1618452.1618481 , https://hhoppe.com/supersample.pdf
- 종류: 논문
- 확인 범위: 본문 전체(6쪽 PDF를 텍스트로 변환해 3~8절과 부록 일부 읽음)
- 핵심: 재투영 시 bilinear 재샘플링이 반복되면 history가 번진다는 점을 분석해(식 11, 모션의 소수부 속도와 smoothing factor에 의존), 번짐을 줄이는 방법을 제시한다. 화면 해상도 4개의 subpixel buffer를 두고 매 프레임 하나만 갱신(0,1,2,3, … 대신 번짐과 drift를 줄이는 불규칙 순서)하며, 읽을 때는 네 버퍼에서 번짐이 적은 쪽에 가중해 모은다. 화소별 smoothing factor α를 유효 sample 수와 속도에서 정해 번짐 한도를 지킨다. 정지 장면에서는 이전 추정이 그대로 반환되어 번짐이 없다고 서술한다.
- 비용 정보: AMD HD4870, 1024×768. 움직이는 절차적 장면에서 no AA 140 fps, jittered reprojection 88 fps, amortized 63 fps, 4×4 SS 11 fps(그림 1). 메모리는 backbuffer 약 3 MB에 대해 27 MB 추가. µs 단위 패스 시간은 원문에 없음.
- 우리 파이프라인과의 관계: ④ resolve가 history를 bilinear 대신 point로 읽는 점(SMAA.hlsl)과 대비된다. 이동 중 history 번짐 문제와 "정지면 재샘플링이 없다"는 관찰은 정지 구간 resolve 생략 후보(화소 이동량이 0이면 읽기 한 번 없이 현재 프레임만 쓸 수 있는지)에 닿는다. 그러나 이 논문의 판정도 이전 버퍼 읽기를 포함한다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
