# 주제 1: velocity 비용

범위: static 화소의 camera velocity를 별도 velocity 패스 없이 depth와 이전 view-projection 행렬로 TAA/resolve 셰이더 안에서 구하는 방법, velocity 버퍼 생략·축소·dilation, 물체 velocity만 따로 그리는 방법, 그 비용과 정밀도.

### T1-01 AMD FidelityFX Super Resolution 2 (FSR2) 소스와 SDK 문서: Reconstruct & Dilate, Depth Clip
- 서지: AMD GPUOpen / FidelityFX-FSR2 `src/ffx-fsr2-api/shaders/ffx_fsr2_reconstruct_dilated_velocity_and_previous_depth.h`, `ffx_fsr2_reconstruct_previous_depth_pass.hlsl` / https://raw.githubusercontent.com/GPUOpen-Effects/FidelityFX-FSR2/master/src/ffx-fsr2-api/shaders/ffx_fsr2_reconstruct_dilated_velocity_and_previous_depth.h ; 문서 https://gpuopen.com/manuals/fidelityfx_sdk/techniques/super-resolution-temporal/ ; 성능표 https://gpuopen.com/fidelityfx-super-resolution-2/
- 종류: 소스 + 문서
- 확인 범위: 소스 파일 2개(위 경로), SDK 문서의 Motion vectors, Reconstruct & dilate, Depth clip 절, 공식 소개 페이지의 성능 절
- 핵심: FSR2는 애플리케이션이 준 motion vector 버퍼를 그대로 쓰고, 별도 compute 패스에서 화소마다 3x3 이웃의 depth 중 카메라에 가장 가까운 것을 찾아 그 화소의 depth와 motion vector를 가져온다(dilation). 그 dilated vector로 현재 depth를 이전 프레임 좌표에 scatter해(atomic Min/Max) "이전 depth"를 복원하고, 이것을 현재 depth와 비교해 가림 해제(disocclusion) mask를 만든다. 0.1 화소 이하의 motion vector는 0으로 잘라 서브픽셀 흔들림을 막는다. 문서는 motion vector를 내부에서 16비트로 저장하는 경우가 많아 입력 정밀도를 높여도 이득이 없다고 적는다. velocity를 depth에서 새로 계산하는 경로는 없다(velocity는 입력).
- 비용 정보: 패스별 시간은 원문에 없음. 전체 FSR2 상한(자동 노출 포함, sharpening 제외, Quality 모드): 1080p 출력에서 RX 6800XT < 0.3 ms, RX 6700XT < 0.5 ms, RX 5700XT < 0.6 ms (공식 소개 페이지, Ryzen 9 5900X, DX12).
- 우리 파이프라인과의 관계: velocity 비용. dilation 패스가 velocity 생성과 분리된 별도 패스라는 점은, 우리가 velocity 패스(약 25 µs)를 줄이려는 방향과 반대 구조다. FSR2는 velocity를 줄이는 쪽이 아니라 입력으로 받는 쪽이므로 비용 절감 근거로는 쓸 수 없고, 정밀도 측면(16비트 저장, 0.1화소 절단)만 참고가 된다. 이동/정지 구간 모두.
- 이미 시험했는지: 아니오 (dilation 자체는 인계 문서에 없음)
- 이전 조사: 없음

### T1-02 Playdead, INSIDE의 temporal reprojection anti-aliasing 공개 소스 (Unity)
- 서지: Playdead / playdeadgames/temporal (Pedersen, GDC 2016 "Temporal Reprojection Anti-Aliasing in INSIDE"의 공개 구현) / https://github.com/playdeadgames/temporal (`Assets/Shaders/VelocityBuffer.shader`, `Assets/Scripts/VelocityBuffer.cs`, `Assets/Shaders/TemporalReprojection.shader`)
- 종류: 소스
- 확인 범위: 위 세 파일과 README
- 핵심: velocity 버퍼를 두 부분으로 만든다. 패스 0은 화면 전체 quad로, 화소마다 depth를 읽어 세계 좌표를 복원하고 이전 프레임 view-projection으로 다시 투영해 UV 차이를 쓴다(static 화소의 camera velocity를 depth와 행렬만으로 구함). 그 뒤 `VelocityBufferTag`가 붙은 움직이는 메시만 따로 그려(패스 1, 2) 물체 velocity를 덮어쓴다. 물체 쪽은 현재/이전 행렬로 정점을 변환해 NDC 차이를 내고, scene depth와 상수 bias 0.03으로 비교해 보이는 화소에만 쓴다. 이 구조는 우리 ④의 "camera velocity 전체 패스 + 물체 velocity 별도 그리기"와 같다. resolve 쪽은 `USE_DILATION`일 때 3x3 이웃 중 depth가 가장 가까운 화소 위치에서 velocity를 읽는다(소스 주석이 이 방식을 "good"으로 분류). velocity 버퍼는 half 정밀도, 렌더 타깃은 RGFloat(PS4는 RGHalf), point 필터.
- 비용 정보: 원문에 ms 수치 없음. README는 skinned mesh 태깅이 비싸다고만 적음.
- 우리 파이프라인과의 관계: velocity 패스 그대로의 선례. camera velocity를 resolve 안에서 depth로 계산하는 변형은 이 소스에 없고, 별도 풀스크린 패스로 둔다. RGHalf로 낮춘 점은 우리 velocity 포맷 비교에 참고가 된다. 이동/정지 구간 모두.
- 이미 시험했는지: 아니오 (정지 프레임 velocity 생략은 FR 등에서 시험됨, 이 소스에는 그런 생략이 없음)
- 이전 조사: 없음

### T1-03 Nehab, Sander, Lawrence, Tatarchuk, Isidoro, "Accelerating Real-Time Shading with Reverse Reprojection Caching", Graphics Hardware 2007
- 서지: Diego Nehab, Pedro V. Sander, Jason Lawrence, Natalya Tatarchuk, John R. Isidoro / Accelerating Real-Time Shading with Reverse Reprojection Caching / Graphics Hardware (EGGH) 2007 / DOI 10.2312/EGGH/EGGH07/025-036 / https://gfx.cs.princeton.edu/pubs/Nehab_2007_ARS/NehEtAl07.pdf
- 종류: 논문
- 확인 범위: 본문 전체(PDF 텍스트 추출로 3.1~3.5절 정독, 나머지는 훑음)
- 핵심: 이전 프레임에서 한 화소의 위치를 구하는 비용을 화소 단계가 아니라 정점 단계로 옮긴다. 정점 셰이더가 현재와 이전 행렬로 정점을 둘 다 투영해 이전 프레임의 동차 좌표 (x,y,z,w)를 속성으로 내보내면, 하드웨어의 perspective-correct 보간이 화소마다 이전 위치를 주고 화소 셰이더는 w로 나누기만 한다. 캐시 적중 판정은 재투영한 depth를 이전 프레임 depth 버퍼 값과 비교하고(허용 오차 ε은 가장 작은 Z-buffer 증가분, 이전 depth는 bilinear 보간), 정점 속성이 되는 이전 좌표는 지오메트리를 두 번 변환하는 값을 치른다. depth 버퍼에서 화소별로 4x4 행렬을 곱하는 방식(전체 화면 패스)은 다루지 않는다.
- 비용 정보: 화소 단계 추가 비용은 나눗셈 1회와 텍스처 읽기 2회(depth, payload)라고 적음. velocity 계산 시간(ms)은 원문에 없음. 응용 시험 결과는 fps로만 있음(예: 스테레오 렌더링 28fps→44fps, 57% 증가. GPU는 원문 표기를 따로 확인하지 않았다).
- 우리 파이프라인과의 관계: velocity 비용. "이전 위치를 화소 셰이더에서 depth로 다시 구하는 대신 래스터라이저 보간으로 얻는다"는 구조의 원전이다. 우리 19번(edge 패스에서 camera velocity 계산)과 552da4a(neighborhood에서 depth로 계산)가 보간 끝자리 차이로 출력이 어긋난 문제와 직접 관련된다. 이 논문은 정점 보간 방식이 화소 셰이더 재투영과 정밀도가 다름을 전제하며, 우리 화면 전체 패스(depth 기반)와는 다른 설계다. 이동 구간.
- 이미 시험했는지: 부분적으로 겹침(19번 `experiment/case19-velocity-edge-merge` fff1a36, 552da4a는 depth 재투영 쪽)
- 이전 조사: 없음

### T1-04 Salvi, "An Excursion in Temporal Supersampling", GDC 2016 (NVIDIA)
- 서지: Marco Salvi(NVIDIA) / 파일 제목 "msalvi temporal supersampling" (슬라이드 제목은 이미지라 확인 못 함; 파일에서 저자 Jennifer Hohn이 메타데이터로 나옴) / GDC 2016 / https://developer.download.nvidia.com/gameworks/events/GDC2016/msalvi_temporal_supersampling.pdf
- 종류: 발표
- 확인 범위: 일부(슬라이드 56장 중 발표자 노트가 텍스트로 들어 있는 슬라이드, 특히 41~46번. 슬라이드 본문은 이미지라 읽지 못함)
- 핵심: 한 화소가 서로 다른 속도로 움직이는 요소를 겹쳐 담을 때 화소 중심의 (0) velocity를 쓰면 움직이는 특징을 놓친다. 그래서 3x3 이웃 중 가장 긴 motion vector를 골라 필터 중심에 적용한다는 최대 velocity 방식의 dilation을 설명한다. MSAA/SSAA를 쓸 때도 먼저 velocity를 가장 긴 것으로 resolve해 TAA 비용이 샘플 수에 의존하지 않게 하라고 한다.
- 비용 정보: 원문에 없음
- 우리 파이프라인과의 관계: velocity 패스 자체의 비용은 아니고, velocity를 읽는 쪽(neighborhood/resolve)에서의 dilation 선택지(가장 긴 vector 대 가장 가까운 depth)를 보여 준다. 이동 구간. 비용을 줄이는 방향은 아님.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T1-05 Epic Games, "Temporal Super Resolution in Unreal Engine" 문서와 UE velocity pass 관련 공개 자료
- 서지: Epic Games / Temporal Super Resolution in Unreal Engine / UE 문서 / https://dev.epicgames.com/documentation/unreal-engine/temporal-super-resolution-in-unreal-engine ; 보조: r.VelocityOutputPass cvar 위키 https://indxzero.github.io/ue544cvarwiki/articles/r.velocityoutputpass , AMD GPUOpen "AMD FSR 2 UE plugin enhancements part 1" https://gpuopen.com/learn/fsr-2-1-unreal-engine-plugin-part1/
- 종류: 문서
- 확인 범위: Epic 문서는 첫 100,000자(요청한 속도·비용 절 포함), cvar 위키와 AMD 글은 본문 전체. UE 엔진 소스(`PostProcessTemporalAA.usf`, `VelocityCommon.ush` 등)는 공개 저장소가 인증이 필요해 열지 못함(아래 "확인 못 한 출처").
- 핵심: TSR은 불투명 지오메트리를 motion vector로 재투영하므로 velocity가 틀리면 ghosting이 난다. DilateVelocity 패스가 따로 있고, reprojection field는 depth에서 얻은 값으로 반 화소 dilation과 화소별 2x2 Jacobian을 만든다. AMD 글은 UE 5.0 이하에서 Static 이동성 객체의 motion vector를 최적화로 건너뛴다고 쓰고, UE 5.1 이후 velocity 출력 위치를 `r.VelocityOutputPass`로 고른다고 쓴다. 이 cvar는 0(depth 패스에서), 1(base pass에서 GBuffer 타깃 추가), 2(base pass 뒤)를 고르며 기본값은 0(5.4.4 cvar 위키 기준). AMD 글은 base pass에서 쓰는 쪽이 FSR 2에 낫다고 하는데 위키의 기본값 0과 어긋나, 엔진 버전에 따른 차이로 보인다(소스로 확인 못 함).
- 비용 정보: velocity 패스 시간은 원문에 없음. TSR 전체는 Valley of the Ancient 뷰포트 GPU에서 화면 비율 100에서 약 0.79 ms, 50에서 약 0.43 ms(GPU 모델·해상도 원문 미표기), Fortnite 챕터4 PS5/Xbox Series X에서 effective 비용 약 1.5 ms. 포럼 글 하나는 velocity 끄기가 렌더 스레드 0.5 ms 이상이라고 적음(개인 측정).
- 우리 파이프라인과의 관계: velocity 비용. Epic 문서와 AMD 글 모두 "움직인 물체만 velocity를 쓰고 나머지는 depth에서 복원한다"고는 적지 않는다. 그 내용은 Epic 직원이 아닌 포럼 사용자 한 명의 답글("움직인 movable 객체만 velocity 패스에 쓴다", 2021)과, AMD 글의 "UE 5.0 이하는 Static 객체 motion vector를 건너뜀"으로만 뒷받침되며, 정적 화소를 depth로 재투영하는 코드는 엔진 소스로 확인하지 못했다. 정지 프레임에서의 velocity 처리는 원문에 없음.
- 이미 시험했는지: 물체 velocity 별도(197a4b5)와 개념이 같음
- 이전 조사: 없음

### T1-06 Unity URP / HDRP 문서: Motion vectors (camera 전체 화면 패스 + 물체별 패스)
- 서지: Unity Technologies / "Motion vectors in URP" (Unity 6.7 manual) https://docs.unity.com/en-us/engine/current/manual/cameras/urp/motion-vectors/motion-vectors ; URP 16.0 매뉴얼 https://docs.unity3d.com/Packages/com.unity.render-pipelines.universal@16.0/manual/features/motion-vectors.html ; "Motion vectors in HDRP" https://docs.unity3d.com/Packages/hdrp/manual/Motion-Vectors.html
- 종류: 문서
- 확인 범위: 위 세 페이지 본문 전체
- 핵심: URP는 camera motion vector를 "전체 화면 패스 하나"로 만든다. depth 버퍼와 현재/이전 프레임 카메라 행렬로 각 화소의 3D 위치와 카메라 이동을 구하고, RG 전체 화면 텍스처에 쓴다. 이 패스 비용은 장면 복잡도와 무관하게 프레임당 고정이라고 적는다. 물체 motion은 그 위에 "움직이는/애니메이션 되는 렌더러만" 따로 그리는 패스로 더한다. 모델 행렬이 프레임 사이 달라지거나 skeletal animation이 있을 때만 물체 패스를 돌리고, 정지한 물체는 camera 패스 결과로 충분하다고 설명한다. Force No Motion은 매 프레임 물체 패스를 돌려 camera 벡터를 0으로 덮는다. HDRP는 같은 구조를 두 단계로 적는다: 물체 vector를 먼저 쓰고, 쓰이지 않은 화소를 camera vector로 채운다. 이 카메라 패스가 TAA 안에 합쳐지는지는 문서에 없다.
- 비용 정보: 수치(ms) 원문에 없음. "camera 패스는 프레임당 고정 비용, 물체 패스는 움직이는 물체 수·복잡도에 비례"라는 정성 서술만 있음.
- 우리 파이프라인과의 관계: velocity 비용. 우리 ④의 구조(camera velocity 전체 패스 + 물체 velocity 별도)와 같은 설계가 두 엔진의 기본값임을 보여 준다. camera 패스를 없애는 방법은 문서에 없고, 고정 비용으로 받아들인다. "물체 패스는 움직인 물체만"이라는 점은 우리 O-ERSP-OV의 강체 물체 velocity와 같은 방향이다. 이동/정지 구간 모두(정지 프레임에서 camera 패스를 건너뛴다는 기술은 문서에 없음).
- 이미 시험했는지: 물체 velocity 별도(197a4b5)와 같은 개념. 정지 프레임 camera velocity 생략은 FR, ERDB, ERSP, Swap에서 이미 사용
- 이전 조사: 없음

### T1-07 Intel XeSS-SR Developer Guide 2.0: 모션 벡터 요구사항과 dilation
- 서지: Intel / Intel XeSS Super Resolution (XeSS-SR) Developer Guide 2.0 / Intel Developer Articles / https://www.intel.com/content/www/us/en/developer/articles/technical/xess-sr-developer-guide.html
- 종류: 문서
- 확인 범위: 본문 전체(모션 벡터, 깊이, jitter, 디버깅 절)
- 핵심: XeSS-SR는 motion vector를 화면 이동량(화소 단위, jitter 제외, R16G16_FLOAT)으로 받는다. 기본은 입력 해상도의 dilate 안 된 벡터이고, 이 경우 XeSS가 depth를 이용해 내부에서 업샘플링과 dilation을 한다. 목표 해상도 벡터를 쓰려면 앱이 직접 dilate해야 하며, 예로 3x3 이웃에서 가장 앞쪽 표면의 motion을 고르는 것을 든다. fp16 velocity 버퍼를 권장한다. 흥미로운 문장은 camera velocity를 TAA 셰이더 안에서 계산하는 엔진은 물체 velocity와 합치기 위한 추가 패스가 필요하며, 이 경우 목표 해상도 벡터가 맞을 수 있다는 것이다(합치기를 목표 해상도에서 돌릴 수 있어서).
- 비용 정보: 원문에 없음
- 우리 파이프라인과의 관계: velocity 비용과 정밀도. 한 상용 SDK가 "카메라 velocity를 TAA 셰이더에서 구하면 물체 velocity 합치기용 추가 패스가 든다"고 명시하고 있다. 우리 O-ERSP-OV는 물체 velocity를 따로 그린 뒤 camera velocity와 합치는 구조인데, 화면 전체 합치기 패스를 두는 것은 비용이 되므로 이 문장은 우리 구조와 같은 문제를 가리킨다. fp16 권장은 우리 velocity 포맷에 참고. 이동 구간.
- 이미 시험했는지: 아니오 (552da4a의 depth 기반 계산은 합치는 패스를 두지 않은 쪽이라 이 문장과 반대 방향)
- 이전 조사: 없음

### T1-08 Wronski, "Temporal supersampling and antialiasing" (블로그, 2014)
- 서지: Bart Wronski / Temporal supersampling and antialiasing / 블로그 bartwronski.com, 2014-03-15 / https://bartwronski.com/2014/03/15/temporal-supersampling-and-antialiasing/
- 종류: 블로그
- 확인 범위: 본문 전체
- 핵심: Assassin's Creed IV 등에서 쓴 TAA 구현 경험담이다. motion vector는 물체 motion blur용과 같은 것을 쓰는데, TAA는 "모든 물체에 대해 화소 단위로 정확"해야 해서 cloth, ocean, 절차적 식물 움직임, skinning 순간이동이 문제가 됐고 고치는 데 1~2주가 걸렸다고 한다. MRT 추가 render target이 필요할 수 있으니 정적 물체와 camera만의 벡터는 쓰기를 건너뛰도록 배치하라고 제안한다. 8비트 velocity는 문턱을 맞추기 어려워 16비트와 비교하라고 한다. 약 2화소/프레임 넘게 움직이는 화소는 blending을 끈다. depth로 reprojection하는 내용은 없다.
- 비용 정보: 기술 자체는 성능상 거의 공짜라고 적음(수치 없음).
- 우리 파이프라인과의 관계: velocity 정밀도(8비트 대 16비트)와 움직임 크기 기준 blending 제한. 정지/이동 구간 판정과는 무관.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T1-09 Jimenez, Echevarria, Sousa, Gutierrez, "SMAA: Enhanced Subpixel Morphological Antialiasing", CGF 31(2) (Eurographics 2012)
- 서지: Jorge Jimenez, Jose I. Echevarria, Tiago Sousa, Diego Gutierrez / SMAA: Enhanced Subpixel Morphological Antialiasing / Computer Graphics Forum (Eurographics 2012) / https://www.iryoku.com/smaa/downloads/SMAA-Enhanced-Subpixel-Morphological-Antialiasing.pdf
- 종류: 논문
- 확인 범위: 4.4절(Temporal reprojection), 5절(결과), 표 1 (PDF 텍스트 추출로 확인). 나머지 절은 훑음.
- 핵심: SMAA T2x의 reprojection은 이전 프레임을 velocity로 재투영한 뒤, 현재와 이전 velocity의 크기 차이로 이전 샘플의 가중치 w를 줄인다(w = 0.5·max(0, 1−K·√|‖vc‖−‖vp‖|), K=30). 문제는 morphological AA가 물체 실루엣의 두 쪽 화소를 섞는데 velocity map은 여전히 aliased라서 섞인 화소에 velocity가 전파되지 않고 물체 뒤에 흔적이 남는 것이다. 해법은 velocity 버퍼에도 SMAA를 적용해 전파시키는 것인데, 이를 위해 velocity 크기(module)를 color 버퍼의 알파 채널에 거칠게 저장해 SMAA가 "공짜로" 처리하게 한다. 즉 velocity를 별도 패스로 처리하지 않고 SMAA의 입력에 실어 보낸다.
- 비용 정보: 1080p, GTX 470에서 평균 SMAA 1x 1.02 ms, T2x 1.32 ms, S2x 2.04 ms, 4x 2.34 ms(resolve 포함). velocity 생성 시간은 원문에 없음.
- 우리 파이프라인과의 관계: velocity 비용. 우리 19번(edge 패스에서 camera velocity 계산)과 같은 쪽의 선례다. 이 논문은 velocity를 color 알파에 실어 SMAA 패스로 흘려 보내 처리하는 방식(velocity를 위한 별도 패스 대신 기존 패스의 채널 활용)이다. 이동 구간. 다만 우리 SMAA T2x-R의 ④는 이 논문의 velocity 가중치(식 6)와 같은 계열이다.
- 이미 시험했는지: 부분적으로 겹침(19번 `experiment/case19-velocity-edge-merge` fff1a36: edge 패스에서 velocity 계산)
- 이전 조사: 있음(Jimenez 외 SMAA CGF 2012, 본문 미확인이었음). 이번에 4.4절, 5절을 읽었다.

### T1-10 Yang, Nehab, Sander, Sitthi-amorn, Lawrence, Hoppe, "Amortized Supersampling", ACM TOG (SIGGRAPH Asia) 2009
- 서지: Lei Yang, Diego Nehab, Pedro V. Sander, Pitchaya Sitthi-amorn, Jason Lawrence, Hugues Hoppe / Amortized Supersampling / ACM Transactions on Graphics 28(5), SIGGRAPH Asia 2009 / DOI 10.1145/1618452.1618481 / https://hhoppe.com/supersample.pdf
- 종류: 논문
- 확인 범위: 3절 reprojection 복습, 블러 분석(fractional velocity), 구현 절 (PDF 텍스트 추출). 나머지 절은 훑음.
- 핵심: 재투영은 Nehab 2007처럼 정점 프로그램과 interpolator로 얻은 이전 프레임의 clip-space 위치를 쓰고, 재투영 depth가 이전 depth를 bilinear로 읽은 값과 허용오차 안에 있어야 대응으로 본다. 이 논문의 핵심 분석은 재투영 위치의 소수 부분(fractional velocity)이 bilinear 보간 때문에 누적 흐림을 만든다는 것으로, 보간 흐림이 분산 식(11)에 v(1−v) 꼴로 들어간다. 화소 중심에 정확히 맞지 않는 velocity가 정밀도와 흐림 문제로 이어진다는 근거다. 해법은 2배 해상도의 서브픽셀 버퍼 4개로 보간 흐림을 줄이는 것이다.
- 비용 정보: 해상도 1024×768에서 "No AA 140fps, 단순 jittered reprojection 88fps, 4×4 SS 11fps, 제안 방식 63~64fps"(원문 그림 1, GPU 모델은 원문에서 확인 못 함).
- 우리 파이프라인과의 관계: velocity 정밀도. 우리 552da4a에서 depth 재투영 velocity가 이동 프레임에서 최대 78단계 다르게 나온 원인 후보 중 "보간 위치와 소수 부분 처리"는 이 논문이 다루는 문제와 같은 종류다. 다만 이 논문은 정점 보간 기반이고 우리 경우의 4x4 행렬 곱 정밀도를 직접 다루지는 않는다. 이동 구간.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T1-11 Jimenez 외, "Filtering Approaches for Real-Time Anti-Aliasing", SIGGRAPH 2011 Course Notes (Crytek 절)
- 서지: Jorge Jimenez, Diego Gutierrez, Jason Yang, Alexander Reshetov, Pete Demoreuille, Tobias Berghoff, Cedric Perthuis, Henry Yu, Morgan McGuire, Timothy Lottes, Hugh Malan, Emil Persson, Dmitry Andreev, Tiago Sousa / Filtering Approaches for Real-Time Anti-Aliasing / SIGGRAPH 2011 Courses (연도는 SMAA 논문 참고문헌 서지로 확인, 문서 본문에는 연도 표기를 확인 못 함) / https://www.iryoku.com/aacourse/downloads/Filtering-Approaches-for-Real-Time-Anti-Aliasing.pdf
- 종류: 발표(강의 노트)
- 확인 범위: 일부(14절 "Anti-Aliasing Methods in CryENGINE 3.0"과 서문의 시간적 필터 소개)
- 핵심: CryENGINE 3의 시간적 AA는 화면 공간 velocity를 "이전 프레임의 화소(또는 정점) 세계 좌표를 화면에 투영한 값과 현재 위치의 차"로 계산한다고 적고, 서브픽셀 jitter를 매 프레임 바꿔 이전 프레임의 서브샘플을 velocity로 가져와 depth, velocity, 색에 따라 선택적으로 섞는다. 2x SSAA 상당이며 비용은 PS3/X360 720p에서 1 ms, PC 1080p에서 0.2 ms라고 한다(PC GPU 모델은 원문에 없음).
- 비용 정보: 위와 같음(PC 1080p 0.2 ms, 전체 temporal AA 합계. velocity 패스 단독 수치는 원문에 없음)
- 우리 파이프라인과의 관계: velocity 비용과 구조의 오래된 선례. velocity 정의가 "화소 세계 좌표를 이전 행렬로 재투영한 차"라는 점만 확인된다. 이동/정지 구간 구분은 없음.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T1-12 Kim, "Temporally Stable Conservative Morphological Anti-Aliasing (TSCMAA)", Intel Developer Zone Code Sample (2017)
- 서지: Sungye Kim(Intel) / Temporally Stable Conservative Morphological Anti-Aliasing (TSCMAA): An anti-aliasing technique to provide better temporal stability and performance workaround for virtual reality applications / Intel Developer Zone Code Sample v1, 2017-04 / https://www.intel.com/content/dam/develop/external/us/en/documents/tscmaa-codesample-v1.pdf
- 종류: 문서
- 확인 범위: 문서 전체(11쪽, PDF 텍스트 추출). 저장소의 셰이더 소스는 열지 못함.
- 핵심: history 화소를 찾는 방법이 "현재 프레임의 view와 projection으로 depth 기반 텍스처 좌표를 재투영"하는 것이다. 즉 별도의 velocity 버퍼나 패스가 문서에 없고, 이전 위치를 TAA 셰이더 안에서 depth와 행렬로 직접 구한다. 재투영한 위치는 5탭 Catmull-Rom 근사 bicubic으로 history를 읽는다. 움직이는 물체의 잔상은 물체 velocity가 아니라 YCoCg 공간 variance clipping으로 막는다. TAA는 CMAA가 고른 edge 후보 화소에만 돌고 blend 가중치는 0.8이며 나머지 화소는 CMAA 결과를 그대로 쓴다(가중치 0과 같다고 문서가 적음).
- 비용 정보: 1280×1280/눈, Intel HD Graphics 630(1150 MHz)에서 MSAA4x 품질에 약 40% 적은 비용, MSAA2x와 같은 성능. 패스별 µs 수치와 velocity 계산 비용은 원문에 없음. 해상도 1280×1280에서 2K×2K로 가면 TSCMAA 시간이 1.59배.
- 우리 파이프라인과의 관계: velocity 비용. 인계 문서의 질문 "TSCMAA를 본뜬 선택 방식"에서, 원본이 velocity 패스 없이 depth 재투영만 쓴다는 확인이다. 다만 이 문서에는 물체 velocity가 없고 정지 프레임 처리에 대한 서술도 없으므로, 우리 ④처럼 물체 velocity까지 필요한 구성에서는 그대로 쓸 수 없다. 이동/정지 구간 구분 없음.
- 이미 시험했는지: 아니오 (depth 재투영을 neighborhood에서 하는 변형은 552da4a와 같은 방향)
- 이전 조사: 있음(Intel TSCMAA code sample, 본문 미확인이었음). 이번에 본문을 읽었다.

### T1-13 Mcferron, Lake, "Checkerboard Rendering for Real-Time Upscaling on Intel Integrated Graphics", Intel (2018)
- 서지: Trapper McFerron, Adam Lake / Checkerboard Rendering for Real-Time Upscaling on Intel Integrated Graphics / Intel 백서, 2018-08-09 / https://www.intel.com/content/dam/develop/external/us/en/documents/checkerboard-rendering-for-real-time-upscaling-on-intel-integrated-graphics.pdf
- 종류: 문서
- 확인 범위: "Shading in Motion" 절과 성능 결과 절(PDF 텍스트 추출), 나머지는 훑음. 저자 이름은 PDF 표지 텍스트에서 "Trapper Mcferron and Adam Lake"로 확인(철자는 원문 표기).
- 핵심: 샘플 코드에서 motion vector를 depth 버퍼에서 직접 구한다고 쓰고, 이 방식은 정적 물체에만 맞다고 명시한다. 실제 게임은 동적 물체의 motion vector를 제공해야 하는데, 이전 프레임 N−1 화소에 필요한 motion vector는 현재 프레임 N에서 렌더되지 않았다는 문제가 있어 두 가지 해법을 제안한다. (1) 주변 N 프레임 vector로 외삽, (2) N−1의 jitter 뷰포트로 motion vector 패스를 한 번 더 돌린다. 엔진에 object ID가 있으면 동적 물체만 이 패스에 제출하고, 일치하는 ID에서는 그 velocity를, 나머지는 depth에서 구하도록 한다.
- 비용 정보: 1080p, Intel Iris Pro Graphics 580에서 CBR이 움직임이 1/4 해상도 texel 이하인 장면에서 프레임 시간을 약 5 ms 줄이고, 움직임이 큰 장면에서 ASO 15%, CSO 12% 성능 향상(전체 프레임 시간 기준, velocity 비용 단독 수치는 원문에 없음).
- 우리 파이프라인과의 관계: velocity 비용. "정적 화소는 depth에서, 동적 물체만 object ID로 구분해 별도 velocity"라는 구조의 명시적 선례다. 우리 O-ERSP-OV(강체 물체 velocity)와 같은 분업이다. 정지/이동 구간의 비용 비교는 원문에 없음.
- 이미 시험했는지: 부분적으로 겹침(`experiment/edge-t2xr-object-velocity` 197a4b5)
- 이전 조사: 없음

### T1-14 Pedersen, "Temporal Reprojection Anti-Aliasing in INSIDE", GDC 2016 (슬라이드)
- 서지: Lasse Jon Fuglsang Pedersen (Playdead) / Temporal Reprojection Anti-Aliasing in INSIDE / GDC 2016 / https://github.com/playdeadgames/temporal/blob/master/GDC2016_Temporal_Reprojection_AA_INSIDE.pdf (공식 소스 저장소에 슬라이드 PDF 포함)
- 종류: 발표
- 확인 범위: 슬라이드 47장 중 텍스트 추출 가능한 부분(15~21, 26, 41~42번 슬라이드 포함 13.5 KB 텍스트). 그림 위주 슬라이드는 못 읽음.
- 핵심: "정적 장면의 재투영"을 별도 절로 설명한다. 현재 화소의 depth와 frustum 파라미터로 월드 좌표 p를 복원하고(코너 ray를 보간해 선형 depth로 스케일), `q_cs = mul(VP_prev', p)`, `q_uv = 0.5*(q_cs.xy/q_cs.w)+0.5`로 이전 프레임 위치를 구한다. 동적 장면에서는 velocity 버퍼가 필요한데, TAA 전에 도는 별도 패스에서 "카메라 움직임은 정적 재투영 식 v = p_uv − q_uv로 먼저 채우고 그 위에 동적 물체를 그린다"고 쓴다. 그리고 resolve 때는 읽고 빼기만 하면 된다. 가장자리에서는 화소 자신의 velocity가 아니라 3x3 이웃 중 depth가 가장 가까운 화소의 velocity를 읽어 물체 가장자리가 물체를 따라가게 한다(Karis 2014에서 시사받았다고 적음). 초기에는 물체 velocity 없이 속도에 따라 이웃 4탭 거리를 바꾸는 방식을 1년 가까이 썼고, 나중에 물체 velocity를 넣으면서 버렸다. 동적 물체는 수동 태깅이다.
- 비용 정보: temporal 패스 전체 약 1.7 ms(Xbox One, 1920×1080). velocity 패스 단독 수치는 원문에 없음.
- 우리 파이프라인과의 관계: velocity 비용. 우리 ④(camera velocity 전체 패스 + 물체 velocity)와 같은 구조이며, "정지/이동 시 camera velocity 패스를 건너뛴다"는 내용은 슬라이드에 없다. 3x3 가장 가까운 depth dilation이 우리 파이프라인에 있는지는 인계 문서에서 확인되지 않아 아래 아이디어에서 따로 다룬다. 이동 구간.
- 이미 시험했는지: 아니오(dilation). 물체 velocity는 197a4b5와 같은 개념
- 이전 조사: 없음

### T1-15 Pettineo, "Attack of the Depth Buffer" (블로그, 2010)
- 서지: Matt Pettineo (MJP) / Attack of the Depth Buffer / 블로그 The Danger Zone, 2010-03-23 / https://therealmjp.github.io/posts/attack-of-the-depth-buffer/
- 종류: 블로그
- 확인 범위: 본문 전체
- 핵심: DirectX 11 앱에서 depth를 여러 형식으로 저장하고 월드/뷰 위치를 복원해 보간된 정점 위치와 비교했다. 원근 Z/W를 float16으로 저장하면 가장 나빴고, 선형 depth나 1−Z/W float32는 오차가 눈에 띄지 않았다. 24비트 UINT 원근 Z/W는 최대 오차가 약 0.005%이지만 far plane이 매우 멀면 커질 수 있다고 한다. 하드웨어 depth 버퍼 형식에서 복원한 위치는 far 거리와 저장 형식에 따라 오차가 달라진다는 근거이며, reprojection의 입력(depth)에도 그대로 적용된다.
- 비용 정보: 원문에 없음
- 우리 파이프라인과의 관계: velocity 정밀도. 우리 552da4a에서 이동 프레임 출력이 ④와 최대 78단계 달라진 원인 후보 중 하나가 "depth 저장 형식/far plane에서 오는 복원 오차"인데, 이 글은 그 오차 크기의 질적 순서를 보여 준다. 원인 확정은 아님. 이동 구간.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T1-16 Reed, "Visualizing Depth Precision", NVIDIA Developer Blog (2021 재게시)
- 서지: Nathan Reed / Visualizing Depth Precision / NVIDIA Developer Blog (페이지 표기 2021-10-21; 원본은 reedbeta.com/blog/depth-precision-visualized/로 알려져 있으나 원본 날짜는 확인 못 함) / https://developer.nvidia.com/blog/visualizing-depth-precision/
- 종류: 블로그
- 확인 범위: 본문 전체
- 핵심: reversed-Z와 float32 depth를 함께 쓰면 near 0.1, far 10K에서 1만 개 선형 간격 depth 중 구분 불가나 순서 뒤바뀜이 0%였다. 반면 표준 투영 + 사전 합성 행렬 + float32는 45% 구분 불가, 18% 뒤바뀜이다. 정점 변환 산술의 반올림 오차가 depth 버퍼 정밀도보다 더 큰 한계가 될 수 있고, 투영 행렬을 view 행렬과 분리하면 뒤바뀜이 구분 불가로 바뀐다. 즉 행렬을 미리 곱해 float으로 쓰면 정밀도가 크게 달라진다.
- 비용 정보: 원문에 없음
- 우리 파이프라인과의 관계: velocity 정밀도. depth로 현재 위치를 복원한 뒤 이전 view-projection 행렬로 재투영하는 계산(552da4a)에서 "사전 합성한 4x4 행렬 대 분리 행렬", reversed-Z 여부가 정밀도에 영향을 줄 수 있음을 시사한다. 이 글은 depth 비교 정밀도만 다루고 재투영 좌표 오차는 직접 다루지 않으므로, 어떤 값이 78단계 차이를 만들었는지는 이 문헌으로 확정할 수 없다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T1-17 Pursche, Vennström, "Checkerboard Rendering in Dark Souls: Remastered" (QLOC, 슬라이드)
- 서지: Markus Pursche, Andreas Vennström (QLOC) / Checkerboard Rendering in Dark Souls: Remastered / 슬라이드(행사명은 페이지에서 확인 못 함) / https://www.slideshare.net/slideshow/checkerboardrendering-in-dark-souls-remastered/148444255
- 종류: 발표
- 확인 범위: 일부(velocity 패스 설명 슬라이드 32~33)
- 핵심: velocity 패스가 "동적 물체만 그리는 부분 패스"이고, velocity는 half 폭의 1xMSAA 타깃에 R16G16_FLOAT UV 공간 값으로 저장한다. 정적 지오메트리의 velocity를 depth에서 어떻게 구하는지는 슬라이드 텍스트에 나오지 않는다.
- 비용 정보: velocity 패스 수치는 원문에 없음(결과 슬라이드는 전체 프레임 시간만)
- 우리 파이프라인과의 관계: velocity 비용. "동적 물체만 그리는 부분 velocity 패스"의 또 다른 사례이며 R16G16_FLOAT 포맷 사용. 이동 구간.
- 이미 시험했는지: 물체 velocity 별도(197a4b5)와 같은 개념
- 이전 조사: 없음

### T1-18 Guertin, McGuire, Nowrouzezahrai, "A Fast and Stable Feature-Aware Motion Blur Filter", HPG 2014
- 서지: Jean-Philippe Guertin, Morgan McGuire, Derek Nowrouzezahrai / A Fast and Stable Feature-Aware Motion Blur Filter / High Performance Graphics 2014 (등록 정보는 NVIDIA 연구 페이지와 DOI 10.2312/HPG.20141093 목록으로 확인, PDF 자체에는 학회 표기를 확인 못 함) / https://research.nvidia.com/sites/default/files/pubs/2013-11_A-Fast-and/Guertin2013MotionBlur-small.pdf
- 종류: 논문
- 확인 범위: 서론, 관련 연구, 구현·결과 절의 velocity 부분 (PDF 텍스트 추출)
- 핵심: motion blur 후처리 논문이지만 velocity 버퍼 처리에 관한 두 가지 사실이 있다. 첫째, TileMax/NeighborMax로 velocity를 타일 단위로 dilate하는 이전 방법(McGuire 외 2012)을 이어받고, 둘째 정수 버퍼에 velocity를 저장할 때 x, y를 따로 ±r로 clamp하면 큰 속도가 네 값(±r,±r) 중 하나로만 저장되는 한계를 지적하고 정수 버퍼의 정밀도를 더 잘 쓰는 정규화식을 제안한다. 모든 중간 텍스처는 UINT8 형식, nearest 샘플링이다.
- 비용 정보: 1280×720, GTX 480에서 필터 전체 약 3.2 ms ± 5%(velocity 생성 시간 아님, 필터 시간).
- 우리 파이프라인과의 관계: velocity 정밀도. 8비트 정수 버퍼에 velocity를 담는 경우의 인코딩 한계 사례다. 우리 velocity 버퍼 형식은 인계 문서에 명시가 없으므로, 포맷 비교(8비트 대 16비트)를 할 때 참고가 된다. 이동 구간.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T1-19 Sousa, "Graphics Gems from CryENGINE 3", SIGGRAPH 2013 Advances in Real-Time Rendering (슬라이드)
- 서지: Tiago Sousa (Crytek) / Graphics Gems from CryENGINE 3 / SIGGRAPH 2013, Advances in Real-Time Rendering in Games / https://www.slideshare.net/slideshow/graphics-gems-from-cryengine-3-siggraph-2013/25052583
- 종류: 발표
- 확인 범위: 일부(페이지 앞 100,000자, velocity 생성, 정밀도, motion blur, 시간적 AA 절). 뒤 7,678자 못 읽음.
- 핵심: 물체 velocity는 필요한 경우에만 G-buffer에 함께 쓴다(별도 지오메트리 패스 없이). rigid 물체는 거리 문턱, deformable 물체는 이동 문턱으로 포함 여부를 정하고, 움직이는 지오메트리는 맨 나중에 그린다. velocity 버퍼는 R8G8이고 gamma 2.0 공간으로 인코딩해 정밀도가 "여전히 불충분하지만 실제로는 크게 눈에 띄지 않는다"고 적는다. 이 물체 velocity를 camera velocity와 합성하는 구성이지만 camera velocity를 depth에서 어떻게 얻는지는 슬라이드에 나오지 않는다. 후반부에서 SMAA 1TX는 geometry velocity에 의존하지 않고 누적 버퍼를 재투영한 뒤 현재 프레임 이웃 색 범위로 clamp하는 방식이며 "texture 연산 4개와 약간의 ALU"만 든다고 설명한다.
- 비용 정보: motion blur reconstruction 6탭 2패스 0.236 ms ×2 = 0.472 ms (1080p, AMD 7970). velocity 생성 시간은 원문에 없음.
- 우리 파이프라인과의 관계: velocity 비용. (1) 물체 velocity를 G-buffer에 함께 써서 별도 패스를 피하는 구조, (2) velocity 없이 색 clamp만 쓰는 SMAA 1TX(현재 프레임 정보만으로 history 판정). 이동/정지 구간. 1TX는 jitter를 쓰지 않는 방식이라 우리 T2x와 다름.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T1-20 Sousa, "Anti-Aliasing Methods in CryENGINE 3", SIGGRAPH 2011 course (슬라이드)
- 서지: Tiago Sousa (Crytek) / Anti-Aliasing Methods in CryENGINE 3 / T1-11의 강의(Filtering Approaches for Real-Time Anti-Aliasing) 안의 발표 / https://www.slideshare.net/TiagoAlexSousa/antialiasing-methods-in-cryengine-3
- 종류: 발표
- 확인 범위: 슬라이드 본문 전체(페이지 텍스트)
- 핵심: 시간적 AA의 velocity는 이전과 현재 화면 위치 차이로 구하며 화소별 또는 정점별로 계산한다. 샘플 코드는 월드 좌표를 이전 view-projection으로 재투영하고, 물체 velocity 버퍼가 있으면 그것을 선호한다. 변형 가능한 지오메트리는 약간 비싸고, 식생(vegetation)은 velocity가 너무 비싸다고 적는다. velocity 길이를 alpha 채널에 저장해 이전과 현재의 길이 차로 blend 가중치를 정하고, 거리 깊이를 8비트로 alpha에 담는 방법도 있으나 8비트는 가까운 범위만 덮는다고 한다. 카메라/플레이어가 움직이지 않을 때 blending을 끄는 선택도 언급하지만 카메라 이동 중에도 AA를 원했다고 한다.
- 비용 정보: 2x Quincunx SSAA: 콘솔 약 1 ms, PC 1080p에서 0.2 ms. 2x SSAA + edge AA 1.7 ms, 4x SSAA + edge AA 2.2 ms(GPU 모델은 원문에 없음). velocity 단독 비용은 원문에 없음.
- 우리 파이프라인과의 관계: velocity 비용. "정지 시 blending 끄기"는 우리의 정지 프레임 camera velocity 생략과 다른 처리다(AA를 끄는 것). velocity 길이를 alpha에 싣는 방식은 T1-09와 같다. 이동/정지 구간.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

## 이 주제의 후보 아이디어

문헌에서 먼저 확인된 사실: 읽은 모든 구현이 camera velocity를 (a) 전체 화면 패스로 따로 만들거나(T1-02, T1-06, T1-14), (b) 입력으로 받거나(T1-01, T1-07), (c) 물체 velocity 없이 TAA 셰이더 안에서 depth로 직접 구한다(T1-12, T1-13의 샘플 코드). velocity 패스 시간을 µs로 보고한 출처는 하나도 없다. 아래 µs 추정은 우리 측정(화면 전체 texel 읽기 약 2.5 µs, 빈 compute 패스 약 51 µs, camera velocity 패스 약 25 µs)에서만 나온 것이며 추정이다.

1. **depth 재투영 velocity의 78/255 차이를 값 단위로 분해해 원인을 가린다 (진단 아이디어)**
   - 바뀌는 비용 요소: camera velocity 패스 −24 µs(이동 구간 ④ temporal 시간의 약 38%). 정지 구간은 이미 생략 중이라 이동 구간만 해당.
   - 방향과 근거: 552da4a가 멈춘 원인이 "알고리즘 한계"인지 "계산 차이"인지 구분되지 않았다. 문헌이 가리키는 점검 후보는 네 가지다. (i) 화소 중심 0.5 오프셋 누락(T1-01 소스는 이전 depth 복원에서 화소 위치에 0.5를 더해 UV를 만든다. 누락하면 반 화소 어긋난다는 것은 소스 설명을 읽은 쪽의 해석이며 소스의 주석은 아님), (ii) 행렬이나 depth 읽기 위치에 jitter가 섞임(T1-07은 motion vector에 jitter를 넣지 않는다고 정의, T1-10은 소수 부분 velocity가 bilinear history 읽기에서 흐림으로 바뀐다고 분석), (iii) ④가 velocity를 텍스처에 저장할 때의 반올림이 셰이더 안 직접 계산에는 없음(T1-07 fp16 권장, T1-17 R16G16_FLOAT, T1-19 R8G8 gamma 2.0 사용), (iv) 사전 합성 행렬과 분리 행렬의 float 반올림 차이와 reversed-Z 여부(T1-15, T1-16). 화소별 velocity 값(단위: 화소)을 ④와 새 계산에서 모두 덤프해 최대 차이가 0.01 화소 수준인지 0.5 화소 수준인지부터 보면 (i)(ii)와 (iii)(iv)가 구분된다.
   - 예상: (iii)이면 셰이더 안에서 같은 형식으로 반올림해 해결될 가능성이 있다. (i)(ii)면 코드 실수다. 어느 쪽이든 해결되면 neighborhood 패스에 행렬 곱 한 번과 depth 읽기 한 번이 추가되고 velocity 패스 −24 µs가 빠진다. depth 읽기가 이미 있다면 순수 추가는 ALU뿐이라 순이득은 20 µs 안팎일 것으로 추정(실측 아님).
   - ④ 품질 위험: 반올림을 맞추면 ④와 최대 1/255 이내로 수렴할 가능성이 있다. 맞지 않으면 78단계 차이가 그대로 남는다.
   - 시험 방법: 구현 전에 velocity 값만 비교한다(측정 불필요). 근거 출처: T1-01, T1-07, T1-10, T1-14, T1-15, T1-16, T1-17.
   - 6절과의 관계: 552da4a는 인계 문서 4절 끝에서 "78단계로 멈춤"이라고만 적혀 있고 6절 탈락 목록에는 없다.

2. **velocity 렌더 타깃 형식을 줄여 camera velocity 패스를 싸게 한다 (패스는 유지)**
   - 바뀌는 비용 요소: camera velocity 패스(이동 구간만).
   - 방향과 근거: 패스를 없애는 대신 쓰기 대역폭을 줄이는 방향이다. 읽은 출처 중 Playdead는 RGFloat(PS4는 RGHalf)(T1-02), Dark Souls Remastered는 R16G16_FLOAT(T1-17), Crytek은 R8G8 gamma 2.0(T1-19), XeSS는 fp16 권장(T1-07)이다. 우리 형식은 인계 문서에 없어 모른다. 형식이 RG32F라면 RG16F로 줄이는 것이 4~8 B/화소 쓰기를 줄이는 쪽이다. 8비트는 정밀도 문제가 보고되었다(T1-08 Wronski: 8비트 velocity는 문턱 맞추기 어려움, T1-18: 정수 버퍼 인코딩 한계, T1-19: 정밀도 불충분).
   - 예상 방향과 크기: 1080p 한 번의 화면 전체 읽기가 약 2.5 µs라는 우리 측정에 비춰 보면 25 µs 패스가 대역폭 지배라면 수 µs 단위의 이득이 나올 수 있다. 순수 추정이고 근거 출처에는 수치가 없다.
   - ④ 품질 위험: RG16F면 낮다. 8비트면 이동 프레임 history 읽기 위치가 달라져 ④와 다를 가능성이 크다(높음).
   - 시험 방법: 현재 형식 확인 후 RG16F로 바꾸고 출력 차이만 비교, 시간 측정은 사용자 허락 후.
   - 근거: T1-02, T1-07, T1-08, T1-17, T1-18, T1-19.

3. **camera velocity를 base pass(G-buffer)에서 함께 쓴다 (별도 패스 제거)**
   - 바뀌는 비용 요소: camera velocity 패스(이동 구간만)를 없애고 장면 렌더 패스의 MRT 쓰기로 옮김.
   - 방향과 근거: UE는 `r.VelocityOutputPass`로 velocity를 depth 패스, base pass, base pass 뒤 중에서 고르게 하며 base pass 쓰기는 GBuffer 타깃이 하나 늘어난다고 적는다(T1-05). Crytek은 물체 velocity를 필요할 때만 G-buffer에 쓴다(T1-19). Nehab 2007은 이전 위치를 정점 단계 보간으로 얻는 구조를 제안한다(T1-03). 어느 출처도 이 변경이 화면 전체 velocity 패스보다 빠른지 수치를 주지 않는다. AMD는 "모든 물체를 base pass에서 velocity 출력하면 GPU 일이 는다"고만 적는다(T1-05).
   - 예상: 우리 데모가 장면 렌더 코드를 수정할 수 있고 SMAA를 후처리로만 쓰지 않아도 된다는 전제가 필요하다(후처리 이식성 포함 여부는 사용자 결정). 장면 셰이더 수정이 필요하다.
   - ④ 품질 위험: 보간된 이전 위치와 depth 복원 위치가 달라 ④와 화소 단위로 어긋날 수 있다(T1-03, T1-10의 정밀도 논의).
   - 근거: T1-03, T1-05, T1-10, T1-19.

4. **3x3 가장 가까운 depth velocity dilation (품질 항목, 비용은 늘어남)**
   - 바뀌는 비용 요소: neighborhood/resolve에서 velocity 읽기 위치 선택. 비용을 줄이지 않고 늘린다.
   - 방향과 근거: Playdead(T1-14, T1-02), FSR2(T1-01), XeSS(T1-07), Salvi(T1-04, 최대 velocity)가 모두 쓴다. 우리 파이프라인에는 인계 문서 기준으로 dilation이 없다. 이동 중 1화소 선이 조각나는 문제(인계 문서 3절 품질 요약)와의 관계는 문헌에서 확인되지 않았다. 목표(④보다 빠르게)와 맞지 않으므로 참고로만 적는다.
   - 시험 방법: 시험하지 않는 것을 권장.

5. **물체 velocity를 object ID나 stencil로 제한해 camera velocity와 합치기 비용을 줄인다 (이미 근접한 방향)**
   - 바뀌는 비용 요소: O-ERSP-OV에서 물체가 움직일 때 늘어나는 +3.2~3.5 µs.
   - 근거: T1-13(동적 물체만 object ID로 구분), T1-06(움직이는 물체만 물체 패스), T1-02. XeSS 문서는 camera velocity를 TAA 셰이더에서 구하면 물체 velocity와 합치는 추가 패스가 든다고 명시한다(T1-07). 우리 OV 구조에서 합치기가 추가 패스인지 neighborhood 안에서 처리되는지는 이 조사에서 확인할 수 없다. 5절·6절과 겹치므로 새 아이디어로 권하지 않음.

6. **6절과 같음 / 문헌에서 새로 얻은 것이 없는 방향**
   - 정지 프레임 camera velocity 생략: 읽은 출처에는 이 기법이 없고(T1-20만 "카메라가 안 움직이면 blending을 끈다"는 다른 처리), 이미 사용 중이다.
   - velocity 없이 색 clamp만 쓰는 SMAA 1TX(T1-19): jitter를 쓰지 않는 방식이라 우리 T2x 목표와 다르다. 22번(카메라만 보고 정지 판정)과 같은 위험(정지 중 물체 잔상)이 있어 권하지 않는다.

## 확인 못 한 출처

- **Karis, "High Quality Temporal Supersampling", SIGGRAPH 2014**: 서지(저자 Brian Karis, Epic Games, 제목 High-Quality Temporal Supersampling)는 https://advances.realtimerendering.com/s2014/index.html 에서 확인했으나 파일이 27 MB 파워포인트(`epic/TemporalAA.pptx`)로 PDF가 없고, 열람 도구의 크기 제한(10 MB)을 넘어 본문을 못 읽었다.
- **Xu, "Temporal Antialiasing in Uncharted 4", SIGGRAPH 2016**: 슬라이드 경로(advances.realtimerendering.com/s2016/s16_Ke.pptx)를 열려 했으나 크기 제한 초과로 읽지 못했다. 포럼 글에서 슬라이드 주소를 얻은 것이라 서지도 완전히 확인되지 않았다.
- **Valient, Killzone Shadow Fall GDC 2014**: PDF가 크기 제한(10 MB)을 넘어 못 읽었다. Digital Dragons 2014 발표는 찾지 못함.
- **Unreal Engine 소스(`PostProcessTemporalAA.usf`, `VelocityCommon.ush`, `BasePassPixelShader`)**: 공식 GitHub 저장소는 Epic 계정 연동이 필요해 raw 주소가 404였고 공개 사본을 찾지 못했다. 그래서 질문 "UE의 velocity 버퍼가 움직이는 물체에만 쓰이고 정적 화소는 depth에서 재투영하는가"는 소스로 확인하지 못했다. 간접 증거: Epic 직원이 아닌 포럼 사용자 한 명의 "움직인 movable 객체만 velocity 패스에 쓴다"는 답글과 AMD GPUOpen의 "UE 5.0 이하는 Static 객체 motion vector 건너뜀"(T1-05). 검색 결과 요약에 UE 이슈 트래커 UE-360005(`PostProcessVelocityLookup`에서 velocity.x가 양수가 아니면 depth와 `ClipToPrevClip`으로 static 화소를 재투영하는 코드가 있다는 내용)가 나왔으나 페이지가 403이라 열지 못했고 검색 요약만 본 것이므로 확인된 것으로 세지 않는다.
- **Yang, Liu, Salvi, "A Survey of Temporal Antialiasing Techniques", CGF 2020**: 서지는 NVIDIA 연구 페이지에서 확인(저자, CGF 2020)했으나 Eurographics 서버 timeout, 저자 사이트 인증서 오류, Wiley 403으로 본문을 열지 못했다.
- **Scherzer 외, "Temporal Coherence Methods in Real-Time Rendering", CGF 2012**: 서지만 확인(TU Wien 페이지 목록). 본문 PDF 서버가 timeout.
- **Zeng 외, "Temporally Reliable Motion Vectors for Real-time Ray Tracing", CGF 2021**: 저자 사이트 PDF가 크기 제한 초과. 이전 조사에 서지는 있음, 본문은 이번에도 못 읽음.
- **McGuire 외, "A Reconstruction Filter for Plausible Motion Blur", I3D 2012**: 서지만 확인. PDF가 크기 제한 초과. (후속 논문 T1-18을 대신 읽었다.)
- **Activision, "Dynamic Temporal Antialiasing and Upsampling in Call of Duty"** (Jimenez 외 SIGGRAPH 2017 발표로 보이나 확인 못 함): 세 번 시도했으나 연결이 초기화됨.
- **Pedersen의 GDC Vault 페이지와 원본 슬라이드 PDF(S3)**: 403. 대신 공식 소스 저장소의 슬라이드 PDF를 읽었다(T1-14).
- **Intel XeSS GameDev 2023 슬라이드**: 403. 대신 XeSS-SR 개발자 가이드를 읽었다(T1-07).
- **Wihlidal, "4K Checkerboard in Battlefield 1 and Mass Effect Andromeda", GDC 2017**: 슬라이드 페이지는 열었으나 앞부분에 velocity 관련 내용이 없고 뒤는 잘려 있어 근거로 못 썼다.
- **Jimenez, "Filmic SMAA", SIGGRAPH 2016**: 검색에서 PDF를 찾지 못했다.
- 읽었으나 이번 질문과 관련된 내용이 거의 없어 센 수에서 제외한 것: Marrs 외 Adaptive Temporal Antialiasing (HPG 2018, motion vector를 "래스터라이저가 만든다"고만 언급, 비용 없음), NVIDIA Streamline DLSS 프로그래밍 가이드(motion vector 입력 규약만, 생성법과 비용 없음), Diligent Engine TAA README(입력 규약만).
- 질문에서 요청한 "velocity 패스 또는 depth 재투영의 GPU 시간"을 µs 또는 ms로 보고한 출처는 하나도 찾지 못했다. 가장 가까운 수치는 temporal 패스 전체 약 1.7 ms(Xbox One, 1080p, T1-14)와 SMAA T2x의 resolve 포함 1.32 ms(GTX 470, 1080p, T1-09)이며 velocity 비용을 분리하지 않는다.
