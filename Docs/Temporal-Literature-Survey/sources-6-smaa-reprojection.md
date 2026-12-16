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

### T6-06 Herzog, Eisemann, Myszkowski, Seidel, "Spatio-Temporal Upsampling on the GPU", I3D 2010
- 서지: Robert Herzog, Elmar Eisemann, Karol Myszkowski, H.-P. Seidel / Spatio-Temporal Upsampling on the GPU / ACM SIGGRAPH Symposium on Interactive 3D Graphics and Games (I3D) 2010, pp. 91-98 / DOI 10.1145/1730804.1730819 , https://people.mpi-inf.mpg.de/alumni/d4/2016/rherzog/Papers/spatioTemporalUpsampling_preprintI3D2010.pdf (저자 preprint)
- 종류: 논문
- 확인 범위: 본문 전체(preprint를 텍스트로 변환해 3~5절, 표 1 읽음). 학회·쪽수·DOI는 검색 결과의 서지 정보로 확인(preprint 본문에는 학회명이 없음).
- 핵심: 매 프레임 저해상도(4×4 창의 한 위치)만 새로 shading하고 나머지는 이전 프레임에서 motion flow로 가져와 채운다. 현재 프레임 공간 upsampling과 재투영한 history의 비중을, 이전 값과 현재 값의 시간 gradient(차이를 공간 저역통과로 정규화한 값)로 화소마다 정해서 정지 화소는 history를 신뢰하고 변화가 큰 화소는 공간 쪽을 쓴다. 이 gradient 정규화가 깜빡임을 막는다고 쓴다. 저자들은 motion vector가 0인 특수 경우를 따로 다뤄 봤지만 품질이 같았고 motion vector 저장을 더 해 둘 이유가 없었다고 적는다.
- 비용 정보: GeForce GT 280, 1280×1024, 4×4 창. upsampling 시간만 Jeep 장면 1.1 ms, Horses (AO) 1.1 ms, (AO+GI) 1.6 ms, Elephant 1.8 ms(표 1, "ms"는 upsampling 단계). motion vector 계산 overhead는 모든 실험에서 1 ms 미만.
- 우리 파이프라인과의 관계: 화소별 "현재 대비 history 차이"로 history 사용 여부를 정하는 구조가 ERDB의 차이 band와 같은 계열이다. 이 판정은 history를 읽어야 얻을 수 있다. 이전 프레임 판정을 저장하는 변형은 아니다. 정지 프레임에서 velocity 0 특수 처리가 이득이 없었다는 서술은 우리 측정(정지에서 camera velocity 패스 생략 −24.5 µs)과 반대 방향이지만, 그쪽은 별도 velocity 버퍼를 안 쓰는 구조라 단순 비교는 안 된다.
- 이미 시험했는지: 차이 band는 ERDB(인계 4절)에서 시험함. 시간 gradient를 저해상도(2×2 등)로 계산해 재사용하는 방식은 아니오.
- 이전 조사: 없음

### T6-07 Scherzer, Yang, Mattausch, "Exploiting Temporal Coherence in Real-Time Rendering", SIGGRAPH Asia 2010 Courses (강의 노트)
- 서지: Daniel Scherzer, Lei Yang, Oliver Mattausch / Exploiting Temporal Coherence in Real-Time Rendering / SIGGRAPH Asia 2010 Courses (서울, 2010-12) / https://www.cg.tuwien.ac.at/research/publications/2010/scherzer2010d/scherzer2010d-paper.pdf (노트 판 2010-09-23)
- 종류: 문서(강의 노트)
- 확인 범위: 일부(1~3절 reverse reprojection cache 전체, 특히 3.2.5 제어 흐름과 3.4.1 오버헤드, 4.2 amortized sampling 훑어봄; 5~7절 object space culling 부분은 읽지 않음)
- 핵심: reverse reprojection cache(RRC)를 구현할 때 hit/miss 분기를 1패스(셰이더 안 if), 2패스(첫 패스에서 miss 화소를 discard해 depth를 남기고 둘째 패스에서 depth test로 miss만 실행), 3패스(payload 읽기와 나머지 shading을 분리)로 나누어 비교한다. GPU 동적 분기는 연속된 큰 영역에서만 효율적이라 1패스는 이득이 거의 없고, 무작위 갱신은 2×2(또는 4×4) 블록 단위로 맞춰야 한다고 서술한다(화소 shader가 2×2 quad로 실행되므로). 평균 프레임 시간을 T(n)=h(n)·T_hit+(1−h(n))·T_miss로 모델링하며, 이득은 T_hit와 T_miss의 차이와 hit율이 결정한다고 쓴다.
- 비용 정보: 절대 시간 수치는 본문에서 얼마 못 확인함(그래프로만 제시, 원문에 µs 없음). 모델식과 "refresh quad 1×1에서 2×2로 가면 시간이 크게 준다"는 정성 결과.
- 우리 파이프라인과의 관계: 핵심 질문과 직접 닿는다. 화소별로 "resolve 불필요"를 판정해 같은 패스 안에서 분기하면 quad/warp 안에 한 화소라도 resolve가 필요하면 블록 전체가 비용을 내므로 건너뛰기 이득이 줄어든다(우리 ERSP가 FR보다 느린 이유의 일부일 수 있음, 가설). 이 문헌의 대안은 판정을 2×2 이상 블록에서 하거나 pass를 나누는 것이고, 우리 측정에서 빈 compute 패스 약 51 µs, edge 패스 UAV +23~29 µs라 패스를 나누는 쪽은 비용이 높다. 이동/정지 모두 해당.
- 이미 시험했는지: 패스 분리 후보(near mask 패스)는 인계 6절 "edge 패스에서 경계 근처 마스크 작성"에서 탈락. 블록 단위 판정은 아니오.
- 이전 조사: 없음

### T6-08 Yang, Liu, Salvi, "A Survey of Temporal Antialiasing Techniques", Computer Graphics Forum 39(2) (Eurographics 2020 STAR)
- 서지: Lei Yang, Shiqiu Liu, Marco Salvi (NVIDIA) / A Survey of Temporal Antialiasing Techniques / CGF 39(2), pp. 607-621, Eurographics 2020 STAR / DOI 10.1111/cgf.14018 , http://behindthepixels.io/assets/files/TemporalAA.pdf (NVIDIA 연구 페이지가 연결한 저자 배포본)
- 종류: 논문(STAR)
- 확인 범위: 본문 전체(PDF를 텍스트로 변환해 1~7절 읽음, 8절 이후 관련 기법은 훑음)
- 핵심: TAA를 sample accumulation과 history validation(rejection/rectification) 두 요소로 정리한다. jitter 수열은 Halton/Sobol처럼 어느 부분수열도 고르게 퍼진 것을 권하고 UE4는 Halton(2,3) 8샘플, Inside는 16샘플, SMAA T2x는 Quincunx를 쓴다고 정리한다. motion vector는 움직이는 물체 화소만 저장하고 stencil로 표시하며, 나머지 화소는 TAA 패스에서 depth와 이전/현재 view-projection 행렬로 즉석에서 재구성하는 방식(UE4 기본)이 framebuffer 대역폭을 아끼는 방법으로 소개된다. 반복 bilinear 재샘플링은 번짐이 쌓이므로 Catmull-Rom 근사(bilinear 5회), BFECC 등을 쓴다. 6.3절은 jitter 때문에 매 프레임 현재 샘플이 달라져 history rectification이 정지 장면에서도 clip/clamp를 일으켜 깜빡이거나 누적이 꺼지는 문제를 별도로 서술하고 완화법(motion coherency 검사, 수렴 시간 조절, 공간 contrast 변화 추적)을 든다.
- 비용 정보: UE4 TAA 패스 0.14 ms(1920×1080), 0.24 ms(2560×1440), 0.52 ms(3840×2160), TAAU(2× 업샘플) 0.15/0.24/0.50 ms, NVIDIA RTX 2080 Ti(표 1). 이 수치에는 motion vector 생성 비용이 포함되지 않고(동적 물체 vector 생성은 별도), 해상도에 비례하며 장면과 무관하다고 서술한다.
- 우리 파이프라인과의 관계: ④의 resolve(31~41 µs)와 camera velocity(약 25 µs)를 외부 엔진 수치와 비교하는 기준. 다만 UE4 TAA는 SMAA T2x resolve와 구조가 달라(클램프, bicubic 포함) 직접 비교 대상은 아님. depth로 camera 움직임을 재구성하는 방식은 우리 `final-smaa-demo-fused-t2xr-depth-velocity`(552da4a)와 같은 접근이다. "움직이는 물체만 velocity 저장+stencil"은 ERSP-OV(물체 velocity)와 가깝다. 이동/정지 모두.
- 이미 시험했는지: depth 재구성 velocity는 552da4a에서 시험(이동 프레임에서 ④와 최대 78단계 달라 중단). 물체 velocity는 ERSP-OV에서 시험함.
- 이전 조사: 있음(Yang·Liu·Salvi TAA STAR, 본문 미확인이었음). 이번에 본문을 읽음.

### T6-09 Sitthi-amorn, Lawrence, Yang, Sander, Nehab, Xi, "Automated Reprojection-Based Pixel Shader Optimization", ACM TOG (SIGGRAPH Asia 2008)
- 서지: Pitchaya Sitthi-amorn, Jason Lawrence, Lei Yang, Pedro V. Sander, Diego Nehab, Jiahe Xi / Automated Reprojection-Based Pixel Shader Optimization / ACM Trans. Graph. 27(5), SIGGRAPH Asia 2008, pp. 1-11 / DOI 10.1145/1409060.1409080 , https://cse.hkust.edu.hk/~psander/docs/ascot.pdf
- 종류: 논문
- 확인 범위: 일부(1~5절 본문, 3패스 구현 설명, 성능 모델 4.4절, 6절 논의 읽음. 오차 모델 유도와 부록 수식은 읽지 않음)
- 핵심: Nehab 2007의 reverse reprojection cache에서 어느 중간값을 캐시할지와 갱신 주기를 자동으로 고르는 시스템이다. 구현은 3패스다. 1패스가 cache hit 화소만 처리하고 miss/갱신 화소는 depth를 밀어 두며, 2패스가 남은 화소의 payload를 계산하고, 3패스가 payload로 최종 shading을 한다. 이 3패스가 다중 렌더 타깃과 동적 분기를 요구하는 방식보다 pixel-bound 장면에서 빠르다고 보고한다. 프레임 시간을 hit 수와 miss 수의 선형 모델(hit 평균 시간, miss 평균 시간, 고정 overhead)로 맞추고 NVIDIA와 ATI 모두에서 측정과 잘 맞았다고 쓴다. 갱신은 4×4 화소 블록 단위 무작위 패턴.
- 비용 정보: NVIDIA GeForce 8600GT, ATI Radeon HD2900에서 측정. 3패스의 추가 비용은 "렌더링 패스 2개 추가"로만 서술하며 ms 수치는 그래프로만 제시(본문에서 확인 못 함).
- 우리 파이프라인과의 관계: 화소 선택(건너뛰기) 비용이 hit/miss 화소 수에 선형이라는 모델이므로, 우리 ERSP의 비용(경계 선택 비용 + 선택 화소 resolve 비용)을 같은 형태로 분해하는 틀로 쓸 수 있다. 3패스는 분기 균형을 위해 패스를 쪼개는 것이므로 우리의 "빈 compute 패스 약 51 µs" 같은 고정 패스 비용에서는 불리하다.
- 이미 시험했는지: 아니오(패스 분리 방식은 인계 6절의 mask/compute 시도로 유사하게 탈락)
- 이전 조사: 없음

### T6-10 Scherzer, Jeschke, Wimmer, "Pixel-Correct Shadow Maps with Temporal Reprojection and Shadow Test Confidence", Eurographics Symposium on Rendering 2007
- 서지: Daniel Scherzer, Stefan Jeschke, Michael Wimmer / Pixel-Correct Shadow Maps with Temporal Reprojection and Shadow Test Confidence / EGSR 2007, pp. 45-50 / DOI 10.2312/EGWR/EGSR07/045-050 , https://www.cg.tuwien.ac.at/research/publications/2007/Scherzer-2007-PCS/Scherzer-2007-PCS-Preprint.pdf (저자 preprint)
- 종류: 논문
- 확인 범위: 본문 전체(preprint 300줄 텍스트)
- 핵심: shadow map 결과를 history buffer에 지수 누적한다. 이전 위치 찾기는 이전/현재 행렬 곱 하나(식 4)로 하고 history 읽기는 하드웨어 bilinear로 한다. 핵심은 새 sample을 history에 반영하는 가중치를 "그 sample의 confidence"로 정하는 것이다. confidence는 현재 프레임의 shadow map 격자 중심과 화소 위치의 거리(식 5)만으로 계산되어 history를 읽지 않고 현재 프레임 정보와 subpixel 위치만으로 정해진다. jitter는 광원 투영창의 Halton 이동과 회전이며, 이동 중에는 평활 계수 m을 낮추고 정지한 프레임마다 0.1씩 올린다(정지 프레임 수를 상태로 유지). history buffer는 읽기용 쓰기용 2벌이고 화면과 history를 MRT로 한 패스에 쓴다.
- 비용 정보: NVIDIA GeForce 8800GTX, 1024×1024에서 장면 평균 프레임 15 ms 중 이 방법의 overhead 약 1.5 ms. history buffer 메모리는 16비트 float 두 벌로 해상도 1024²에서 4 MB.
- 우리 파이프라인과의 관계: 핵심 질문의 "현재 프레임 정보만으로 history 가중을 정한다"의 가까운 선례다. 다만 이 논문에서는 jitter한 sample이 격자 중심에 가까운지(confidence)로 가중을 정하며 skip하는 것이 아니라 weight를 줄이는 것이다. SMAA T2x에서 jitter ±0.25가 고정된 두 위상이므로 화소별 confidence가 상수가 되어 이 경로는 그대로 쓸 수 없다. 정지 프레임 수를 세어 가중을 올리는 아이디어(상태 기반)와 화면·history 동시 쓰기(MRT)는 우리 FR과 같은 구조다.
- 이미 시험했는지: MRT 동시 쓰기는 FR에서 시험함(인계 4절). 정지 프레임 수 기반 가중은 아니오.
- 이전 조사: 없음

### T6-11 Bowles, Mitchell, Sumner, Moore, Gross, "Iterative Image Warping", Computer Graphics Forum (Eurographics 2012)
- 서지: Huw Bowles, Kenny Mitchell, Robert W. Sumner, Jeremy Moore, Markus Gross / Iterative Image Warping / CGF 31(2) (Eurographics 2012), pp. 237-246 / DOI 10.1111/j.1467-8659.2012.03002.x , https://la.disneyresearch.com/wp-content/uploads/Iterative-Image-Warping-Paper.pdf (Disney Research 게시본)
- 종류: 논문
- 확인 범위: 일부(초록, 1~3.4절 방법, 4~5절 구현과 성능 읽음, 오차 분석 비교는 훑음)
- 핵심: 이전 프레임의 색과 이전 프레임 기준으로 저장된 motion vector를 가지고, 현재 프레임 화소에 해당하는 이전 위치를 고정점 반복(x_{i+1}=G(x_i))으로 찾는 reverse warp이다. 현재 프레임 geometry를 다시 처리하지 않고 화면 전체 quad 한 패스로 끝낸다. 수렴 조건 |G'|<1이 만족되는 영역에서만 반복이 수렴하고, 불연속(disocclusion/occlusion)에서는 점 샘플로 바꾼다. 휴리스틱 변형은 반복 3회로 고정해 풀어서 쓴다.
- 비용 정보: PlayStation 3 RSX, 720p에서 reprojection 패스 평균 0.85 ms. NVIDIA GTX 580, 720p에서 휴리스틱 변형 평균 0.2 ms 미만, 적응형 quad 세분화를 쓰는 강건한 변형 0.7 ms(Mark 외 워프 약 2.5 ms, RRC cache lookup 패스 6.64 ms는 비교 대상, 같은 장면의 전방 렌더 15.29 ms).
- 우리 파이프라인과의 관계: velocity가 "이전 프레임 기준"으로 저장된 경우 현재 위치에서 이전 위치를 찾으려면 반복이 필요하다는 점이 camera velocity 패스(약 25 µs)와 다르다. 우리 camera velocity는 현재 프레임 depth에서 직접 역투영하는 방식이라 반복이 필요 없다. 이 논문은 velocity 패스를 줄이는 근거는 아니고, 재투영 일반론과 비용 규모의 참고다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T6-12 Karis, "High Quality Temporal Supersampling", SIGGRAPH 2014 Advances in Real-Time Rendering course
- 서지: Brian Karis (Epic Games) / High Quality Temporal Supersampling / SIGGRAPH 2014, Advances in Real-Time Rendering in Games course / http://advances.realtimerendering.com/s2014/epic/TemporalAA.pptx
- 종류: 발표
- 확인 범위: 슬라이드 55장과 발표자 노트 전체(pptx 텍스트 추출)
- 핵심: UE4의 TAA 설계를 단계별로 설명한다. jitter는 투영 행렬에 정규격자 오프셋을 더하는 방식이고 Halton(2,3) 8샘플이 "어떤 HW MSAA 순서보다 낫다"고 한다. history는 지수 이동평균, 재투영은 모션 블러와 같은 velocity 계산을 쓰되 jitter는 제거해야 하며, 정지 상태에서는 jitter만 있고 재투영하지 않는다(노트). 이동 물체 경계의 AA가 사라지지 않게 가장 앞 velocity를 5점 X 패턴으로 2화소 팽창한다. 잔상 억제로 3×3 neighborhood clamp(min/max) → 모양을 둥글게 한 clamp → YCoCg box → clip을 순서대로 도입한다. 정지 카메라에서 얇은 특징이 한 프레임 빠질 때 clamp가 history를 지워 깜빡이는 문제는 "clamp 근처에서 blend factor를 줄이는" 방법으로 완화하지만 "완전히 풀리지 않았고 극도로 어렵다"고 서술한다. 반투명에는 stencil 기반 "Responsive AA"(최소 feedback)을 쓴다.
- 비용 정보: 원문에 ms 수치 없음(노트: Nvidia K1 태블릿에서도 충분히 빠르다는 정성 서술)
- 우리 파이프라인과의 관계: "jitter가 켜진 채 history를 clamp/rectify할 때 정지 상태에서도 깜빡임이 생긴다"는 점은 핵심 질문의 배경(jitter를 켠 채 일부 화소만 건너뛰면 흔들리는 문제)과 같은 현상을 설명하는 가장 오래된 1차 자료다. clamp/clip 자체는 history 읽기를 요구하므로 resolve 비용 절감 방향은 아니다. stencil로 반투명을 따로 취급하는 방식은 화소 선택을 stencil로 한 우리 선택 경로와 같은 계열이다.
- 이미 시험했는지: 아니오(neighborhood clamp/clip은 ④와 다른 resolve이며 인계 문서에서 시험하지 않음)
- 이전 조사: 없음

### T6-13 Salvi, "An Excursion in Temporal Supersampling", NVIDIA GDC 2016
- 서지: Marco Salvi (NVIDIA) / An Excursion in Temporal Supersampling (제목은 Jimenez 2016 슬라이드의 참고문헌 표기, PDF 첫 슬라이드는 텍스트 추출 불가) / GDC 2016 / https://developer.download.nvidia.com/gameworks/events/GDC2016/msalvi_temporal_supersampling.pdf
- 종류: 발표
- 확인 범위: 슬라이드 전체의 텍스트(발표자 노트 위주, 슬라이드 그림은 읽지 못함)
- 핵심: 최근 방식은 개별 sample 대신 "resolve된 색"을 재사용하고 지수 평균으로 누적하며(현재 10%, 과거 90% 정도), 핵심은 neighborhood clipping이라고 설명한다. 현재 프레임 3×3(또는 4×4 sample)의 색 분포로 AABB를 만들고, 이전 색이 밖이면 clip한다. 거친 AABB가 이웃 색보다 훨씬 클 때 생기는 잔상을 막으려고 분산 clipping(평균 μ와 표준편차 σ, 상자 크기 γσ, γ=1 권장)을 제안한다. 얇은 특징이 jitter 때문에 현재 분포에서 빠지면 분산이 줄어 clip이 history를 매번 리셋하고, 이것이 정지 장면의 깜빡임이 된다고 쓴다.
- 비용 정보: 원문에 없음
- 우리 파이프라인과의 관계: T6-12와 같이 jitter 켠 채 history rectification이 정지 화소를 흔드는 원인 설명. ④ resolve는 clip이 없고 velocity 차이 가중이므로 이 깜빡임 문제는 ④에서는 나타나지 않는다. resolve 건너뛰기 판정으로 "현재 프레임 neighborhood 분산"을 쓸 수 있음을 시사한다(현재 프레임의 3×3 읽기만 필요). 그러나 ERSP의 경계 선택도 현재와 이전 raw edge 3곳씩을 읽는 비용이 지적된 바 있어(인계 5절), 3×3 분산을 읽는 비용도 같은 문제를 가질 가능성이 높다(가설).
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T6-14 Wronski, "Temporal supersampling and antialiasing", bartwronski.com (2014-03-15)
- 서지: Bart Wronski / Temporal supersampling and antialiasing / 블로그, 2014-03-15 / https://bartwronski.com/2014/03/15/temporal-supersampling-and-antialiasing/
- 종류: 블로그
- 확인 범위: 본문 전체(WebFetch 요약으로 읽음; 원문 전체를 직접 읽지는 않았고 요약기의 응답에 의존한 부분이 있음)
- 핵심: 2-phase jitter를 매 프레임 (−0.5/w, −0.5/h)와 (+0.5/w, +0.5/h) 사이에서 번갈아 쓴다(MVP 행렬에 단순 이동 행렬을 곱함, 원근 보정 아님). 이전 프레임은 모션 블러에 쓰는 motion vector로 찾아오고, 거부는 SMAA처럼 velocity 크기 비교로 한다. 추가로 물체 속도가 약 2화소/프레임보다 빠르면 history를 아예 섞지 않는 문턱을 넣었다. motion vector가 모든 물체에서 "pixel-perfect"하지 않으면 잔상이 생기고, 8비트 vector는 문제였다고 쓴다. jitter로 인한 흔들림은 의도된 것이라는 서술. 추가 비용은 거의 없다고 서술(수치 없음).
- 비용 정보: 원문에 ms 수치 없음
- 우리 파이프라인과의 관계: 2-phase 대각 jitter는 SMAA T2x와 같다. "빠른 물체는 history 사용 안 함" 문턱은 이동량 기반 건너뛰기의 선례인데, 그 화소의 velocity는 읽어야 얻는다. 이동 구간에서 resolve를 줄이는 한 방향으로 참고.
- 이미 시험했는지: 아니오(인계 6절의 O-ERSC 등 velocity 기반 이동 잔상 검사와 일부 유사, 탈락 계열에 가까움)
- 이전 조사: 없음

### T6-15 Charitos, "Solving the Multi-sampling Problem in Deferred Shading with Temporal Anti-Aliasing", Arm Community blog (2017-07-31)
- 서지: Panagiotis Christopoulos Charitos / Solving the Multi-sampling Problem in Deferred Shading with Temporal Anti-Aliasing / Arm Community 블로그, 2017-07-31 / https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/temporal-anti-aliasing
- 종류: 블로그
- 확인 범위: 본문 전체(WebFetch 요약으로 읽음)
- 핵심: 8샘플 jitter 표를 프레임 번호로 순환하고, resolve는 depth로 이전 위치를 재구성해 history를 읽고 neighborhood clamp(AABB 또는 분산 clipping, γ=1)와 휘도 차 기반 가중으로 섞는다. 기본 혼합 비율 1/16. velocity buffer는 쓰지 않는다. resolve 패스는 다른 후처리에 비해 대역폭이 크다고 서술하지만 대역폭 수치는 없다.
- 비용 정보: Samsung Galaxy S7(Mali-T880 MP12), 720p에서 resolve 패스 약 2.4 ms(DS-5 Streamline 직렬 제출 조건, 유휴 시간 제외). Mali 오프라인 컴파일러로 variance clipping 셰이더 산술 29, load-store 1, texture 7 명령.
- 우리 파이프라인과의 관계: 모바일에서 resolve 패스 시간이 후처리 중 큰 편이라는 외부 자료. 데스크톱 RTX 3060 Ti와 직접 비교할 수 없다. depth만으로 재투영하는 구조는 우리 `depth-velocity`와 같은 계열.
- 이미 시험했는지: depth 기반 재투영은 552da4a
- 이전 조사: 없음

### T6-16 Shen, Fu, Jiang, Reis, "Introducing Snapdragon Game Super Resolution 2", Qualcomm Developer blog (2024-10-22)
- 서지: Qian Shen, Ting Fu, Xiangwei Jiang, Rodrigo Holztrattner Reis / Introducing Snapdragon Game Super Resolution 2 / Qualcomm Developer blog, 2024-10-22 / https://www.qualcomm.com/developer/blog/2024/10/introducing-snapdragon-game-super-resolution-2 (공개 소스 https://github.com/SnapdragonGameStudios/snapdragon-gsr 는 README만 확인, sgsr/v2 셰이더는 열지 못함)
- 종류: 블로그(공식)
- 확인 범위: 일부(WebFetch 요약으로 읽음, 표 값 포함)
- 핵심: 시간적 업스케일러 SGSR2를 "convert 패스"(motion buffer와 depth clip buffer 준비)와 "upscale 패스"(최적화된 Lanczos), 선택적 sharpen 패스로 구성한다. 같은 알고리즘을 compute shader와 fragment shader로 만들어 비교했고 fragment shader 구현이 compute 구현의 대략 절반 시간이다.
- 비용 정보: Snapdragon 8 Gen 3, 최대 GPU 클록, 출력 1260×2800. 2.0배(입력 630×1400): 2패스 CS 1.801 ms, 2패스 FS 0.905 ms, 3패스 CS 2.015 ms. 1.7배: 1.910 / 1.024 / 2.199 ms. 1.5배: 1.998 / 1.107 / 2.397 ms. 최저 GPU 클록에서는 최대 4배(2 ms → 8 ms)까지 늘 수 있다고 서술.
- 우리 파이프라인과의 관계: 같은 작업을 compute 대신 pixel shader로 하면 모바일 GPU에서 절반이라는 측정이 있어, 우리가 측정한 "빈 compute 패스 약 51 µs"가 compute 디스패치 구조의 고정비라는 해석과 방향이 같다. 다른 아키텍처이므로 µs 환산은 하지 않는다. 우리 pass 분리 시도는 pixel shader 쪽으로 가야 한다는 근거(인계 문서의 mask-split 후속 기록과 일치).
- 이미 시험했는지: compute 마스크는 탈락(인계 6절). pixel shader 마스크 패스는 아니오.
- 이전 조사: 없음

### T6-17 Scherzer, Yang, Mattausch, Nehab, Sander, Wimmer, Eisemann, "A Survey on Temporal Coherence Methods in Real-Time Rendering", Eurographics 2011 STAR
- 서지: Daniel Scherzer, Lei Yang, Oliver Mattausch, Diego Nehab, Pedro V. Sander, Michael Wimmer, Elmar Eisemann / A Survey on Temporal Coherence Methods in Real-Time Rendering / Eurographics 2011 State of the Art Report / https://cse.hkust.edu.hk/~psander/docs/tempco.pdf . 이 STAR의 확장판이 CGF 31(8) 2012, pp. 2378-2408 "Temporal Coherence Methods in Real-Time Rendering"이지만 그쪽은 열지 못했다(확인 못 한 출처 절 참조).
- 종류: 논문(STAR)
- 확인 범위: 일부(1~3절 reprojection 방법과 control flow, 5.3절 shading antialiasing 읽음. 쉐도우, GI, culling 절은 훑기만 함)
- 핵심: reprojection cache를 순방향/역방향, 제어 흐름(1·2·3패스), 갱신 패턴으로 정리한다. amortized supersampling을 shading antialiasing에 쓸 때 작은 지수 평활 계수가 필요하고 그 결과 반복 재샘플링으로 과하게 흐려지며, 이를 2×2 고해상도 running average(4개 subpixel buffer, 한 프레임에 하나씩 갱신)로 막는다고 정리한다. 갱신 영역은 GPU가 2×2 quad로 lock-step 실행하므로 더 큰 단위로 둬야 한다고 서술한다.
- 비용 정보: 원문에 ms 단위 수치는 그래프 위주로 보였고 본문에서 µs/ms를 직접 확인한 항목은 없음(Amortized: 88 fps 대 64 fps 등 T6-05와 같은 수치 재인용)
- 우리 파이프라인과의 관계: T6-07과 같은 내용의 요약판. 별도의 새 정보는 적다. 이동/정지 모두 해당하는 일반 지식.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T6-18 Sousa, "Anti-Aliasing Methods in CryENGINE 3", SIGGRAPH 2011 course "Filtering Approaches for Real-Time Anti-Aliasing"
- 서지: Tiago Sousa (Crytek) / Anti-Aliasing Methods in CryENGINE 3 / SIGGRAPH 2011 Courses (Filtering Approaches for Real-Time Anti-Aliasing) / https://iryoku.com/aacourse/downloads/13-Anti-Aliasing-Methods-in-CryENGINE-3.pdf (저자·학회는 파일명과 Jimenez 2016 슬라이드의 참고문헌 표기로 확인, 슬라이드 표지 텍스트는 추출되지 않음)
- 종류: 발표
- 확인 범위: 일부(슬라이드 39장 중 텍스트로 추출된 부분만. 그림 위주의 슬라이드는 읽지 못함)
- 핵심: 읽은 텍스트는 temporal AA 설계 선택지 목록이다. "||V||>0이면 누적을 끄는" 방식은 플레이어가 멈추는 경우가 드물고 카메라 이동 중에도 AA가 필요하므로 부적합하다고 평가한다. 색 가중은 sub-pixel/고주파 세부에서 깜빡임을 만든다고 쓴다. Crysis 2에 쓴 방식은 reprojection 범위 clamp이며, 화소 가중을 velocity 길이와 최대 길이의 비로 정하고(blend weight = saturate(1 − 길이/최대길이)), coarse depth를 subsample 버퍼 alpha에 저장해 속도가 문턱을 넘고 현재 depth가 이전보다 크면 마스크한다. alpha 8비트로는 넓은 범위를 못 덮어 가까운 곳으로 제한된다고 쓴다. SMAA 논문 식 6의 velocity 가중과 같은 계열의 출발점.
- 비용 정보: 원문(읽은 부분)에 시간 수치 없음. G-buffer 메모리 규모 정도만 언급(PC 720p 49 MB 등).
- 우리 파이프라인과의 관계: "velocity가 0이 아니면 누적을 끄는" 접근이 이동 중 AA를 잃는다는 1차 서술이다. 우리 선택 경로(A-SEL)가 이동 중 jitter 없이 1X 모양이 되는 것과 같은 선택이며, 이동 구간에서 마우스를 조금씩 움직이면 번쩍인다는 사용자 확인(인계 4절 품질표)과 연결된다. 이 방식으로 resolve를 건너뛰는 것은 이동 AA 품질 손실을 대가로 한다.
- 이미 시험했는지: 선택 경로 이동 중 jitter 끄기와 같은 계열(22번, SEL). O-ERSC(카메라 velocity 이동 잔상 검사)는 인계 6절.
- 이전 조사: 없음

## 이 주제의 후보 아이디어

아래 µs 추정은 우리 측정(화면 전체 texel 읽기 약 2.5 µs, 빈 compute 패스 약 51 µs, edge 패스 UAV 쓰기 +23~29 µs, camera velocity 패스 약 25 µs)에서 곱셈과 뺄셈으로만 얻은 값이며 모두 추정이다. 문헌에는 우리와 같은 구조(SMAA T2x, 화면 전체 resolve)의 건너뛰기 수치가 없다.

1. **워프 정렬 타일 단위 판정(저해상도 pixel shader 마스크 후 분기)**
   - 바뀌는 비용 요소: neighborhood(또는 FR) 패스의 history 읽기와 경계 선택 비용. 이동/정지 모두, 효과는 정지 구간에서 가장 클 가능성(ERSP 38.8 µs 대 FR 15.4 µs의 격차 23.4 µs가 선택 비용).
   - 예상 방향과 근거: Nehab 2007(T6-04), Scherzer 외 강의(T6-07), STAR 2011(T6-17)은 GPU가 2×2 quad 단위로 lock-step 실행하므로 화소별 판정은 블록 안에 miss가 하나만 있어도 블록 전체가 비용을 낸다고 설명하고, 갱신 영역을 2×2~4×4 이상 블록으로 맞춰 효율을 얻었다. 우리 ERSP는 경계 화소와 이웃, band 화소가 흩어진 선택이라 한 warp 안에 선택/비선택이 섞여 history 읽기를 아낀 몫이 실제로는 실현되지 않을 수 있다(가설, 우리 측정으로 아직 확인되지 않음). 판정을 타일(예: 8×4 warp 크기 이상)로 올리고 타일 단위로 분기하면 같은 선택이 더 싸질 수 있다. 판정용 마스크는 compute가 아니라 저해상도(1/8) pixel shader 패스로 만들 근거가 SGSR2의 compute 대비 fragment shader 약 1/2 시간(T6-16)이다. 추정: 저해상도 pixel shader 패스 비용은 측정 전 모름(빈 compute 51 µs보다는 훨씬 작을 것으로 예상하나 근거 없음).
   - ④ 품질 위험: 타일 안의 건너뛸 화소도 같이 resolve하면 ④와 같고(안전한 쪽), 타일 안의 필요한 화소를 건너뛰면 jitter 흔들림이 생긴다(위험). 타일 확장은 안전 쪽 확장만 쓴다.
   - 시험 방법: ERSP의 선택 조건은 그대로 두고, 선택 마스크를 2×2, 4×4, 8×4로 팽창한 변형을 같은 하니스에서 각각 구현해 neighborhood 패스 시간과 PSNR만 비교(마스크 생성은 별도 패스이므로 그 패스 비용을 따로 잰다). 인계 6절 "edge 패스에서 경계 근처 마스크 작성(N)", "화면 전체 마스크 compute(Direct)"와 마스크를 어디서 만드는지가 다르다(pixel shader 저해상도 패스는 시도 전).
   - 근거: T6-04, T6-07, T6-09, T6-16, T6-17

2. **depth로 camera velocity 재구성하기: jitter 제거 점검 후 재시도**
   - 바뀌는 비용 요소: camera velocity 패스(약 25 µs). 이동 구간만(정지 구간은 이미 생략).
   - 예상 방향과 근거: UE4는 움직이는 물체만 velocity를 저장하고 나머지는 TAA 패스에서 depth와 이전/현재 view-projection 행렬로 즉석에서 재구성한다(T6-08). Karis는 재투영 때 jitter를 제거해야 한다고 명시한다(T6-12). 우리 552da4a는 이동 프레임에서 ④와 최대 78단계 달랐다는 이유로 멈췄는데, 원인이 jitter 오프셋을 depth 위치와 행렬에 일관되게 넣지 않은 것인지, 보간 끝자리 차이인지 문헌만으로는 알 수 없다. 이 항목은 인계 문서 6절과 겹칠 수 있으나 탈락 사유가 품질 차이이고 원인 분석 기록이 문서에 없어 후보로 둔다. 속도 패스 −25 µs, neighborhood에 depth 읽기 1회(+약 2.5 µs)와 ALU가 더해져 이동 구간 순이득 약 15~20 µs로 추정(FR 기준, 추정).
   - ④ 품질 위험: 이전 프레임 depth가 아니라 현재 depth로 이전 위치를 계산하므로 움직이는 물체에서는 velocity가 틀린다. 카메라 velocity만 쓰는 ④도 같은 한계가 있어 ④와 같은 범위로 비교할 수 있다. ④와 바이트 단위 차이를 허용 범위 안으로 맞추는 것이 관건.
   - 시험 방법: 552da4a의 차이 화소를 jitter 제거 전후로 나누어 차이 분포를 비교(구현 변경 전에 분석만). 그 뒤 수정 변형을 FR 위에서 이동 시간 측정.
   - 근거: T6-08, T6-12, T6-03

3. **velocity 크기가 큰 화소는 history 읽기 생략(이동 구간)**
   - 바뀌는 비용 요소: resolve(또는 FR neighborhood)의 history 읽기. 이동 구간만.
   - 예상 방향과 근거: Wronski(T6-14)는 약 2화소/프레임보다 빠르면 history를 섞지 않고, Sousa(T6-18)와 SMAA 참조 구현(T6-02)은 velocity 크기로 가중을 줄이거나 끈다. velocity는 이미 읽으므로 "history를 읽지 않고도" 판정 가능한 현재 프레임 정보이다. 줄어드는 비용은 history 1 texel(약 2.5 µs 이하, 추정)로 작아 이득은 이동 구간 최대 몇 µs 수준일 것으로 추정.
   - ④ 품질 위험: SMAA의 weight는 카메라가 균일하게 움직이면 velocity 차가 작아 0.5로 유지되므로 history가 살아 있다. 빠른 이동에서 history를 끄면 T2x의 이동 중 supersampling 이득을 잃는다(T6-02의 SCALE 설명). 인계 6절의 O-ERSC(카메라 velocity만 쓰는 이동 잔상 검사, 이동 PSNR 손실)와 겹칠 가능성이 크다.
   - 시험 방법: 이동 구간에서 velocity 크기 분포(화소 비율)만 먼저 측정해 history 읽기 생략 가능한 화소 비율의 상한을 본다. 분포가 작으면 중단.
   - 근거: T6-02, T6-14, T6-18

4. **jitter 해소와 장기 filter의 분리(Filmic SMAA 구조)에서 "temporal edge만 처리"를 적용하는 위치 점검**
   - 바뀌는 비용 요소: 우리에겐 장기 지수 history가 없으므로 직접 해당하지 않음. Filmic SMAA는 jitter resolve(N, N−1, 색 비교는 N−2)를 전 화소에 하고 temporal filter만 temporal contrast 문턱 이하를 건너뛰며 deferred queue로 소비한다(T6-03). 즉 문헌의 건너뛰기는 jitter 해소 단계가 아니라 그 뒤 단계에만 있다.
   - 의미: 핵심 질문의 한 답. 이 구조에서도 jitter resolve 자체는 화면 전체에서 도는 비용으로 남는다. 따라서 문헌 근거로는 "jitter를 켠 채 jitter resolve를 건너뛰는" 사례를 확보하지 못했다.
   - 시험 방법: 없음(정보 항목).
   - 근거: T6-03, T6-12, T6-13

5. **같은 위상 비교의 읽기를 휘도 한 채널의 2×2 Gather로 대체(Filmic color weighting)**
   - 바뀌는 비용 요소: ERSP의 같은 위상 색 비교(정지 +2.9~5.2 µs). 정지/이동.
   - 예상 방향과 근거: Filmic SMAA는 프레임마다 휘도를 저장하고 2×2 블록을 Gather로 비교해 읽기를 18개에서 2개로 줄였다(T6-03). 우리 비교는 sRGB 3채널 1.5/255 문턱이라 휘도 한 채널로 바꾸면 판정이 달라진다. 추가로 휘도 R8 쓰기가 늘어 순이득이 거의 없을 것으로 추정(읽기 감소 약 1~2 µs 대 쓰기 증가 같은 규모). 인계 6절 "경계 선택 Gather(G)"가 이동 +6.5~7.5 µs 손해였으므로 Gather가 우리 GPU에서 불리할 가능성이 이미 확인되어 있다.
   - 평가: 우선순위 낮음.
   - 근거: T6-03

가장 쓸 만한 순서는 1, 2, 3이다.

## 확인 못 한 출처
- Mark, McMillan, Bishop, "Post-Rendering 3D Warping", I3D 1997, pp. 7-16(서지는 DBLP 검색 결과로만 확인): 본문을 열지 못했다. typeset.io / scispace.com 링크는 빈 내용을 돌려주었고 ACM 쪽은 접근 거부. 본문 미확인이라 출처에 넣지 않았다.
- Walter, Drettakis, Parker, "Interactive Rendering using the Render Cache", Eurographics Workshop on Rendering 1999 (DOI 10.2312/EGWR/EGWR99/019-030, 서지는 검색 결과로만 확인): Cornell 저자 페이지와 Eurographics 디지털 라이브러리 연결 시간 초과, academia.edu는 403. 본문 미확인.
- Scherzer 외, "Temporal Coherence Methods in Real-Time Rendering", CGF 31(8) 2012 (STAR): Eurographics 디지털 라이브러리와 TU Wien 페이지가 시간 초과. 같은 저자들의 Eurographics 2011 STAR(T6-17)와 SIGGRAPH Asia 2010 강의 노트(T6-07)는 읽음.
- Pedersen, "Temporal Reprojection Anti-Aliasing in INSIDE", GDC 2016: GDC Vault 페이지는 로그인/접근 제한, 슬라이드 PDF를 찾지 못함. 본문 미확인.
- Lottes, TSSAA 블로그(2011): 알려진 주소가 404, 검색에서도 원문을 찾지 못함. 미확인.
- Jimenez, "Dynamic Temporal Antialiasing and Upsampling in Call of Duty" (SIGGRAPH 2017 Advances): Activision PDF 내려받기와 WebFetch 모두 시간 초과. 이번 조사에서 읽지 못했다(Filmic SMAA 슬라이드 T6-03만 읽음).
- AMD FidelityFX Super Resolution 2 문서(https://gpuopen.com/manuals/fsr_sdk/techniques/super-resolution-temporal/): 열었으나 패스별 시간이 없고 전체 시간 표만 있다(1080p 업스케일 총 시간 예: RX 6800 XT 품질 모드 0.3 ms 표기, 반올림 0.1 ms). 브리프의 조건(패스별 수치)에 맞지 않아 출처 수에 넣지 않았다. 내부 패스 구성 설명도 이 페이지에 없었다.
- Qualcomm Adreno의 TAA 패스 시간: 공식 자료에서 TAA 단독 시간을 찾지 못했다. 관련 확인은 SGSR2 블로그(T6-16)뿐. SGSR2 공개 소스의 v2 셰이더 파일은 열지 못했다.
- Yang 외 2009의 supplemental(https://www.hhoppe.com/supersample_supplemental.pdf), Intel TSCMAA 코드 샘플, FSR2/XeSS/DLSS의 내부 패스별 시간: 이번 주제 범위에서 시도하지 않음 또는 패스별 수치를 못 찾음.
- SMAA 논문(T6-01)에는 "1TX/2TX"라는 용어가 없다. 1TX는 Sousa 2013(CryENGINE3 Graphics Gems)의 SMAA 1TX를 Jimenez 슬라이드(T6-03)가 인용한 것이며, 원문 Sousa 2013은 열지 못했다.
