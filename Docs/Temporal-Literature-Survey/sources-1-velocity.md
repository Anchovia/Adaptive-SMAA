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
- 우리 파이프라인과의 관계: velocity 비용. UE에서도 움직이는 물체의 velocity만 따로 그리고, 나머지 화소의 velocity를 depth와 이전 카메라 행렬에서 복원한다는 포럼 증언이 있으나(T1-06) 엔진 소스로 확인하지 못했다. 정지 프레임에서의 velocity 처리는 원문에 없음.
- 이미 시험했는지: 물체 velocity 별도(197a4b5)와 개념이 같음
- 이전 조사: 없음
