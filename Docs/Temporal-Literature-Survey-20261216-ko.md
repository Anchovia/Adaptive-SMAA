# Temporal 처리 비용 문헌·공개 구현 조사 (2026-12-16)

SMAA T2x 계열(2-phase jitter)의 temporal 처리 시간을 줄이거나, 같은 비용으로 잔상과 얇은 선 문제를 줄이는 방법을 논문, 발표, 공식 문서, 공개 소스에서 찾았다. 구현과 측정은 하지 않았다. 용어와 수치는 `Deliverables/Temporal-Handoff-20261216-ko.md`를 따른다.

## 0. 기준과 표기

- temporal 처리 시간은 velocity 패스, resolve, temporal 때문에 늘어난 패스 시간의 합이다. 같은 공간 SMAA끼리 비교하고, 이동 구간과 정지 구간을 나눠 µs로 적는다. AA 전체 시간 대비 %는 쓰지 않는다.
- ④(O-T2X-R)의 temporal 시간은 RTX 3060 Ti, 1920×1080에서 이동 63.5/65.8 µs, 정지 55.5/56.2 µs(Bistro/Minecraft)다. camera velocity 패스가 약 25 µs, 따로 도는 resolve가 31~41 µs다. FR(resolve를 neighborhood에 합침)은 이동 43.9/44.7, 정지 15.4/16.0 µs이고, ERSP는 이동 60.6/63.7, 정지 38.8/41.6 µs다.
- 우리 측정 중 µs 추정에 쓴 값: 화면 전체 texel 읽기 하나 약 2.5 µs, 빈 compute 패스 약 51 µs, edge 패스 UAV 쓰기 +23~29 µs, camera velocity 패스 약 25 µs, 같은 texel Gather +6.5~7.5 µs. 원문에 없는 µs 수치는 모두 "추정"이라고 표시했다.
- 출처 번호는 S01~S71이다. 주제별 근거 파일(`sources-1-velocity.md` ~ `sources-6-smaa-reprojection.md`)에는 주제마다 T번호(T1-01 등)로 기록했고, 같은 출처가 여러 주제에서 나오면 한 번호로 합쳤다. 출처 표 본문의 번호는 S번호로 바꿔 적었다. T번호와 S번호의 대응은 부록에 있다.
- "확인 범위"는 실제로 읽은 부분이다. 슬라이드 그림, 표 안의 숫자 그림, 수식은 텍스트 추출로 읽을 수 없어 빠진 경우가 있고, 그때는 항목에 적었다. 웹 페이지를 요약기로 읽은 항목도 그렇게 적었다.
- 인계 문서 4절(효과 확인), 6절(탈락)과 겹치는 것은 "이미 시험했는지" 칸에 브랜치 이름으로 적었다. 이전 조사 다섯 건에 서지가 있던 출처는 "이전 조사: 있음"이라고 적었다.

## 1. 확인한 출처 수

확인한 출처는 **71개**다. 주제별 파일에는 같은 출처가 여러 주제에서 따로 적혀 있어 기록이 121건이고, 같은 출처를 합치면 71개다. 본문(또는 슬라이드와 발표자 노트, 소스 파일)을 실제로 읽은 것만 센다. 일부만 읽은 것은 항목의 "확인 범위"에 적었다.

| 종류 | 개수 |
|---|---:|
| 논문 (CGF, TOG, HPG, I3D, EGSR, JCGT, STAR, 강의 포함 학술지·학회 논문) | 21 |
| 책 장(GPU Gems 2, GPU Pro 2, Ray Tracing Gems) | 3 |
| 발표·강의 노트(GDC, SIGGRAPH Advances/Courses 등) | 18 |
| 공식 문서(Intel, AMD, NVIDIA, Epic, Unity, Microsoft) | 12 |
| 공개 소스(SMAA.hlsl, INSIDE, FSR2 등) | 4 |
| 블로그(벤더 공식 포함) | 13 |
| 합계 | 71 |

논문과 발표·강의 노트가 합쳐 39개로 절반을 넘는다. 발표 중 S10(Dark Souls 체크보드 슬라이드)은 행사를 슬라이드에서 확인하지 못했고, S22(AMD Reboot Develop Blue 발표)는 GDC/SIGGRAPH가 아니다.

주제별 소속(출처가 가장 깊게 다뤄진 주제 기준): 주제 1 12개, 주제 2 16개, 주제 3 11개, 주제 4 9개, 주제 5 9개, 주제 6 14개.

이 조사에서 읽은 출처 중 Yang·Liu·Salvi TAA STAR(S65), Karis 2014(S40), Yang 외 Amortized Supersampling(S62) 등 이전 조사에서 본문을 읽지 못했던 것은 이번에 본문을 읽었다. Yang 외 I3D 2019 논문은 이번에도 본문을 열지 못했다(ACM 403, §5).

## 2. 출처 표

각 항목의 "근거 파일 번호"는 해당 내용이 적힌 주제별 파일의 T번호다(앞 숫자가 주제 파일 번호). 서지에 쓴 URL/DOI는 에이전트가 실제로 열어 확인한 것이다. 최종 서지 대조는 §2 끝의 메모를 본다.

### 2.1 주제 1. velocity 비용

#### S01 AMD FidelityFX Super Resolution 2 (FSR2) 소스와 SDK 문서: Reconstruct & Dilate, Depth Clip
- 서지: AMD GPUOpen / FidelityFX-FSR2 `src/ffx-fsr2-api/shaders/ffx_fsr2_reconstruct_dilated_velocity_and_previous_depth.h`, `ffx_fsr2_reconstruct_previous_depth_pass.hlsl` / https://raw.githubusercontent.com/GPUOpen-Effects/FidelityFX-FSR2/master/src/ffx-fsr2-api/shaders/ffx_fsr2_reconstruct_dilated_velocity_and_previous_depth.h ; 문서 https://gpuopen.com/manuals/fidelityfx_sdk/techniques/super-resolution-temporal/ ; 성능표 https://gpuopen.com/fidelityfx-super-resolution-2/
- 종류: 소스 + 문서
- 확인 범위: 소스 파일 2개(위 경로), SDK 문서의 Motion vectors, Reconstruct & dilate, Depth clip 절, 공식 소개 페이지의 성능 절
- 핵심: FSR2는 애플리케이션이 준 motion vector 버퍼를 그대로 쓰고, 별도 compute 패스에서 화소마다 3x3 이웃의 depth 중 카메라에 가장 가까운 것을 찾아 그 화소의 depth와 motion vector를 가져온다(dilation). 그 dilated vector로 현재 depth를 이전 프레임 좌표에 scatter해(atomic Min/Max) "이전 depth"를 복원하고, 이것을 현재 depth와 비교해 가림 해제(disocclusion) mask를 만든다. 0.1 화소 이하의 motion vector는 0으로 잘라 서브픽셀 흔들림을 막는다. 문서는 motion vector를 내부에서 16비트로 저장하는 경우가 많아 입력 정밀도를 높여도 이득이 없다고 적는다. velocity를 depth에서 새로 계산하는 경로는 없다(velocity는 입력).
- 비용 정보: 패스별 시간은 원문에 없음. 전체 FSR2 상한(자동 노출 포함, sharpening 제외, Quality 모드): 1080p 출력에서 RX 6800XT < 0.3 ms, RX 6700XT < 0.5 ms, RX 5700XT < 0.6 ms (공식 소개 페이지, Ryzen 9 5900X, DX12).
- 우리 파이프라인과의 관계: velocity 비용. dilation 패스가 velocity 생성과 분리된 별도 패스라는 점은, 우리가 velocity 패스(약 25 µs)를 줄이려는 방향과 반대 구조다. FSR2는 velocity를 줄이는 쪽이 아니라 입력으로 받는 쪽이므로 비용 절감 근거로는 쓸 수 없고, 정밀도 측면(16비트 저장, 0.1화소 절단)만 참고가 된다. 이동/정지 구간 모두.
- 이미 시험했는지: 아니오 (dilation 자체는 인계 문서에 없음)
- 이전 조사: 없음
- 근거 파일 번호: T1-01, T3-09, T4-13, T2-19, T2-22, T5-11

#### S02 Playdead, INSIDE의 temporal reprojection anti-aliasing 공개 소스 (Unity)
- 서지: Playdead / playdeadgames/temporal (Pedersen, GDC 2016 "Temporal Reprojection Anti-Aliasing in INSIDE"의 공개 구현) / https://github.com/playdeadgames/temporal (`Assets/Shaders/VelocityBuffer.shader`, `Assets/Scripts/VelocityBuffer.cs`, `Assets/Shaders/TemporalReprojection.shader`)
- 종류: 소스
- 확인 범위: 위 세 파일과 README
- 핵심: velocity 버퍼를 두 부분으로 만든다. 패스 0은 화면 전체 quad로, 화소마다 depth를 읽어 세계 좌표를 복원하고 이전 프레임 view-projection으로 다시 투영해 UV 차이를 쓴다(static 화소의 camera velocity를 depth와 행렬만으로 구함). 그 뒤 `VelocityBufferTag`가 붙은 움직이는 메시만 따로 그려(패스 1, 2) 물체 velocity를 덮어쓴다. 물체 쪽은 현재/이전 행렬로 정점을 변환해 NDC 차이를 내고, scene depth와 상수 bias 0.03으로 비교해 보이는 화소에만 쓴다. 이 구조는 우리 ④의 "camera velocity 전체 패스 + 물체 velocity 별도 그리기"와 같다. resolve 쪽은 `USE_DILATION`일 때 3x3 이웃 중 depth가 가장 가까운 화소 위치에서 velocity를 읽는다(소스 주석이 이 방식을 "good"으로 분류). velocity 버퍼는 half 정밀도, 렌더 타깃은 RGFloat(PS4는 RGHalf), point 필터.
- 비용 정보: 원문에 ms 수치 없음. README는 skinned mesh 태깅이 비싸다고만 적음.
- 우리 파이프라인과의 관계: velocity 패스 그대로의 선례. camera velocity를 resolve 안에서 depth로 계산하는 변형은 이 소스에 없고, 별도 풀스크린 패스로 둔다. RGHalf로 낮춘 점은 우리 velocity 포맷 비교에 참고가 된다. 이동/정지 구간 모두.
- 이미 시험했는지: 아니오 (정지 프레임 velocity 생략은 FR 등에서 시험됨, 이 소스에는 그런 생략이 없음)
- 이전 조사: 없음
- 근거 파일 번호: T1-02, T4-10, T5-14

#### S03 Pedersen, "Temporal Reprojection Anti-Aliasing in INSIDE", GDC 2016 (슬라이드)
- 서지: Lasse Jon Fuglsang Pedersen (Playdead) / Temporal Reprojection Anti-Aliasing in INSIDE / GDC 2016 / https://github.com/playdeadgames/temporal/blob/master/GDC2016_Temporal_Reprojection_AA_INSIDE.pdf (공식 소스 저장소에 슬라이드 PDF 포함)
- 종류: 발표
- 확인 범위: 슬라이드 47장 중 텍스트 추출 가능한 부분(15~21, 26, 41~42번 슬라이드 포함 13.5 KB 텍스트). 그림 위주 슬라이드는 못 읽음.
- 핵심: "정적 장면의 재투영"을 별도 절로 설명한다. 현재 화소의 depth와 frustum 파라미터로 월드 좌표 p를 복원하고(코너 ray를 보간해 선형 depth로 스케일), `q_cs = mul(VP_prev', p)`, `q_uv = 0.5*(q_cs.xy/q_cs.w)+0.5`로 이전 프레임 위치를 구한다. 동적 장면에서는 velocity 버퍼가 필요한데, TAA 전에 도는 별도 패스에서 "카메라 움직임은 정적 재투영 식 v = p_uv − q_uv로 먼저 채우고 그 위에 동적 물체를 그린다"고 쓴다. 그리고 resolve 때는 읽고 빼기만 하면 된다. 가장자리에서는 화소 자신의 velocity가 아니라 3x3 이웃 중 depth가 가장 가까운 화소의 velocity를 읽어 물체 가장자리가 물체를 따라가게 한다(Karis 2014에서 시사받았다고 적음). 초기에는 물체 velocity 없이 속도에 따라 이웃 4탭 거리를 바꾸는 방식을 1년 가까이 썼고, 나중에 물체 velocity를 넣으면서 버렸다. 동적 물체는 수동 태깅이다.
- 비용 정보: temporal 패스 전체 약 1.7 ms(Xbox One, 1920×1080). velocity 패스 단독 수치는 원문에 없음.
- 우리 파이프라인과의 관계: velocity 비용. 우리 ④(camera velocity 전체 패스 + 물체 velocity)와 같은 구조이며, "정지/이동 시 camera velocity 패스를 건너뛴다"는 내용은 슬라이드에 없다. 3x3 가장 가까운 depth dilation이 우리 파이프라인에 있는지는 인계 문서에서 확인되지 않아 아래 아이디어에서 따로 다룬다. 이동 구간.
- 이미 시험했는지: 아니오(dilation). 물체 velocity는 197a4b5와 같은 개념
- 이전 조사: 없음
- 근거 파일 번호: T1-14

#### S04 Intel XeSS-SR Developer Guide 2.0: 모션 벡터 요구사항과 dilation
- 서지: Intel / Intel XeSS Super Resolution (XeSS-SR) Developer Guide 2.0 / Intel Developer Articles / https://www.intel.com/content/www/us/en/developer/articles/technical/xess-sr-developer-guide.html
- 종류: 문서
- 확인 범위: 본문 전체(모션 벡터, 깊이, jitter, 디버깅 절)
- 핵심: XeSS-SR는 motion vector를 화면 이동량(화소 단위, jitter 제외, R16G16_FLOAT)으로 받는다. 기본은 입력 해상도의 dilate 안 된 벡터이고, 이 경우 XeSS가 depth를 이용해 내부에서 업샘플링과 dilation을 한다. 목표 해상도 벡터를 쓰려면 앱이 직접 dilate해야 하며, 예로 3x3 이웃에서 가장 앞쪽 표면의 motion을 고르는 것을 든다. fp16 velocity 버퍼를 권장한다. 흥미로운 문장은 camera velocity를 TAA 셰이더 안에서 계산하는 엔진은 물체 velocity와 합치기 위한 추가 패스가 필요하며, 이 경우 목표 해상도 벡터가 맞을 수 있다는 것이다(합치기를 목표 해상도에서 돌릴 수 있어서).
- 비용 정보: 원문에 없음
- 우리 파이프라인과의 관계: velocity 비용과 정밀도. 한 상용 SDK가 "카메라 velocity를 TAA 셰이더에서 구하면 물체 velocity 합치기용 추가 패스가 든다"고 명시하고 있다. 우리 O-ERSP-OV는 물체 velocity를 따로 그린 뒤 camera velocity와 합치는 구조인데, 화면 전체 합치기 패스를 두는 것은 비용이 되므로 이 문장은 우리 구조와 같은 문제를 가리킨다. fp16 권장은 우리 velocity 포맷에 참고. 이동 구간.
- 이미 시험했는지: 아니오 (552da4a의 depth 기반 계산은 합치는 패스를 두지 않은 쪽이라 이 문장과 반대 방향)
- 이전 조사: 없음
- 근거 파일 번호: T1-07, T4-16

#### S05 Epic Games, "Temporal Super Resolution in Unreal Engine" 문서와 UE velocity pass 관련 공개 자료
- 서지: Epic Games / Temporal Super Resolution in Unreal Engine / UE 문서 / https://dev.epicgames.com/documentation/unreal-engine/temporal-super-resolution-in-unreal-engine ; 보조: r.VelocityOutputPass cvar 위키 https://indxzero.github.io/ue544cvarwiki/articles/r.velocityoutputpass , AMD GPUOpen "AMD FSR 2 UE plugin enhancements part 1" https://gpuopen.com/learn/fsr-2-1-unreal-engine-plugin-part1/
- 종류: 문서
- 확인 범위: Epic 문서는 첫 100,000자(요청한 속도·비용 절 포함), cvar 위키와 AMD 글은 본문 전체. UE 엔진 소스(`PostProcessTemporalAA.usf`, `VelocityCommon.ush` 등)는 공개 저장소가 인증이 필요해 열지 못함(아래 "확인 못 한 출처").
- 핵심: TSR은 불투명 지오메트리를 motion vector로 재투영하므로 velocity가 틀리면 ghosting이 난다. DilateVelocity 패스가 따로 있고, reprojection field는 depth에서 얻은 값으로 반 화소 dilation과 화소별 2x2 Jacobian을 만든다. AMD 글은 UE 5.0 이하에서 Static 이동성 객체의 motion vector를 최적화로 건너뛴다고 쓰고, UE 5.1 이후 velocity 출력 위치를 `r.VelocityOutputPass`로 고른다고 쓴다. 이 cvar는 0(depth 패스에서), 1(base pass에서 GBuffer 타깃 추가), 2(base pass 뒤)를 고르며 기본값은 0(5.4.4 cvar 위키 기준). AMD 글은 base pass에서 쓰는 쪽이 FSR 2에 낫다고 하는데 위키의 기본값 0과 어긋나, 엔진 버전에 따른 차이로 보인다(소스로 확인 못 함).
- 비용 정보: velocity 패스 시간은 원문에 없음. TSR 전체는 Valley of the Ancient 뷰포트 GPU에서 화면 비율 100에서 약 0.79 ms, 50에서 약 0.43 ms(GPU 모델·해상도 원문 미표기), Fortnite 챕터4 PS5/Xbox Series X에서 effective 비용 약 1.5 ms. 포럼 글 하나는 velocity 끄기가 렌더 스레드 0.5 ms 이상이라고 적음(개인 측정).
- 우리 파이프라인과의 관계: velocity 비용. Epic 문서와 AMD 글 모두 "움직인 물체만 velocity를 쓰고 나머지는 depth에서 복원한다"고는 적지 않는다. 그 내용은 Epic 직원이 아닌 포럼 사용자 한 명의 답글("움직인 movable 객체만 velocity 패스에 쓴다", 2021)과, AMD 글의 "UE 5.0 이하는 Static 객체 motion vector를 건너뜀"으로만 뒷받침되며, 정적 화소를 depth로 재투영하는 코드는 엔진 소스로 확인하지 못했다. 정지 프레임에서의 velocity 처리는 원문에 없음.
- 이미 시험했는지: 물체 velocity 별도(197a4b5)와 개념이 같음
- 이전 조사: 없음
- 근거 파일 번호: T1-05, T2-08

#### S06 Unity URP / HDRP 문서: Motion vectors (camera 전체 화면 패스 + 물체별 패스)
- 서지: Unity Technologies / "Motion vectors in URP" (Unity 6.7 manual) https://docs.unity.com/en-us/engine/current/manual/cameras/urp/motion-vectors/motion-vectors ; URP 16.0 매뉴얼 https://docs.unity3d.com/Packages/com.unity.render-pipelines.universal@16.0/manual/features/motion-vectors.html ; "Motion vectors in HDRP" https://docs.unity3d.com/Packages/hdrp/manual/Motion-Vectors.html
- 종류: 문서
- 확인 범위: 위 세 페이지 본문 전체
- 핵심: URP는 camera motion vector를 "전체 화면 패스 하나"로 만든다. depth 버퍼와 현재/이전 프레임 카메라 행렬로 각 화소의 3D 위치와 카메라 이동을 구하고, RG 전체 화면 텍스처에 쓴다. 이 패스 비용은 장면 복잡도와 무관하게 프레임당 고정이라고 적는다. 물체 motion은 그 위에 "움직이는/애니메이션 되는 렌더러만" 따로 그리는 패스로 더한다. 모델 행렬이 프레임 사이 달라지거나 skeletal animation이 있을 때만 물체 패스를 돌리고, 정지한 물체는 camera 패스 결과로 충분하다고 설명한다. Force No Motion은 매 프레임 물체 패스를 돌려 camera 벡터를 0으로 덮는다. HDRP는 같은 구조를 두 단계로 적는다: 물체 vector를 먼저 쓰고, 쓰이지 않은 화소를 camera vector로 채운다. 이 카메라 패스가 TAA 안에 합쳐지는지는 문서에 없다.
- 비용 정보: 수치(ms) 원문에 없음. "camera 패스는 프레임당 고정 비용, 물체 패스는 움직이는 물체 수·복잡도에 비례"라는 정성 서술만 있음.
- 우리 파이프라인과의 관계: velocity 비용. 우리 ④의 구조(camera velocity 전체 패스 + 물체 velocity 별도)와 같은 설계가 두 엔진의 기본값임을 보여 준다. camera 패스를 없애는 방법은 문서에 없고, 고정 비용으로 받아들인다. "물체 패스는 움직인 물체만"이라는 점은 우리 O-ERSP-OV의 강체 물체 velocity와 같은 방향이다. 이동/정지 구간 모두(정지 프레임에서 camera 패스를 건너뛴다는 기술은 문서에 없음).
- 이미 시험했는지: 물체 velocity 별도(197a4b5)와 같은 개념. 정지 프레임 camera velocity 생략은 FR, ERDB, ERSP, Swap에서 이미 사용
- 이전 조사: 없음
- 근거 파일 번호: T1-06

#### S07 Wronski, "Temporal supersampling and antialiasing" (블로그, 2014)
- 서지: Bart Wronski / Temporal supersampling and antialiasing / 블로그 bartwronski.com, 2014-03-15 / https://bartwronski.com/2014/03/15/temporal-supersampling-and-antialiasing/
- 종류: 블로그
- 확인 범위: 본문 전체
- 핵심: Assassin's Creed IV 등에서 쓴 TAA 구현 경험담이다. motion vector는 물체 motion blur용과 같은 것을 쓰는데, TAA는 "모든 물체에 대해 화소 단위로 정확"해야 해서 cloth, ocean, 절차적 식물 움직임, skinning 순간이동이 문제가 됐고 고치는 데 1~2주가 걸렸다고 한다. MRT 추가 render target이 필요할 수 있으니 정적 물체와 camera만의 벡터는 쓰기를 건너뛰도록 배치하라고 제안한다. 8비트 velocity는 문턱을 맞추기 어려워 16비트와 비교하라고 한다. 약 2화소/프레임 넘게 움직이는 화소는 blending을 끈다. depth로 reprojection하는 내용은 없다.
- 비용 정보: 기술 자체는 성능상 거의 공짜라고 적음(수치 없음).
- 우리 파이프라인과의 관계: velocity 정밀도(8비트 대 16비트)와 움직임 크기 기준 blending 제한. 정지/이동 구간 판정과는 무관.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T1-08, T6-14

#### S08 Pettineo, "Attack of the Depth Buffer" (블로그, 2010)
- 서지: Matt Pettineo (MJP) / Attack of the Depth Buffer / 블로그 The Danger Zone, 2010-03-23 / https://therealmjp.github.io/posts/attack-of-the-depth-buffer/
- 종류: 블로그
- 확인 범위: 본문 전체
- 핵심: DirectX 11 앱에서 depth를 여러 형식으로 저장하고 월드/뷰 위치를 복원해 보간된 정점 위치와 비교했다. 원근 Z/W를 float16으로 저장하면 가장 나빴고, 선형 depth나 1−Z/W float32는 오차가 눈에 띄지 않았다. 24비트 UINT 원근 Z/W는 최대 오차가 약 0.005%이지만 far plane이 매우 멀면 커질 수 있다고 한다. 하드웨어 depth 버퍼 형식에서 복원한 위치는 far 거리와 저장 형식에 따라 오차가 달라진다는 근거이며, reprojection의 입력(depth)에도 그대로 적용된다.
- 비용 정보: 원문에 없음
- 우리 파이프라인과의 관계: velocity 정밀도. 우리 552da4a에서 이동 프레임 출력이 ④와 최대 78단계 달라진 원인 후보 중 하나가 "depth 저장 형식/far plane에서 오는 복원 오차"인데, 이 글은 그 오차 크기의 질적 순서를 보여 준다. 원인 확정은 아님. 이동 구간.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T1-15

#### S09 Reed, "Visualizing Depth Precision", NVIDIA Developer Blog (2021 재게시)
- 서지: Nathan Reed / Visualizing Depth Precision / NVIDIA Developer Blog (페이지 표기 2021-10-21; 원본은 reedbeta.com/blog/depth-precision-visualized/로 알려져 있으나 원본 날짜는 확인 못 함) / https://developer.nvidia.com/blog/visualizing-depth-precision/
- 종류: 블로그
- 확인 범위: 본문 전체
- 핵심: reversed-Z와 float32 depth를 함께 쓰면 near 0.1, far 10K에서 1만 개 선형 간격 depth 중 구분 불가나 순서 뒤바뀜이 0%였다. 반면 표준 투영 + 사전 합성 행렬 + float32는 45% 구분 불가, 18% 뒤바뀜이다. 정점 변환 산술의 반올림 오차가 depth 버퍼 정밀도보다 더 큰 한계가 될 수 있고, 투영 행렬을 view 행렬과 분리하면 뒤바뀜이 구분 불가로 바뀐다. 즉 행렬을 미리 곱해 float으로 쓰면 정밀도가 크게 달라진다.
- 비용 정보: 원문에 없음
- 우리 파이프라인과의 관계: velocity 정밀도. depth로 현재 위치를 복원한 뒤 이전 view-projection 행렬로 재투영하는 계산(552da4a)에서 "사전 합성한 4x4 행렬 대 분리 행렬", reversed-Z 여부가 정밀도에 영향을 줄 수 있음을 시사한다. 이 글은 depth 비교 정밀도만 다루고 재투영 좌표 오차는 직접 다루지 않으므로, 어떤 값이 78단계 차이를 만들었는지는 이 문헌으로 확정할 수 없다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T1-16

#### S10 Pursche, Vennström, "Checkerboard Rendering in Dark Souls: Remastered" (QLOC, 슬라이드)
- 서지: Markus Pursche, Andreas Vennström (QLOC) / Checkerboard Rendering in Dark Souls: Remastered / 슬라이드(행사명은 페이지에서 확인 못 함) / https://www.slideshare.net/slideshow/checkerboardrendering-in-dark-souls-remastered/148444255
- 종류: 발표
- 확인 범위: 일부(velocity 패스 설명 슬라이드 32~33)
- 핵심: velocity 패스가 "동적 물체만 그리는 부분 패스"이고, velocity는 half 폭의 1xMSAA 타깃에 R16G16_FLOAT UV 공간 값으로 저장한다. 정적 지오메트리의 velocity를 depth에서 어떻게 구하는지는 슬라이드 텍스트에 나오지 않는다.
- 비용 정보: velocity 패스 수치는 원문에 없음(결과 슬라이드는 전체 프레임 시간만)
- 우리 파이프라인과의 관계: velocity 비용. "동적 물체만 그리는 부분 velocity 패스"의 또 다른 사례이며 R16G16_FLOAT 포맷 사용. 이동 구간.
- 이미 시험했는지: 물체 velocity 별도(197a4b5)와 같은 개념
- 이전 조사: 없음
- 근거 파일 번호: T1-17

#### S11 Guertin, McGuire, Nowrouzezahrai, "A Fast and Stable Feature-Aware Motion Blur Filter", HPG 2014
- 서지: Jean-Philippe Guertin, Morgan McGuire, Derek Nowrouzezahrai / A Fast and Stable Feature-Aware Motion Blur Filter / High Performance Graphics 2014 (등록 정보는 NVIDIA 연구 페이지와 DOI 10.2312/HPG.20141093 목록으로 확인, PDF 자체에는 학회 표기를 확인 못 함) / https://research.nvidia.com/sites/default/files/pubs/2013-11_A-Fast-and/Guertin2013MotionBlur-small.pdf
- 종류: 논문
- 확인 범위: 서론, 관련 연구, 구현·결과 절의 velocity 부분 (PDF 텍스트 추출)
- 핵심: motion blur 후처리 논문이지만 velocity 버퍼 처리에 관한 두 가지 사실이 있다. 첫째, TileMax/NeighborMax로 velocity를 타일 단위로 dilate하는 이전 방법(McGuire 외 2012)을 이어받고, 둘째 정수 버퍼에 velocity를 저장할 때 x, y를 따로 ±r로 clamp하면 큰 속도가 네 값(±r,±r) 중 하나로만 저장되는 한계를 지적하고 정수 버퍼의 정밀도를 더 잘 쓰는 정규화식을 제안한다. 모든 중간 텍스처는 UINT8 형식, nearest 샘플링이다.
- 비용 정보: 1280×720, GTX 480에서 필터 전체 약 3.2 ms ± 5%(velocity 생성 시간 아님, 필터 시간).
- 우리 파이프라인과의 관계: velocity 정밀도. 8비트 정수 버퍼에 velocity를 담는 경우의 인코딩 한계 사례다. 우리 velocity 버퍼 형식은 인계 문서에 명시가 없으므로, 포맷 비교(8비트 대 16비트)를 할 때 참고가 된다. 이동 구간.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T1-18

#### S12 Sousa, "Graphics Gems from CryENGINE 3", SIGGRAPH 2013 Advances in Real-Time Rendering (슬라이드)
- 서지: Tiago Sousa (Crytek) / Graphics Gems from CryENGINE 3 / SIGGRAPH 2013, Advances in Real-Time Rendering in Games / https://www.slideshare.net/slideshow/graphics-gems-from-cryengine-3-siggraph-2013/25052583
- 종류: 발표
- 확인 범위: 일부(페이지 앞 100,000자, velocity 생성, 정밀도, motion blur, 시간적 AA 절). 뒤 7,678자 못 읽음.
- 핵심: 물체 velocity는 필요한 경우에만 G-buffer에 함께 쓴다(별도 지오메트리 패스 없이). rigid 물체는 거리 문턱, deformable 물체는 이동 문턱으로 포함 여부를 정하고, 움직이는 지오메트리는 맨 나중에 그린다. velocity 버퍼는 R8G8이고 gamma 2.0 공간으로 인코딩해 정밀도가 "여전히 불충분하지만 실제로는 크게 눈에 띄지 않는다"고 적는다. 이 물체 velocity를 camera velocity와 합성하는 구성이지만 camera velocity를 depth에서 어떻게 얻는지는 슬라이드에 나오지 않는다. 후반부에서 SMAA 1TX는 geometry velocity에 의존하지 않고 누적 버퍼를 재투영한 뒤 현재 프레임 이웃 색 범위로 clamp하는 방식이며 "texture 연산 4개와 약간의 ALU"만 든다고 설명한다.
- 비용 정보: motion blur reconstruction 6탭 2패스 0.236 ms ×2 = 0.472 ms (1080p, AMD 7970). velocity 생성 시간은 원문에 없음.
- 우리 파이프라인과의 관계: velocity 비용. (1) 물체 velocity를 G-buffer에 함께 써서 별도 패스를 피하는 구조, (2) velocity 없이 색 clamp만 쓰는 SMAA 1TX(현재 프레임 정보만으로 history 판정). 이동/정지 구간. 1TX는 jitter를 쓰지 않는 방식이라 우리 T2x와 다름.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T1-19, T2-26

### 2.2 주제 2. 패스 융합과 대역폭

#### S13 Deligiannis, "Advanced API Performance: Shaders", NVIDIA Technical Blog, 2023
- 서지: Johannes Deligiannis / Advanced API Performance: Shaders / NVIDIA Technical Blog, 2023-09-01 / https://developer.nvidia.com/blog/advanced-api-performance-shaders
- 종류: 블로그(벤더 공식)
- 확인 범위: 본문 전체(WebFetch로 열어 읽음)
- 핵심: 전체 화면 패스에서 warp 간 지연 차이가 크면 compute shader 변환을 고려하라고 한다. pixel shader에서 UAV에 쓰면 드라이버가 Early-Z를 끄는 경우가 있는 패턴으로 나열한다(clip/discard, depth 쓰기와 같은 목록). 전체 화면 compute 패스에는 thread group ID swizzling으로 L1/L2 적중률을 높이라고 하고, 단일 채널 texture quad는 Gather가 연속 Sample보다 지연을 거의 4배 줄인다고 한다. 점 필터는 TEX 유닛 빠른 경로라 최대 2배라고 한다.
- 비용 정보: 수치는 "Gather 지연 약 4배 감소", "점 필터 최대 2배", 그 밖에 원문에 GPU별 µs 없음. ROP, render target 쓰기, 대역폭은 다루지 않음.
- 우리 파이프라인과의 관계: edge 패스에 UAV 쓰기를 넣었을 때 +23~29 µs가 나온 것과 같은 방향의 경고(UAV 쓰기가 pixel 경로의 최적화를 끈다). Gather 이득은 단일 채널 가정이라 4채널 색을 같은 texel에서 읽는 우리 경우(+6.5~7.5 µs)와 조건이 다르다. neighborhood 패스를 compute로 바꾸면 swizzle로 캐시 적중을 올릴 수 있다는 점은 새 정보지만, 빈 compute 패스 51 µs가 이를 상쇄한다.
- 이미 시험했는지: 일부 겹침. UAV 쓰기(964238f, N), Gather(G, c333459). thread group swizzle은 아니오.
- 이전 조사: 없음
- 근거 파일 번호: T2-01

#### S14 Choi, "Advanced API Performance: Barriers", NVIDIA Technical Blog, 2021
- 서지: Jiho Choi / Advanced API Performance: Barriers / NVIDIA Technical Blog, 2021-10-22 / https://developer.nvidia.com/blog/advanced-api-performance-barriers
- 종류: 블로그(벤더 공식, DX12)
- 확인 범위: 본문 전체(WebFetch)
- 핵심: 불필요한 barrier와 그에 따른 wait-for-idle이 DX11에서 DX12로 옮길 때 흔한 성능 문제라고 한다. 중복 전환, read-to-read barrier, COMMON 상태 사용을 피하라고 한다. UAV barrier와 compute-graphics 전환 자체는 다루지 않는다.
- 비용 정보: 원문에 µs 없음.
- 우리 파이프라인과의 관계: 우리는 DX11이라 barrier는 드라이버가 넣는다. 이 글은 "패스가 하나 늘면 드라이버가 의존성 때문에 wait-for-idle을 넣을 수 있다"는 일반 근거 정도만 준다. 빈 compute 패스 51 µs의 직접 설명은 아님.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T2-02

#### S15 Brennan, "Getting the Most Out of Delta Color Compression", AMD GPUOpen, 2016
- 서지: Chris Brennan / Getting the Most Out of Delta Color Compression / AMD GPUOpen, 2016-03-14 / https://gpuopen.com/dcc-overview/
- 종류: 블로그(벤더 공식)
- 확인 범위: 본문 전체(WebFetch)
- 핵심: 셰이더로 UAV 쓰기가 가능하다고 표시한 texture는 (당시 드라이버에서) 압축이 아예 불가능하고, 일부 드라이버는 UAV로 바인드되는 순간 압축 해제한다고 한다. 압축된 target을 동시에 읽고 쓰면 드라이버가 일관성을 보장 못해 해제한다. 부분 채널 쓰기는 읽기-해제-갱신-쓰기가 필요해 비싸니 모든 채널을 같이 쓰라고 한다. RDNA에서는 해제 시점이 다르므로 RGP로 확인하라고 한다.
- 비용 정보: "costly"라고만 하고 수치 없음.
- 우리 파이프라인과의 관계: edge 패스(색 target에 UAV 마스크 쓰기 추가) +23~29 µs와 직접 관련된 설명 후보. 단 RTX 3060 Ti(NVIDIA)에는 AMD 설명이 그대로 적용되지 않는다. 같은 target을 pixel shader 읽기와 RT 쓰기로 동시에 쓰는 ping-pong을 피하라는 점은 FR의 history/출력 MRT 설계에 해당.
- 이미 시험했는지: 일부 겹침(UAV 쓰기 N, 964238f)
- 이전 조사: 없음
- 근거 파일 번호: T2-03

#### S16 AMD GPUOpen, "RDNA Performance Guide"
- 서지: AMD GPUOpen(저자 표기 없음) / RDNA Performance Guide / 2020-05-14 공개, 2021-10-14 갱신(안내 글 기준) / https://gpuopen.com/performance/ (안내: https://gpuopen.com/read-our-new-rdna-performance-guide/)
- 종류: 문서(벤더 공식)
- 확인 범위: 본문 전체(WebFetch로 열어 읽음)
- 핵심: 전체 화면 패스는 compute로 하고 8×8 그룹이 8×8 화소 블록을 쓰게 하라고 한다(full-screen quad 대비 최대 약 2%, helper lane 제거, 캐시 적중 개선). 그러나 render target에 UAV/STORAGE 사용 플래그를 붙이지 말고, 일부 채널만 쓰면 압축이 꺼지며, wave당 256바이트 블록으로 쓰기를 모으라고 한다. Gather4는 대역폭을 줄이지 않지만 텍스처 유닛 트래픽과 주소 VGPR(8→2)을 줄인다고 한다. barrier는 GPU를 비우게 하므로 프레임당 최소화하라고 한다.
- 비용 정보: compute가 full-screen quad보다 "최대 약 2%"(GPU·해상도 명시 없음), fast clear가 일반 clear의 약 100배. 그 외 µs 없음.
- 우리 파이프라인과의 관계: compute로 합치는 선택지가 AMD에서는 이득이라고 하지만 이득 크기가 작다(약 2%). 우리 NVIDIA/DX11에서는 빈 compute 패스만 51 µs라 반대. Gather가 "대역폭 절감 아님, 주소 계산 절감"이라는 설명은, 같은 texel을 Gather로 읽어도 4채널이면 이득이 없을 수 있다는 근거(+6.5~7.5 µs 설명 후보). neighborhood+resolve 융합(FR)은 render target 2개 쓰기이므로 "모든 채널 쓰기" 조건은 만족.
- 이미 시험했는지: 일부 겹침(Gather G, UAV 쓰기 N, 빈 compute)
- 이전 조사: 없음
- 근거 파일 번호: T2-04

#### S17 Sigg and Hadwiger, "Fast Third-Order Texture Filtering", GPU Gems 2, ch. 20
- 서지: Christian Sigg, Markus Hadwiger / Fast Third-Order Texture Filtering / GPU Gems 2 (Addison-Wesley), 2005, ch. 20 / https://developer.nvidia.com/gpugems/gpugems2/part-iii-high-quality-rendering/chapter-20-fast-third-order-texture-filtering
- 종류: 논문(책 장)
- 확인 범위: 본문 전체(WebFetch로 열어 읽음, 요약본)
- 핵심: 이중 3차(bicubic) 필터 출력을 16 texel 대신 하드웨어 bilinear 4번으로 계산한다. 가중치와 offset은 작은 1D 룩업 텍스처에서 읽는다. 8비트 텍스처의 선형 보간은 정밀도가 부족해 3차 필터에는 부족하다고 쓰고, 16비트 이상 텍스처를 쓴다. B-spline은 번지므로 번지지 않으려면 Catmull-Rom 같은 보간 필터를 쓴다고 한다.
- 비용 정보: 원문에 GPU, 해상도, 프레임 시간 없음. 텍스처 캐시 동작도 다루지 않는다.
- 우리 파이프라인과의 관계: history를 reprojection으로 읽을 때 resolve의 history 읽기 횟수(bilinear 1번 vs bicubic 4번 또는 5번 Catmull-Rom 탭)를 줄이는 표준 출처다. 우리 ④의 history 읽기가 resolve 비용 대부분이라는 점에서, 읽기 수를 줄이는 방향의 근거. 이미 bilinear 하나라면 해당 없음. 정지 구간(velocity 0)에서는 history가 정수 texel이라 보간이 필요 없다.
- 이미 시험했는지: 아니오(탭 수 변경 시험은 인계 문서에 없음)
- 이전 조사: 없음
- 근거 파일 번호: T2-05

#### S18 Charitos, "Solving the Multi-sampling Problem in Deferred Shading with Temporal Anti-Aliasing", Arm Community blog, 2017
- 서지: Panagiotis Christopoulos Charitos / Solving the Multi-sampling Problem in Deferred Shading with Temporal Anti-Aliasing / Arm Community 블로그, 2017-07-31 / https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/temporal-anti-aliasing
- 종류: 블로그(벤더 공식)
- 확인 범위: 본문 전체(WebFetch)
- 핵심: TAA resolve 패스가 다른 후처리보다 대역폭이 무겁다고 말한다. depth, history, 현재 색을 읽고 네 번째 버퍼에 쓴다. 이웃 4개 AABB clamp와 5탭 variance clipping을 비교하고, tile 기반 GPU에서는 TAA가 MSAA보다 on-chip tile buffer를 덜 쓴다는 점을 강조한다.
- 비용 정보: Galaxy S7(Mali-T880 MP12) 720p에서 variance clipping resolve 약 2.4 ms(직렬 제출 캡처). 셰이더 명령어: 산술 29, load-store 1, texture 7.
- 우리 파이프라인과의 관계: resolve가 읽기(depth+history+현재)와 쓰기 1개로 구성되며 대역폭 중심 패스라는 정성적 근거. 모바일 tile GPU 수치라 RTX 3060 Ti(IMR 구조)와 직접 비교 불가. resolve 비용이 history 읽기 중심이라는 우리 관찰과 같은 방향.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T2-07, T6-15

#### S19 Bondarev and Niverty, "Advanced API Performance: Async Compute and Overlap", NVIDIA Technical Blog, 2021
- 서지: Vladimir Bondarev, Sriharsha Niverty / Advanced API Performance: Async Compute and Overlap / NVIDIA Technical Blog, 2021-10-22 / https://developer.nvidia.com/blog/advanced-api-performance-async-compute-and-overlap
- 종류: 블로그(벤더 공식, DX12/Vulkan)
- 확인 범위: 본문 전체(WebFetch 요약)
- 핵심: 같은 queue의 UAV barrier는 wait-for-idle(WFI)을 일으킨다고 명시한다. graphics, compute, copy 작업 종류가 바뀌는 subchannel 전환도 WFI 원인이며, draw/dispatch/copy를 번갈아 부르는 것도 마찬가지다. WFI는 queue의 모든 warp가 끝나기를 기다리므로 처리량 공백과 SM 점유율 저하를 만든다.
- 비용 정보: 원문에 µs 없음(WFI 비용은 수치 없음). 예시 처리량 퍼센트만 있음.
- 우리 파이프라인과의 관계: "빈 compute 패스 약 51 µs"와 "edge 패스 UAV 쓰기 +23~29 µs"의 구조적 이유를 설명할 가장 가까운 NVIDIA 공식 근거. 픽셀 패스 중간에 compute를 끼우거나 UAV를 쓰면 subchannel 전환이나 UAV barrier로 WFI가 생긴다는 설명이다. 단 이 글은 DX12/Vulkan 기준이며 DX11 드라이버가 같은 규칙으로 WFI를 넣는지는 원문에 없다.
- 이미 시험했는지: 일부 겹침(빈 compute 패스 51 µs, 기준 문서 3.14절)
- 이전 조사: 없음
- 근거 파일 번호: T2-10

#### S20 Bavoil, "Optimizing Compute Shaders for L2 Locality using Thread-Group ID Swizzling", NVIDIA Technical Blog, 2020
- 서지: Louis Bavoil / Optimizing Compute Shaders for L2 Locality using Thread-Group ID Swizzling / NVIDIA Technical Blog, 2020-07-16 / https://developer.nvidia.com/blog/optimizing-compute-shaders-for-l2-locality-using-thread-group-id-swizzling
- 종류: 블로그(벤더 공식)
- 확인 범위: 본문 전체(WebFetch 요약)
- 핵심: thread group ID를 가로(또는 세로) 타일로 다시 매겨 연속 실행되는 그룹이 겹치는 메모리를 읽게 한다. 효과 조건은 VRAM이 가장 바쁜 유닛이고, L2 적중률이 80%보다 한참 낮으며, 이웃 그룹의 texture 읽기 범위가 많이 겹칠 때다. 넓은 커널의 convolution(denoiser)에 해당한다.
- 비용 정보: RTX 2080, 1440p, Battlefield V DXR의 전체 화면 denoise compute 패스 47% 단축(N=16 가로 타일). L2 읽기 적중률 63%→86%, VRAM 처리량 0.54배. ms 값은 원문에 없음. L1과 texture cache는 다루지 않음.
- 우리 파이프라인과의 관계: 우리 resolve와 neighborhood는 pixel shader이고 읽기 범위가 3x3~5탭으로 좁아 조건에 안 맞을 가능성이 크다. VRAM 병목인지 확인하는 판정 기준(L2 적중률 80%, 최대 처리량 유닛)은 우리 history 읽기가 DRAM 때문인지 캐시 때문인지 가릴 때 쓸 수 있다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T2-11

#### S21 Hodes, "Temporal Upscaling: Past, Present, and Future", AMD, GDC 2023
- 서지: Stephan Hodes / Temporal Upscaling: Past, Present, and Future / GDC 2023(2023-03), AMD / https://gpuopen.com/gdc-presentations/2023/GDC-2023-Temporal-Upscaling.pdf
- 종류: 발표
- 확인 범위: 슬라이드 전체(PDF 텍스트만 추출, 그림과 수식 일부 누락)
- 핵심: FSR 2.2는 SPD(luminance 피라미드), previous depth 재구성, depth clip, lock, accumulate, reactive mask 생성, RCAS 순서의 compute 패스들로 나뉜다. depth clip 패스가 color 준비(exposure 적용, RGB→YCoCg 변환, disocclusion mask를 알파에 저장, reactive mask dilate)를 같이 한다. 즉 부수 작업을 이미 도는 패스 안에 얹는 구조다. depth clip은 4번의 bilinear 읽기로 이전 depth를 비교한다. 이동 벡터는 3×3 이웃 중 가장 가까운 화소 것을 쓴다. Lanczos는 ALU가 무거우나 LUT로 바꿀 수 있고, 읽기 대역폭 병목인지 ALU 병목인지에 따라 선택하라고 한다.
- 비용 정보: 원문(슬라이드 텍스트)에 ms 수치 없음.
- 우리 파이프라인과의 관계: temporal 처리 비용의 큰 몫이 여러 패스로 갈라진 구조(velocity/depth 준비)를 이미 다른 패스에 합치는 방식을 쓰는 선례. 우리의 "velocity를 edge 패스에서 계산(19번)"과 같은 발상이다. 단, 얹히는 쪽이 compute 패스이고 우리는 pixel 패스라서 UAV 쓰기 비용 문제는 따로 있다.
- 이미 시험했는지: 일부 겹침(19번)
- 이전 조사: 없음
- 근거 파일 번호: T2-13, T5-20

#### S22 Kramer, "RDNA 3: Beyond the Current Gen", AMD, Reboot Develop Blue 2023
- 서지: Lou Kramer / RDNA 3: Beyond the Current Gen / Reboot Develop Blue, 2023-04, AMD / https://gpuopen.com/presentations/2023/RDNA3_Beyond-the-current-gen-v4.pdf
- 종류: 발표
- 확인 범위: 슬라이드 전체(PDF 텍스트만 추출, 그림 누락)
- 핵심: UAV 대상에도 shader write compression(DCC)이 RDNA 1부터 있고, 압축 오버헤드와 대역폭 절감의 trade-off라고 한다. 표면은 2D 256바이트 블록으로 압축되며 wave 하나의 store가 블록 전체를 덮어써야 한다. 일부만 덮는(partial) 쓰기는 압축 오버헤드를 크게 늘리고, 4바이트/화소 표면은 8×8 블록이라 wave32나 16×16 그룹은 블록을 완전히 덮지 못한다. 최선은 wave64와 8×8 그룹이고, 모든 채널을 쓰고 부분 쓰기를 피하라고 한다. 더 일반적으로 작은 작업을 직렬화하는 barrier를 줄이고 작업을 모아서 제출하라고 한다.
- 비용 정보: 원문에 µs/ms 수치 없음(GPU 사양 표만 있음).
- 우리 파이프라인과의 관계: edge 패스에서 UAV로 near mask를 쓰고 `discard`되는 화소가 있을 때 +23~29 µs가 난 것과 "부분 쓰기가 압축 오버헤드를 키운다"는 설명이 같은 방향이다. 다만 AMD 하드웨어 설명이고 RTX 3060 Ti에서 같은 메커니즘이라는 근거는 이 자료에 없다.
- 이미 시험했는지: 일부 겹침(edge-pass UAV mask 964238f)
- 이전 조사: 없음
- 근거 파일 번호: T2-14

#### S23 Giesen, "A trip through the Graphics Pipeline 2011, part 9", The ryg blog
- 서지: Fabian Giesen(블로그 소유자, 본문에 byline 없음) / A trip through the Graphics Pipeline 2011, part 9 / The ryg blog, 2011-07-12 / https://fgiesen.wordpress.com/2011/07/12/a-trip-through-the-graphics-pipeline-2011-part-9/
- 종류: 블로그
- 확인 범위: 본문 전체(WebFetch 요약). 같은 시리즈 part 8(2011-07-10)도 열어 UAV 관련 문장만 확인함.
- 핵심: ROP의 blend와 late-Z는 read-modify-write라 대역폭을 많이 쓰고 API 순서를 지켜야 한다. 색 압축은 MSAA 표본이 전부 같은 화소를 한 색으로 저장하는 플래그 방식이고, 쓰기 시점에 감지하며 태그는 on-chip SRAM에 둔다. 경계처럼 표본이 다른 곳과, 한 블록에서 clear가 아닌 화소가 한 번이라도 쓰이면 clear 플래그가 사라진다. blend가 꺼져 있으면 기존 render target 읽기를 건너뛸 수 있다. part 8에서는 pixel shader가 UAV에도 쓸 수 있으나 암묵적 순서 보장이 없고, 출력 depth 쓰기는 early-Z, hierarchical Z, Z 압축을 끈다고 한다.
- 비용 정보: 원문에 µs 없음(2011년 일반 설명).
- 우리 파이프라인과의 관계: render target 두 개(MRT)를 blend 없이 쓰는 FR은 ROP의 읽기-수정-쓰기를 거치지 않는 쪽이라는 정성적 근거. 반대로 UAV 쓰기는 ROP 경로가 아니라는 점과 `discard`를 섞은 edge 패스의 비용 증가(+23~29 µs)의 직접 설명은 이 글에 없다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T2-15

#### S24 Giesen, "A trip through the Graphics Pipeline 2011, part 4", The ryg blog
- 서지: Fabian Giesen / A trip through the Graphics Pipeline 2011, part 4 / The ryg blog, 2011-07-04 / https://fgiesen.wordpress.com/2011/07/04/a-trip-through-the-graphics-pipeline-2011-part-4/
- 종류: 블로그
- 확인 범위: 본문 전체(WebFetch 요약)
- 핵심: texture sampler 파이프라인은 지연이 400~800 cycle이라 throughput 중심으로 만들어지고, L1 texture cache는 샘플러당 약 4~8 KB로 작다. bilinear는 texel 4개 읽기를 4채널 동시 곱셈-누적으로 처리하고, 캐시가 있으면 bilinear 하나에 메모리 접근이 약 4번에서 약 1.25번으로 줄어든다고 경험적으로 말한다. 압축 texture는 캐시 채움 때 풀리고, sRGB texel은 16비트 선형으로 풀려 캐시 점유가 늘 수 있다고 한다.
- 비용 정보: 원문에 µs 없음. 요청 payload 약 3.3 GB/s(720p, 30 fps, 프레임당 약 1,100만 샘플, 저자의 거친 하한 추정).
- 우리 파이프라인과의 관계: history를 reprojection 좌표로 읽는 것은 정렬되지 않은 bilinear 읽기이고, 정지 구간(velocity 0)에서는 정수 좌표라 캐시 적중이 좋아진다는 추론 근거가 된다. Gather 한 번이 별도 Sample 4번보다 비싸졌다는 우리 측정(+6.5~7.5 µs)을 직접 설명하지는 않는다(gather 비용은 원문에 없음). 2011년 설명이라 현행 NVIDIA 구조와 다를 수 있다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T2-16

#### S25 Microsoft, "gather4 (sm5 - asm)", Direct3D 11 HLSL 문서
- 서지: Microsoft Learn / gather4 (sm5 - asm) / Win32 apps 문서(2021-03-09 갱신) / https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/gather4--sm5---asm-
- 종류: 문서(API 명세)
- 확인 범위: 본문 전체
- 핵심: gather4는 bilinear에 쓰일 texel 4개를 한 레지스터에 담아 주되, 소스 texture의 채널은 r/g/b/a 중 하나만 선택된다(sampler의 select_component). 일반 bilinear가 가중치 0인 texel 읽기를 생략하는 최적화는 gather4에서는 쓸 수 없고 항상 4개를 모두 읽는다고 명시한다.
- 비용 정보: 원문에 없음.
- 우리 파이프라인과의 관계: 4채널 색을 같은 texel 네 개에서 모두 읽으려면 gather4가 채널당 한 번씩, 최대 3~4번(RGB면 3번) 필요하다는 구조다. "Gather로 같은 texel을 읽으면 +6.5~7.5 µs 느렸다"는 우리 측정의 설명 후보로 쓸 수 있다(Sample 4번 대비 이득 없음). 이 해석은 명세에서 추론한 것이며 명세 자체가 비용을 말하지는 않는다. 또 NVIDIA 문서(S13)가 말한 Gather 이득은 단일 채널 가정이다.
- 이미 시험했는지: 일부 겹침(Gather G, c333459)
- 이전 조사: 없음
- 근거 파일 번호: T2-18

#### S26 NVIDIA, "NVIDIA Ampere GA102 GPU Architecture" 백서 v2.0
- 서지: NVIDIA / NVIDIA Ampere GA102 GPU Architecture (Second-Generation RTX), V2.0 / https://www.nvidia.com/content/PDF/nvidia-ampere-ga-102-gpu-architecture-whitepaper-v2.pdf
- 종류: 문서(벤더 백서)
- 확인 범위: 일부(PDF 텍스트 추출. 아키텍처 개요, L2, ROP, SM의 L1/shared 절 확인. 그림은 못 봄)
- 핵심: GA10x부터 ROP가 memory controller와 L2에서 떨어져 GPC 안으로 들어오고 GPC당 16 ROP(파티션 2개)다. 그래픽 작업용 SM의 L1 data/texture cache는 Turing의 32 KB에서 64 KB로 늘었고(shared memory 48 KB, 그래픽 파이프라인 예약 16 KB), L2는 32비트 memory controller당 512 KB다(GA102 전체 6,144 KB).
- 비용 정보: 원문에 패스별 µs 없음. RTX 3060 Ti는 GA104이고 이 문서는 GA102 기준이라 L2 총량 등은 그대로 쓸 수 없다(GA104 값은 이 문서에 없음).
- 우리 파이프라인과의 관계: 1080p RGBA8 한 장은 약 8.3 MB라 L2에 다 들어가지 않으므로 history 읽기는 DRAM에 닿는 구조라는 추정 근거(L2 용량은 GA104 사양으로 따로 확인 필요). ROP가 L2와 분리된 구조라 pixel shader RT 쓰기와 UAV 쓰기가 서로 다른 경로를 쓴다는 설명의 배경이지만, UAV가 ROP를 우회한다는 직접 문장은 백서에 없다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T2-20

#### S27 Unity Technologies, HDRP `TemporalAntiAliasing.shader`
- 서지: Unity Technologies / Packages/com.unity.render-pipelines.high-definition/Runtime/PostProcessing/Shaders/TemporalAntiAliasing.shader (Unity-Technologies/Graphics master) / https://raw.githubusercontent.com/Unity-Technologies/Graphics/master/Packages/com.unity.render-pipelines.high-definition/Runtime/PostProcessing/Shaders/TemporalAntiAliasing.shader
- 종류: 소스
- 확인 범위: 소스 파일(셰이더 파일 하나, WebFetch 요약. 포함된 .hlsl 구현은 열지 못함)
- 핵심: 이 TAA는 pixel shader 하나가 resolve 색을 SV_Target0에 쓰고 다음 history는 UAV(`_OutputHistoryTexture`)로 따로 쓴다(MRT가 아님). 속도 history도 UAV로 쓴다. 품질 등급에 따라 history를 bilinear(LOW, POST_DOF)로 읽거나 5탭 bicubic(MEDIUM, HIGH, TAAU)으로 읽고, 이웃 색은 Fetch4(gather)로 모은다. TAA 제외 화소는 stencil test로 건너뛰고 별도 passthrough 패스가 jitter를 제거한 색을 낸다. TAA는 다른 패스와 합쳐지지 않으며 history 복사도 별도 패스다.
- 비용 정보: 원문에 없음.
- 우리 파이프라인과의 관계: 상용 엔진이 "pixel shader + RT 하나 + history는 UAV" 구조를 쓰고, 저사양 등급에서 history 읽기를 bilinear 1탭으로 낮추며, 제외 화소를 stencil로 걸러낸다는 점이 확인된다. 우리 edge 패스 UAV 쓰기가 +23~29 µs였던 것과 달리 전체 화면 resolve 패스에서는 UAV 쓰기를 문제 삼지 않는 설계이므로, UAV 비용이 "패스 구조(discard 포함, 화소 일부만 쓰기)"에서 나온 것인지 구분할 근거가 된다. 해당 비용은 이 소스에 없다.
- 이미 시험했는지: 일부 겹침(stencil 선택 경로, UAV 쓰기 N)
- 이전 조사: 없음
- 근거 파일 번호: T2-21

#### S28 Pettineo, "Rendering the Alternate History of The Order: 1886", SIGGRAPH 2015 Advances in Real-Time Rendering
- 서지: Matt Pettineo (Ready At Dawn) / Rendering the Alternate History of The Order: 1886 / SIGGRAPH 2015 Advances in Real-Time Rendering in Games / https://advances.realtimerendering.com/s2015/rad_siggraph_advances_2015.pptx
- 종류: 발표
- 확인 범위: 슬라이드 전체와 발표자 노트(PPTX의 텍스트를 추출해 읽음, 그림 누락)
- 핵심: temporal AA를 MSAA resolve와 같은 compute shader에 합쳤다. resolve가 이미 이웃을 방문하므로 neighborhood min/max를 같은 단계에서 계산해 따로 읽지 않았다. 필터링되지 않은 subsample로 min/max를 구해 bilinear 표본보다 품질이 좋았다고 한다. 지터는 쓰지 않았고(카메라가 항상 움직여서, 지터는 카메라가 완전히 정지했을 때만 도움이 된다는 이유), 속도 buffer로 이전 프레임을 재투영해 지수 이동평균으로 누적했다.
- 비용 정보: PS4 GPU 시간표(해상도는 추출한 텍스트에 없음). resolve 단계 시간(ms): 색 fragment 2/coverage 2에서 custom resolve temporal 끔 0.41 → 켬 0.78, 2/4에서 0.61 → 1.02, 4/4에서 0.63 → 1.03. 즉 temporal을 합쳐 켰을 때 resolve가 +0.37~0.41 ms 늘었다(HW resolve 0.50~0.56 ms와 별도). 출하한 구성의 AA 총비용은 약 2.5 ms.
- 우리 파이프라인과의 관계: resolve를 다른 이미 도는 패스(여기서는 MSAA resolve)에 합쳐 neighborhood 읽기를 공유하는 설계의 선례다(FR이 하는 일과 같은 구조). 합친 뒤에도 temporal 몫이 약 0.4 ms 남았다는 점은 합치기가 history 읽기와 재투영 비용을 없애지 못한다는 참고. 우리 jitter 문제는 해당 없음(지터를 쓰지 않음).
- 이미 시험했는지: 일부 겹침(FR)
- 이전 조사: 없음
- 근거 파일 번호: T2-23

### 2.3 주제 3. 선택적·적응적 temporal

#### S29 Kim, "Temporally Stable Conservative Morphological Anti-Aliasing (TSCMAA)", Intel Code Sample v1, 2017년 4월
- 서지: Sungye Kim (기여: Alluru, David, Goyder, Karla, Khabiri, Lanka, Strugar, Xiao) / Temporally Stable Conservative Morphological Anti-Aliasing (TSCMAA) / Intel Developer Zone Code Sample v1, 2017-04 / https://www.intel.com/content/dam/develop/external/us/en/documents/tscmaa-codesample-v1.pdf
- 종류: 문서
- 확인 범위: 문서 전체(11쪽). 샘플 소스 코드(첨부 패키지)는 열지 못함. GameTechDev GitHub에는 TSCMAA 저장소가 없다(CMAA2 저장소에도 temporal 파일이 없음).
- 핵심: CMAA 패스와 TAA 패스를 이어 붙이고, 둘 다 edge 검출로 뽑은 후보 화소에만 indirect dispatch로 돌린다. TAA 후보는 CMAA 경계 후보의 50%만 쓰고(장면에서 맞춘 기본값, 조절 가능), 이 후보 화소만 history와 가중치 0.8로 섞는다. 나머지 화소는 CMAA 결과를 그대로 쓴다(가중치 0과 같다고 문서가 설명). history는 이전 TSCMAA 출력이고, 깊이 기반 reprojection과 5-tap Catmull-Rom 근사 샘플링, YCoCg 분산 클리핑을 쓴다. 문서에 서브픽셀 jitter(샘플 위치 흔들기)에 대한 서술이 없다("jitter"는 VR 머리 움직임 설명에만 나온다). 경계 후보를 어떤 기준으로 절반으로 줄이는지도 문서에 적혀 있지 않다.
- 비용 정보: Intel HD Graphics 630 1150 MHz, 눈당 1280×1280. 기본값에서 MSAA4x 품질 대비 약 40% 비용 감소, MSAA2x와 비슷한 성능이라고 적었다. 경계 화소 수 ±30%에 시간 10~15% 변화(Table 1), 해상도 2.56배·경계 수 동일에서 시간 1.59배, 경계 수도 1.91배일 때 2.12배(Table 2, 3). 절대 ms는 원문에 없음.
- 우리 파이프라인과의 관계: ERSP가 본뜬 구조의 원전이다. temporal 대상을 경계 화소로 한정하고 history 혼합도 그 화소에서만 한다. 문서에 jitter가 없으므로 "jitter를 켠 채 비경계 화소를 건너뛰어도 되는가"에 대한 답은 주지 않는다. 비경계 화소가 흔들리는 문제 자체가 이 설계에서 생기지 않는다(샘플 쪽 jitter 설정은 이 문서만으로 확인 불가).
- 이미 시험했는지: 예(ERDB/ERSP, 인계 문서 3, 4절 `experiment/final-smaa-demo-edge-t2xr` 계열)
- 이전 조사: 있음(Intel TSCMAA code sample)
- 근거 파일 번호: T3-01, T1-12, T5-16

#### S30 Intel, "Conservative Morphological Anti-Aliasing 2.0" 문서와 CMAA2.hlsl 소스(Strugar 외 Intel GameTech)
- 서지: Intel (저자란 비어 있음; CMAA2는 Filip Strugar, Intel) / Conservative Morphological Anti-Aliasing 2.0 / Intel Developer Zone article, 2018-09-04 갱신 / https://www.intel.com/content/www/us/en/developer/articles/technical/conservative-morphological-anti-aliasing-20.html ; 소스 https://github.com/GameTechDev/CMAA2 (CMAA2.hlsl)
- 종류: 문서 + 소스
- 확인 범위: 문서 전체, 소스는 CMAA2.hlsl 한 파일(raw 읽음, 요약 단위로 확인; 라인 단위 정독은 아님)
- 핵심: 경계 검출은 sRGB(luma) 이웃 차이 문턱 + 국소 대비로 약한 경계 제거, 결과를 화소당 4비트 경계 플래그로 저장한다(소스 기본 문턱 0.07, 국소 대비 0.10). 모양을 시작할 수 있는 화소만 후보 목록에 원자적으로 추가하고, ComputeDispatchArgsCS가 그 개수로 indirect dispatch 인자를 만든다. 문서는 pixel shader 스텐실 마스크는 마스크된 화소에도 스레드가 떠서 낭비가 있다고 비교한다. 소스에 history, jitter, temporal 로직은 없고 TSCMAA는 별도 변형이라고만 언급된다.
- 비용 정보: Bistro 4,800프레임 평균, 추가 ms. GTX 1080 1080p: FXAA 0.11, CMAA2 0.15, SMAA 0.30. Vega 64 1080p: 0.09 / 0.10 / 0.23. 4K, NUC8i7HVK 등 다른 열도 문서에 있음(Table 2).
- 우리 파이프라인과의 관계: 경계 후보 리스트 + indirect dispatch는 우리가 시험한 "패킹 목록 방식"의 원형이다. 경계 화소 선택이 현재 프레임의 raw edge에서 나오므로 history를 읽지 않는 현재 프레임 판정의 예다. 다만 이 구조는 화소 목록을 만드는 패스(원자 append)와 dispatch 인자 패스가 필요하고, 빈 compute 패스가 약 51 µs인 우리 측정과 비교하면 패스 수 비용이 크다.
- 이미 시험했는지: 예(패킹 목록 대신 화면 전체 마스크 compute와 비교한 AGENTS.md 4절, 인계 문서 6절 마지막 줄)
- 이전 조사: 있음(Strugar·Lake CMAA2)
- 근거 파일 번호: T3-02, T2-06, T5-17

#### S31 Marrs, Spjut, Gruen, Sathe, McGuire, "Adaptive Temporal Antialiasing", HPG 2018
- 서지: Adam Marrs, Josef Spjut, Holger Gruen, Rahul Sathe, Morgan McGuire / Adaptive Temporal Antialiasing / HPG '18, Vancouver, 2018-08 / https://doi.org/10.1145/3231578.3231579 (저자 사본 https://research.nvidia.com/sites/default/files/pubs/2018-08_Adaptive-Temporal-Antialiasing/adaptive-temporal-antialiasing-preprint.pdf)
- 종류: 논문
- 확인 범위: 본문 전체(4쪽, 저자 사본을 텍스트로 추출해 읽음)
- 핵심: 대부분의 화소에 일반 TAA를 그대로 돌리고, TAA가 실패할 화소를 보수적으로 가르는 분할 마스크(FXAA / TAA / ATAA 세 값)를 TAA 후처리 패스 안에서 만든다. 판정 순서는 (1) motion vector로 disocclusion 검사(결과가 다른 기준을 덮어쓰고 early exit 가능), (2) 이전 프레임들에서 ray tracing을 받았는지 저장한 "pixel classification history"(받았다면 몇 프레임 더 같은 분류 유지, 마스크가 깜빡이는 것을 막음, motion vector가 크게 바뀌면 초기화, 여기서도 early exit), (3) 현재·이전 프레임 작은 이웃의 휘도 변화, (4) 현재 프레임 깊이의 3×3 Sobel 크기 비교(깊이와 시간 휘도 변화에 같은 가중). 마스크는 half 정수 두 개를 32비트 하나에 묶어 저장한다. 필요한 화소에는 8×/4×/2× n-rooks 패턴으로 광선을 쏘며 이 레이는 temporal jitter를 쓰지 않는다. 광선 결과를 TAA history에 되먹여 다음 프레임에 그 화소가 다시 선택될 가능성을 낮춘다. 화면 밖에서 새로 들어온 disocclusion 화소에는 history가 필요 없는 FXAA를 그 화소에만 돌린다(카메라가 일반적으로 움직일 때 5% 미만의 화소, 전체가 새 프레임이면 최대 0.75 ms).
- 비용 정보: Titan V, 1920×1080, UE4 장면(Figure 1): ATAA 8× 18.4 ms, 4× 9.3 ms, 2× 4.6 ms(표준 TAA, 마스크, 적응 ray tracing, 그림자 ray 1개/광원 포함). Figure 3 시점에서 107,881 화소(5.2%)가 ray tracing 대상. 마스크 생성 비용을 따로 낸 수치는 원문에 없음.
- 우리 파이프라인과의 관계: (b) 이전 프레임 판정 저장의 직접 사례. 마스크 자체가 이전 프레임 판정을 history로 들고 오며 판정 첫 단계(motion vector 검사, early exit)는 history 샘플 없이 현재 프레임 데이터로 한다. 다만 판정 3번(시간 휘도 변화)은 이전 프레임 색을 읽는다. 이 논문의 대상은 TAA를 돌린 뒤 일부에만 추가 작업을 하는 구조라서, "TAA resolve를 건너뛴다"는 우리 목표와 방향이 반대다. 판정 기준과 pixel classification history 저장 방식만 참고 대상.
- 이미 시험했는지: 아니오(이전 프레임 분류 저장은 인계 문서 4, 6절에 없음)
- 이전 조사: 있음(Marrs 외 Adaptive Temporal Antialiasing, 일부만 읽음). 이번에 본문 전체를 읽음.
- 근거 파일 번호: T3-03, T4-20, T5-04

#### S32 Marrs, Spjut, Gruen, Sathe, McGuire, "Improving Temporal Antialiasing with Adaptive Ray Tracing", Ray Tracing Gems 22장 (2019)
- 서지: Adam Marrs, Josef Spjut, Holger Gruen, Rahul Sathe, Morgan McGuire / Improving Temporal Antialiasing with Adaptive Ray Tracing / Ray Tracing Gems (Haines, Akenine-Möller 편), Apress 2019, Chapter 22 / https://doi.org/10.1007/978-1-4842-4427-2_22 (저자 사본 https://research.nvidia.com/sites/default/files/pubs/2019-03_Improving-Temporal-Antialiasing//Marrs2019_Chapter_TemporalAntialiasingWAdaptiveRays.pdf)
- 종류: 논문(책 장, HPG 2018 ATAA의 확장판)
- 확인 범위: 장 전체(텍스트 추출). 표 22-1, 22-2의 숫자는 그림이라 추출되지 않아 읽지 못함.
- 핵심: S31을 확장해 판정 기준을 자세히 쓴다. 자동 분할은 (1) motion vector로 화면 밖 disocclusion과 물체 disocclusion을 판정(결과가 다른 기준을 덮어씀, early exit), (2) 3×3 컨볼루션으로 법선, 깊이, mesh ID, 휘도의 도함수를 구하는데 각각 단독으로는 부족하다고 평가한다(법선은 층진 물체와 undersampled 재질을 놓침, 깊이는 비스듬한 평면에서 false positive, mesh ID는 물체 내부를 놓침, 휘도는 휘도가 비슷한 경계를 놓침). (3) 현재 휘도와 history 위치 휘도의 비교. 중요한 부분은 "분할 history가 마스크를 시간적으로 안정시키는 데 중요하다. TAA에 매 프레임 서브픽셀 jitter가 걸리기 때문"이라는 설명이다(UE4 구현 절). 즉 현재 프레임 데이터로만 만든 화소 마스크는 jitter 때문에 프레임마다 흔들리고, 한 번 선택된 화소는 몇 프레임 더 같은 분류를 유지하게 해서 막는다. 대안으로 마스크를 ray tracing 전에 필터링하는 방법을 든다(광선이 더 늘어남). 한계 절은 마스크가 jitter 1샘플 기하만 보므로 서브픽셀 기하가 마스크에서 나타났다 사라지는 공간적 번갈음이 생긴다고 적었다.
- 비용 정보: GeForce RTX 2080/2070, 1080p, Modern House: 103,838 화소(5%)를 ray tracing 대상으로 선택, FXAA 패스 최대 0.75 ms(전체 새 프레임일 때), 카메라 이동 시 5% 미만 화소가 FXAA 대상. SSAA 대비 2~4배 빠르고, ray workload compaction(선택 화소 위치를 1차원 버퍼에 모아 dispatch)으로 13~29% 추가 개선, 다만 마스크가 프레임마다 달라 compaction이 항상 이득은 아니라고 밝혔다. 표의 ms 값은 읽지 못함.
- 우리 파이프라인과의 관계: (a)와 (b)를 한 곳에서 다룬 가장 직접적인 문헌. 현재 프레임 기반 판정(깊이, 법선, ID, 휘도)이 jitter 아래에서 프레임마다 바뀐다는 실패 모드와, 저장된 이전 프레임 분류로 막는 해법(마스크 32비트 하나에 두 정수)이 명시되어 있다. 저장 방식 비용은 마스크 텍스처 읽기·쓰기 한 번씩이라 우리 경계 raw edge 읽기 3곳과 같은 크기의 읽기이다(추정). 우리 ERSP는 현재와 이전 raw edge를 읽는 판정이라 이 방식과 유사한 위치에 있다.
- 이미 시험했는지: 부분적으로(ERDB의 차이 band가 정지 중 깜빡임을 막는 것, 인계 문서 4절). 이전 프레임 판정 저장을 지터 안정화에 쓰는 시험은 아니오.
- 이전 조사: 있음(Marrs 외 Adaptive Temporal Antialiasing, 일부만 읽음)의 확장판. 이번에 본문 전체를 읽음.
- 근거 파일 번호: T3-12

#### S33 Drobot, "Hybrid Reconstruction Antialiasing" (HRAA), SIGGRAPH 2014 Advances in Real-Time Rendering 발표 노트
- 서지: Michal Drobot (Ubisoft Montreal, Far Cry 4) / Hybrid Reconstruction Antialiasing / SIGGRAPH 2014 Advances in Real-Time Rendering in Games / https://www.advances.realtimerendering.com/s2014/drobot/HRAA_notes_final.pdf . 같은 내용의 책 장은 GPU Pro 6 (CRC Press, 2016) "Hybrid Reconstruction Antialiasing"(본문은 열지 못함). 저자·소속은 검색 결과와 노트 앞뒤 맥락으로 확인했고, 노트 PDF 안에는 제목 쪽 텍스트가 추출되지 않았다.
- 종류: 발표
- 확인 범위: 노트 PDF(86쪽)의 슬라이드 노트 텍스트 전체. 슬라이드 그림은 이미지라서 읽지 못했다.
- 핵심: 한 샘플 coverage에서 뽑은 공간 재구성(CRAA)과 시간적 supersampling을 합친다. temporal 부분은 Killzone Shadow Fall 방식의 확장으로 "실제 supersampling에는 서로 다른 두 프레임만 쓴다"(노트 50쪽). Motion flow 제약(disocclusion 정합)과 color flow 제약(색 신선도)을 걸고, color flow 제약은 정지 상태에서 jitter가 없는 결과를 보장한다고 적었다. 정지 위치에서 지수 history 방식은 누적 가중치 때문에 수렴하지 못한다고 지적한다. 유사성 검사는 SAD 등 이웃 비교로 하고 AMD GCN의 msad4를 쓸 수 있다고 적었다. 지수 history는 안정화에 편하지만 유한 길이 패턴에서 수렴하지 않아 고대비 디테일이 서서히 나타났다 사라지는 fizzing이 생긴다고 설명한다. 71쪽 노트에는 3×3 이웃에서 쓰는 빈도 기반 수용 기준(history가 평균에 가까우면 새 정보가 없고, 너무 멀면 변동으로 취급)이 있다. 이 노트에는 어느 화소가 temporal을 건너뛰는지에 대한 규칙, 경계에서만 temporal을 켜는 규칙, 비용 수치는 없다.
- 비용 정보: 원문(노트)에 없음
- 우리 파이프라인과의 관계: 2-phase로 두 프레임만 섞는 구조가 SMAA T2x와 같은 계열이고, 정지 구간에서 jitter 없이 안정되는 조건을 명시했다는 점이 resolve 비교 기준(같은 위상 비교, 우리 ERSP의 t와 t−2 검사)과 관련 있다. 화소 건너뛰기에 대한 직접 근거는 아니다.
- 이미 시험했는지: 부분적으로(같은 위상 색 비교, `experiment/edge-t2xr-phase-check` 3066d58)
- 이전 조사: 없음
- 근거 파일 번호: T3-06, T2-24, T4-04, T5-08

#### S34 Mcferron, Lake, "Checkerboard Rendering for Real-Time Upscaling on Intel Integrated Graphics", Intel white paper, 2018-08-09
- 서지: Trapper Mcferron, Adam Lake / Checkerboard Rendering for Real-Time Upscaling on Intel Integrated Graphics / Intel white paper, 2018-08-09 / https://intel.com/content/dam/develop/external/us/en/documents/checkerboard-rendering-for-real-time-upscaling-on-intel-integrated-graphics.pdf (샘플 https://github.com/GameTechDev/DynamicCheckerboardRendering)
- 종류: 문서
- 확인 범위: 본문 전체(28쪽, 텍스트 추출). 그림 안의 수치 막대는 읽지 못함.
- 핵심: 1/4 해상도 2x MSAA 렌더 타깃에 프레임마다 viewport를 지터해 두 프레임의 샘플이 체커보드로 합쳐지게 하고, 재구성 셰이더가 화소별로 판정한다. 의사코드: (1) 이번 프레임에 렌더된 화소면 그대로 읽고 끝, (2) 움직임이 없으면 이전 프레임 값을 읽고 끝, (3) motion vector로 이전 위치를 찾았는데 지터가 상쇄되어 정보가 없으면 현재 프레임의 상하좌우 평균으로 대체, (4) 선택적으로 이전 깊이와 현재 깊이 평균을 비교해 가려졌는지 판정하고(CSO) 가려졌으면 현재 프레임 이웃 평균, (5) 아니면 이전 프레임 값을 motion vector 오프셋으로 읽는다. 판정 입력이 motion vector, 현재/이전 깊이이며 이전 색 자체를 읽기 전에 거의 다 끝난다는 점이 특징이다. 가려짐 검사를 생략하는 방식(ASO)은 더 빠르고 화면이 움직이는 중이라 눈에 띄지 않는다고 설명한다. 미세한 카메라 이동에서는 색 대비가 큰 경계에 가장자리 crawl이 보이고, 이는 CMAA/FXAA/TAA가 줄여 준다고 적었다.
- 비용 정보: Intel Iris Pro 580(Skull Canyon, i7-6770HQ), 1080p, Atrium Sponza 비행 경로: 움직임이 1/4 해상도 texel보다 작은 구간에서 프레임 시간 약 5 ms 감소, 카메라 비행 평균 ASO +15%, CSO +12%, 셰이딩이 병목인 구간 최대 30% 감소(여기서 CSO 검사 비용이 이득을 깎음). 재구성 패스 단독 µs 수치는 원문에 없음.
- 우리 파이프라인과의 관계: temporal 처리 시간 줄이기가 아니라 셰이딩 비용 줄이기다. 관련 있는 부분은 판정 순서다. "움직임이 없으면 이전 값을 읽고 끝"이라는 단계와 "현재 프레임 깊이 이웃으로 가려짐 판정" 단계가 현재 프레임 데이터(motion vector, depth)로 이루어진다. 우리 ④의 velocity 패스 생략(정지 프레임)과 같은 발상.
- 이미 시험했는지: 일부(정지 프레임 velocity 생략은 FR/ERDB/ERSP에 있음). 현재 프레임 깊이만으로 가려짐을 거르는 방식은 아니오.
- 이전 조사: 없음
- 근거 파일 번호: T3-07, T1-13

#### S35 NVIDIA, "What is NVIDIA Adaptive Shading? Demystifying The Turing Feature That Boosts FPS Up To 15%" (Yang 외 I3D 2019 논문의 NVIDIA 해설)
- 서지: NVIDIA GeForce News (저자 표기 없음) / What is NVIDIA Adaptive Shading? / 연도 페이지에 없음(Turing 시기, Wolfenstein: Youngblood 기준) / https://www.nvidia.com/en-us/geforce/news/nvidia-adaptive-shading-a-deep-dive . 해설이 가리키는 원논문은 Lei Yang, Dmitry Zhdan, Emmett Kilgariff, Eric B. Lum, Yubo Zhang, Matthew Johnson, Henrik Rydgård, "Visually Lossless Content and Motion Adaptive Shading in Games", Proc. ACM Comput. Graph. Interact. Tech. (I3D 2019).
- 종류: 블로그(원논문 본문은 열지 못함, "확인 못 한 출처" 참조)
- 확인 범위: 블로그 전체
- 핵심: 화면을 16×16 타일로 나누고 타일마다 VRS 셰이딩 속도를 정한다. 현재 프레임을 래스터화하기 전에 타일 위치를 이전 프레임으로 reprojection하고, 그 영역의 내용에서 속도별 품질 손실을 추정해 문턱 아래인 가장 낮은 속도를 고른다(content adaptive). 카메라가 움직이거나 회전하면 모션 블러와 디스플레이 잔상 때문에 오차가 가려지는 점을 써서 속도를 더 낮춘다(motion adaptive). 기하 경계는 VRS를 켜도 항상 풀 해상도로 샘플링되고 줄어드는 것은 텍스처·조명 디테일뿐이라고 적었다. TAA와 호환된다고만 쓰고 TAA history와 낮은 속도의 상호작용은 설명이 없다.
- 비용 정보: 4K, GeForce RTX 2080 Ti, 정지 장면, Wolfenstein: Youngblood: Garage 98.4 기준 대비 Quality +6%, Balanced +9%, Performance +13%; Interior 98.7 대비 +8% / +12% / +17%(단위는 원문 표 기준, fps로 보임). 판정 패스 자체의 비용은 원문에 없음.
- 우리 파이프라인과의 관계: (c) 타일 단위 판정이면서 이전 프레임 데이터(reprojection)에서 판정하는 사례. 우리와 달리 이쪽은 셰이딩을 줄이는 쪽이고 temporal resolve를 건너뛰는 용도가 아니다. 타일 단위에서 "움직이는 구간일수록 오차가 가려진다"는 논리는 우리 정지 구간(jitter만 움직이는 화면)에는 거꾸로 적용된다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음(원논문은 있음, 초록만)
- 근거 파일 번호: T3-04

#### S36 du Bois, Kraft, Alston, "Integrating XeSS with Velocity and Luminance Adaptive Rasterization (VALAR)", Intel
- 서지: Marissa du Bois, Aria Kraft, Ani Alston / Integrating XeSS with Velocity and Luminance Adaptive Rasterization / Intel Developer article, 2024-11-21 갱신 / https://www.intel.com/content/www/us/en/developer/articles/technical/xess-velocity-and-luminance-adaptive-rasterization.html
- 종류: 문서
- 확인 범위: 문서 전체
- 핵심: Yang 2019의 content/motion adaptive shading을 바탕으로 한 Intel 구현. 이전 프레임 입력 이미지의 휘도(와 선택적으로 velocity)에서 compute 셰이더가 타일(Intel 8×8, 다른 업체 16×16)별 VRS Tier 2 shading rate 이미지를 쓴다. 타일 안 X, Y 휘도 차이 평균에서 축별 오차를 구해 JND 문턱과 비교하고 축마다 1x/2x/4x를 정한다. XeSS는 지터된 입력을 받는데 문서는 jitter와 타일 판정의 상호작용을 따로 설명하지 않는다.
- 비용 정보: Intel Arc A370M, 4K, XeSS-VALAR-Demo: pixel shader 호출 감소 약 1~2%(민감도 0.25), 15~20%(0.50), 30~34%(0.75). ms 수치는 없음. Weber-Fechner 모드는 근사 모드보다 VALAR 셰이더가 최대 30% 느림. 판정 compute 패스 비용은 native 버퍼 크기에 비례(원문).
- 우리 파이프라인과의 관계: (c) 타일 판정이 이전 프레임 입력으로 만들어진다는 점이 핵심. 문서가 밝힌 실패 모드는 쿼터 레이트(4×4 등)에서 coarse 화소가 temporal 정보를 덜 담아 XeSS와 함께 깜빡이거나 깨질 수 있다는 것, 셰이딩 속도 자체가 깜빡이면 temporal 불안정이 생긴다는 것이다. 판정이 프레임마다 바뀌는 방식은 jitter 아래에서 위험하다는 증거로 쓸 수 있다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T3-05

#### S37 Hollaender, Boubekeur, Eisemann, "Adaptive Supersampling for Deferred Anti-Aliasing", JCGT 2013
- 서지: Matthias Hollaender, Tamy Boubekeur, Elmar Eisemann / Adaptive Supersampling for Deferred Anti-Aliasing / Journal of Computer Graphics Techniques 2(1), 2013 / http://jcgt.org/published/0002/01/01/
- 종류: 논문
- 확인 범위: 본문 전체(논문 PDF 텍스트 추출)
- 핵심: 확대 G-buffer에서 화소마다 필요한 샘플 수 k를 현재 프레임 데이터만으로 정한다. 샘플 창 안 깊이 분산(k_d), 법선 원뿔 크기(k_n), 먼저 1샘플로 셰이딩한 결과 S의 4-이웃 휘도 범위(shading metric)를 쓰고 k = max(k_d, k_n)로 정한 뒤 shading 항을 함께 쓴다. 기하 항은 shading 항이 놓치는 서브 Nyquist 기하 디테일을 잡아 준다. 같은 k의 화소를 모아서 셰이딩하려고 stencil에 k를 쓰는 방안을 제시하지만, stencil과 depth 비교를 이용한 그룹화는 모든 테스트에서 약 20% 느렸고(shader stencil export가 표준이 아님), 스레드 divergence와 비일관 텍스처 접근 때문에 샘플 수를 절반으로 줄여도 시간이 절반이 되지 않는다고 밝혔다. temporal coherence는 후속 연구 과제로 남겼다.
- 비용 정보: GeForce GTX 480, 1024×768, Sponza(OpenGL): 2×2 기준 프레임 26.0 ms에서 22.9 ms, 샘플 비율 57.8%, PSNR 91.14 dB; 3×3 34.9에서 30.69 ms(샘플 53.4%); 4×4 57.48에서 51.68 ms(53.14%). 같은 표의 "stalled" 열도 있음.
- 우리 파이프라인과의 관계: (a) 현재 프레임 데이터만으로 건너뛸 화소를 판정하는 사례(깊이 분산, 법선 원뿔, 휘도 범위). SMAA의 edge 패스가 이미 현재 프레임 휘도 대비로 비슷한 판정을 한다는 점에서 새 정보는 아니다. 비용 면에서 교훈이 되는 부분은 화소를 걸러내도 GPU divergence 때문에 절감이 판정 비율만큼 나지 않는다는 점과, stencil/depth 마스크로 화소를 모으는 방식이 20% 느렸다는 보고다. 이 논문은 temporal을 다루지 않으며 지터 아래 깜빡임에 대한 분석이 없다.
- 이미 시험했는지: 아니오(현재 프레임 깊이·법선 기반 판정은 인계 문서에 없음. 경계 선택 자체는 ER/ERDB에서 함)
- 이전 조사: 없음
- 근거 파일 번호: T3-11

#### S38 Wihlidal, "4K Checkerboard in Battlefield 1 and Mass Effect Andromeda", GDC 2017 (슬라이드 일부)
- 서지: Graham Wihlidal (Frostbite Labs, EA) / 4K Checkerboard in Battlefield 1 and Mass Effect Andromeda / GDC 2017(파일명과 슬라이드 설명으로 추정, 슬라이드 텍스트에 학회 표기 없음) / https://www.slideshare.net/slideshow/4k-checkerboard-in-battlefield-1-and-mass-effect-andromeda/72810615
- 종류: 발표
- 확인 범위: 일부(슬라이드 약 100/154장분의 텍스트가 제공됨, SlideShare 텍스트를 도구가 요약한 결과). 일부만 확인했으므로 이 항목의 "없음"은 "읽은 범위에서 안 보임"이다.
- 핵심: 객체 ID와 primitive ID(31비트: 객체 14비트, primitive 17비트)를 색보다 높은 해상도로 만들고 EQAA로 depth와 ID를 색 샘플 수의 2배로 저장해, 체커보드 해상도의 색을 기하 인지 방식으로 재구성하는 설명이다. 읽은 범위에는 motion vector 처리, history 수용/거부, 정지 화소 처리, jitter에 대한 설명이 없었다.
- 비용 정보: PlayStation 4 Pro: 2160p 29.07 ms, 1800p 21.07 ms, 1800p 체커보드 15.99 ms. EQAA depth/stencil resolve 약 0.1 ms씩, HTILE 패치 복사 약 6 µs, 이 기법으로 단순 복사 대비 약 1 ms 절감. resolve에 FP16 명령을 쓰면 약 30% 개선(해당 패스 기준).
- 우리 파이프라인과의 관계: 체커보드 렌더링은 셰이딩을 절반으로 줄이는 기술이라 temporal resolve 시간과 직접 관련이 적다. 판정이 ID와 depth 같은 현재 프레임 데이터를 쓴다는 점만 참고한다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T3-15

#### S39 Jimenez, "Dynamic Temporal Antialiasing and Upsampling in Call of Duty", SIGGRAPH 2017 Advances in Real-Time Rendering
- 서지: Jorge Jimenez (Activision) / Dynamic Temporal Antialiasing and Upsampling in Call of Duty / SIGGRAPH 2017 Advances in Real-Time Rendering in Games (Digital Dragons 2018 재발표) / https://www.activision.com/cdn/research/Dynamic_Temporal_Antialiasing_and_Upsampling_in_Call_of_Duty_v4.pdf
- 종류: 발표
- 확인 범위: 슬라이드 PDF 전체(슬라이드 본문 텍스트 추출, 그림은 읽지 못함)
- 핵심: Filmic SMAA T2x를 해상도가 변하는 temporal upsampler(TU2x, TU4x)로 확장한 발표다. 우리 주제와 관련 있는 부분은 "Dynamic Subpixel Jittering"이다. 화면 움직임이 이미 서브픽셀 샘플을 바꿔 주므로 속도에 따라 지터를 다르게 쓰는 편이 낫다고 분석한다. 1x AA에서 속도 약 0.5 px면 지터를 끄는 편이 샘플 착지가 좋고(3 샘플), 속도 약 1 px면 2배 지터가 좋으며, T2x에서 1 px 속도는 잘 되지만 0.5 px에서는 안 좋다(1 샘플). 정점 셰이더에서 속도에 따라 지터 크기를 코사인으로 조절하는 식을 제시하고, 16개 Halton 지터가 움직일 때 1x나 2x 지터보다 꼭 낫지 않다고 결론한다("최적 샘플링은 속도에 따라 다르다"). 또 5-sample bicubic 대신 현재 프레임 이웃(이미 neighborhood clamp 때문에 읽어둔 값)으로 history 이웃을 추정하는 1-sample spatio-temporal bicubic을 소개한다.
- 비용 정보: PlayStation 4, 1920×1080 입력 T2x 0.8~0.99 ms(범위는 장면 구간), 1440×1080 TU2x 0.75~0.94 ms, TU4x 1.0~1.26 ms, 960×1080 TU2x 0.67~0.9 ms, TU4x 0.95~1.2 ms. 패스별 분해 없음.
- 우리 파이프라인과의 관계: 움직이는 구간에서 지터를 끄거나 줄이는 방식의 근거 문헌이다. 움직이는 화면에서 지터 없이도 샘플 착지가 괜찮다는 분석은 우리 선택 경로("이동 중 jitter가 없어 1X 모양")의 배경이 된다. 정지 구간(속도 0)에서는 지터가 필요하므로 이 방식으로 jitter를 끄고 resolve를 건너뛸 수는 없다. 1-sample spatio-temporal bicubic은 history 읽기를 줄이는 쪽(topic 1/2의 resolve 비용 감소)과 관련.
- 이미 시험했는지: 일부(선택 경로의 이동 중 jitter 없음, 인계 문서 3절 A-SEL)
- 이전 조사: 없음
- 근거 파일 번호: T3-10, T4-05

### 2.4 주제 4. history 거부와 잔상

#### S40 Karis, "High Quality Temporal Supersampling", SIGGRAPH 2014 Advances in Real-Time Rendering
- 서지: Brian Karis (Epic Games) / High Quality Temporal Supersampling / SIGGRAPH 2014 Advances in Real-Time Rendering in Games / https://de45xmedrsdbp.cloudfront.net/Resources/files/TemporalAA_small-59732822.pdf (advances.realtimerendering.com/s2014 에 pptx로 올라와 있음, 이번에는 위 PDF 사용)
- 종류: 발표
- 확인 범위: 슬라이드 전체(PDF 55쪽, pdftotext로 본문 추출)
- 핵심: 현재 프레임 3×3 이웃의 min/max(두 가지 이웃 범위를 평균해 둥글게 만든 모양)를 YCoCg 상자로 잡고, history를 clamp하지 않고 상자에 선분으로 clip한다(clamp는 색이 상자 모서리에 몰림). 속도 가중이나 깊이 비교는 "샘플마다 깊이가 다르고 음영이 바뀌어서" 신뢰하기 어렵다고 보고 neighborhood clamp를 주된 거부 수단으로 쓴다. 반투명 물체는 "Responsive AA" 재질 플래그로 stencil을 쓰고 TAA 패스가 stencil을 읽어 feedback을 최소로 한다. 깜빡임 방지로는 history가 clamp 경계 근처일 때 blend factor를 낮춘다(별도 저장 없음, 이전 시도는 alpha 채널에 분산 이력(clamp가 일어난 기억)을 저장하고 blend 계수를 줄였다가 회복시켰으나 반응성 문제 등이 있어 지금 방식으로 바꿨다고 서술).
- 비용 정보: 원문에 없음(ms 수치 없음, 슬라이드에는 '노이즈 필터는 추가 비용 없음'이라는 문장만 있고 clamp 비용 서술은 없음). 아래는 슬라이드 구조에서 읽은 것: clamp는 현재 프레임 3×3 이웃 읽기와 history 읽기 1회, Responsive AA는 stencil 테스트 1회.
- 우리 파이프라인과의 관계: resolve 비용 중 이웃 min/max 계산이 history 읽기와 함께 한 패스에 들어 있다. "history를 clamp 범위 근처에서 blend 낮춤"과 "alpha에 clamp 이력 저장"은 history 읽기 한 번으로 거부 신호를 얻는 선례다(이동/정지 모두). 단 SMAA T2x는 clamp 없이 같은 위상 비교로 가므로 직접 대체는 아니다.
- 이미 시험했는지: 아니오(우리 ERSP 계열은 clamp를 쓰지 않음).
- 이전 조사: 없음(brief의 이전 조사 목록에 없음)
- 근거 파일 번호: T4-01, T2-25, T5-02, T6-12

#### S41 Salvi, "An Excursion in Temporal Supersampling", GDC 2016 (NVIDIA)
- 서지: Marco Salvi (NVIDIA) / An Excursion in Temporal Supersampling / GDC 2016 Developer Tools & Techniques / https://developer.download.nvidia.com/gameworks/events/GDC2016/msalvi_temporal_supersampling.pdf
- 종류: 발표
- 확인 범위: 슬라이드 전체(56쪽, 발표자 노트 본문 추출)
- 핵심: 지난 프레임 resolve 색은 현재 프레임 샘플의 볼록 껍질 안에 있어야 일관적이라고 보고, 밖이면 segment를 껍질(실제로는 AABB)에 clip한다. AABB가 너무 느슨해 잔상이 생기는 경우를 줄이려고 현재 이웃 색의 평균 μ와 표준편차 σ로 상자를 만든다(variance clipping, γ=1 권장, 큰 γ는 안정성↑ 잔상↑). 원래 min/max 상자와 교차시켜 더 커지지 않게 한다. 1차·2차 moment를 blur 패스로 미리 필터링하면 큰 창(7×7)에서도 싸게 할 수 있다고 제안한다. variance가 줄면 history가 매번 현재색으로 리셋되어 정지 중에도 깜빡임이 생긴다고 경고한다(얇은 선이 jitter 때문에 샘플에서 빠질 때).
- 비용 정보: 원문에 없음(ms 수치 없음). 구조상 추가 비용은 이웃 3×3에서 첫 두 moment를 구하는 연산이고 history 읽기는 기존과 같다(이는 슬라이드 구조에서 읽은 것이며 원문이 수치로 밝힌 것은 아님). 큰 창은 moment를 미리 blur해 싸게 할 수 있다고 제안.
- 우리 파이프라인과의 관계: 거부 신호를 "이미 읽는 이웃에서 통계로 만든다"는 점이 핵심. 이웃 moment를 현재 프레임 패스에서 만들어 두면 resolve에서 history 읽기만 추가하면 된다. 정지 중 얇은 선 깜빡임 설명은 우리 1화소 선 조각남(④ 공통)과 같은 현상.
- 이미 시험했는지: 아니오.
- 이전 조사: 없음
- 근거 파일 번호: T4-02, T1-04, T3-14, T5-03, T6-13

#### S42 Xu, "Temporal Antialiasing in Uncharted 4", SIGGRAPH 2016 Advances in Real-Time Rendering
- 서지: Ke Xu (Naughty Dog) / Temporal Antialiasing in Uncharted 4 / SIGGRAPH 2016 Advances in Real-Time Rendering in Games / https://advances.realtimerendering.com/s2016/s16_Ke.pptx
- 종류: 발표
- 확인 범위: 슬라이드 전체(pptx 텍스트 추출, 91장, 그림은 못 봄; 발표자 노트는 없음)
- 핵심: 3×3 RGB min/max clamp(Dust 514 방식)가 풀, 어두운 곳의 밝은 조명 같은 고주파·고대비 영역에서 상자가 커져 잔상을 못 막는다는 것을 확인하고, 잔상을 일으키는 물체에만 수작업으로 stencil 2비트를 붙여 처리한다. TAA 셰이더가 현재와 이전 프레임의 stencil을 비교해 다르면 blend 계수를 1로 하여 history를 버리고, 그때는 현재색을 3×3 가우시안으로 흐린 값을 쓴다(새로 드러난 화소가 유난히 날카롭고 aliased 되기 때문). 가장자리는 AA를 위해 서로 다른 물체를 섞어야 하므로 3×3 이웃 stencil 중 하나라도 다르면 이 검사를 건너뛴다. 색 history는 선형 샘플, stencil history는 point 샘플이라 경계에서 1화소 두께 잔상이 남아 stencil 윤곽을 1화소 팽창시킨 버퍼를 따로 만들어 이전 프레임용으로 보관한다. blend 계수는 UE4 방식에 history가 clamp 근처일 때 감소 규칙을 더한다. 화면 밖 history는 감지해 계수를 1로 둔다.
- 비용 정보: PlayStation 4, 1080p. 메인 TAA 셰이더 0.8 ms 이하, sharpen 0.15 ms, stencil 팽창 셰이더 0.4 ms(별도 패스). motion vector 계산은 별도라고만 적음.
- 우리 파이프라인과의 관계: 비용 구조가 우리에게 중요하다. 검사에 필요한 것은 (현재 stencil 1회 + 3×3 이웃 stencil + history 쪽 stencil 1회)인데, 이웃 stencil 읽기와 "팽창 패스 0.4 ms"는 메인 셰이더의 절반이다. 우리 환경은 ④ resolve 전체가 31~41 µs이므로 별도 팽창 패스는 맞지 않다. stencil 마스크로 가림 해제 거부를 하는 방식은 (b) 카메라+물체 이동 잔상용이며, 우리 강체 object velocity(ERSP-OV)가 같은 목적을 velocity로 달성했다.
- 이미 시험했는지: 부분적(object velocity로 같은 잔상은 처리, stencil 마스크 방식 자체는 아니오).
- 이전 조사: 없음
- 근거 파일 번호: T4-09, T5-13

#### S43 Valient, "Taking Killzone Shadow Fall Image Quality into the Next Generation", GDC 2014 (Guerrilla Games)
- 서지: Michal Valient (Guerrilla Games) / Taking Killzone Shadow Fall Image Quality into the Next Generation / GDC 2014 / https://www.guerrilla-games.com/media/News/Files/GDC2014_Valient_Killzone_Graphics.pdf
- 종류: 발표
- 확인 범위: 슬라이드 전체(112쪽, 텍스트 추출; 슬라이드 그림 세부는 안 봄)
- 핵심: 멀티플레이 960×1080 체커보드(홀짝 화소 번갈아 렌더링)에서 이전 두 반해상도 프레임을 보관하고 N과 N-2의 색 이웃 유사도와 motion 연속성을 검사해, 비슷하면 N-1 화소를 받아들이고 아니면 N에서 보간한다. 같은 위상끼리 비교하므로 jitter의 영향을 받지 않는다. TAA 쪽은 history 약 16프레임 분량을 쌓고 "색 유사도" 기준으로 blend하며, 반사에는 이웃 색 범위를 쓴다. 볼륨 버퍼에는 `lerp(current, previous, 0.5*saturate(similarity))` 식으로 색·깊이 유사도로 가중한다. 재투영은 "motion이 일관적이고 색이 비슷한 안전한 경우에만" 한다고 쓴다.
- 비용 정보: 해당 부분에 ms 수치 없음. 체커보드 재투영 전체가 "보통 80% 성능 향상"이라고만 나옴.
- 우리 파이프라인과의 관계: 우리 같은 위상 비교(t와 t-2, sRGB 1.5/255)의 원형. 이 슬라이드는 비교 위치가 N과 N-2라는 것과 motion 연속성을 함께 본다는 것까지만 알려 주고, 비교용 N-2 읽기의 비용이나 저장 방식은 적지 않았다. 카메라 정지 중 물체 잔상(a)을 막는다.
- 이미 시험했는지: 예(ERSP 규칙 5, `experiment/edge-t2xr-phase-check` 3066d58).
- 이전 조사: 없음
- 근거 파일 번호: T4-03

#### S44 Ikkala 외, "k-DOP Clipping: Robust Ghosting Mitigation in Temporal Antialiasing", SIGGRAPH Asia 2024 Technical Communications
- 서지: Julius Ikkala, Tuomas Lauttia, Pekka Jääskeläinen, Markku Mäkitalo (Tampere Univ.) / k-DOP Clipping: Robust Ghosting Mitigation in Temporal Antialiasing / SA Technical Communications '24 (Tokyo, 2024-12) / DOI 10.1145/3681758.3697996 / https://webpages.tuni.fi/vga/publications/k_DOP_clipping_Ikkala2024.pdf
- 종류: 논문
- 확인 범위: 본문 전체(4쪽, 부록 셰이더 코드는 안 봄)
- 핵심: 현재 이웃 색의 AABB 대신 축을 임의로 고른 k-DOP(16~32축)로 볼록 껍질에 더 가깝게 clip한다. RGB/YCoCg AABB는 이웃에 없는 색(예: 자홍)을 통과시켜 잔상을 만든다. 축 수가 늘수록 잔상은 줄고 시간이 늘며, variance clipping(γ=1)은 잔상을 더 줄이지만 shimmer가 늘어 안정성과 잔상이 항상 맞바꿈이라고 측정으로 보였다. 한계: 이웃 색 범위 안에 들어가는 잔상색(어두운 배경 위 검은 물체 등)은 clip으로 못 잡으며, 현재 프레임 이웃에 의존하지 않는 방법이 필요하다고 썼다.
- 비용 정보: GTX 1080 Ti, TAA 패스 1000프레임 평균(해상도는 본문에 안 적혀 있음; 학회 프로그램 소개에는 1080p라고 되어 있으나 논문 본문에서는 확인 못 함). Grass 장면: RGB 0.449 ms, YCoCg 0.452, 32-DOP 0.662, 16-DOP(장면 최적 축) 0.538, RGB+Var 0.465, YCoCg+Var 0.451, 32-DOP+Var 0.665 ms. Asphalt: RGB 0.428, YCoCg 0.465, 32-DOP 0.635, 16-DOP 0.528 ms. RTX 3090에서는 AABB 약 160 µs, 32-DOP 210 µs. variance clip 자체는 시간에 영향 거의 없음.
- 우리 파이프라인과의 관계: clip 계열 비용을 AABB에 +60~200 µs(1080 Ti)로 보여 준다. 우리 resolve 전체가 31~41 µs이므로 clip 계열 도입은 비용 면에서 쓸 수 없고, 이 논문에서 쓸 수 있는 부분은 "현재 이웃 색에만 의존하는 거부는 이웃 색 범위 안의 잔상을 못 잡는다"는 한계 진술뿐이다(우리 같은 위상 비교가 이 한계를 보완).
- 이미 시험했는지: 아니오(SMAA T2x에는 clamp가 없고 같은 위상 비교와 band를 쓴다).
- 이전 조사: 있음(k-DOP, 본문은 이번에 읽음)
- 근거 파일 번호: T4-06

#### S45 Herveau, Piochowiak, Dachsbacher, "Minimal Convolutional Neural Networks for Temporal Anti Aliasing", HPG 2023
- 서지: Killian Herveau, Max Piochowiak, Carsten Dachsbacher / Minimal Convolutional Neural Networks for Temporal Anti Aliasing / High-Performance Graphics 2023 (Delft), pp. 33-41 / DOI 10.2312/hpg.20231134 / https://cg.ivd.kit.edu/publications/2023/neuraltaa/2023_neuraltaa.pdf
- 종류: 논문
- 확인 범위: 3~6절 본문(구조, 입력, 비용, jitter 처리), 결과 절 일부
- 핵심: 4층 합성곱 신경망이 화소마다 5×5 필터 커널 둘을 예측해 현재 프레임 색과 재투영된 이전 출력의 가중합을 만든다. 입력은 현재 RGB, motion vector, depth, 이전 출력 RGB와 학습되는 상태 채널 5개(RNN의 hidden state)이고 history 거부와 보정을 명시적 clamp 없이 네트워크가 학습으로 대신한다. 재투영은 Catmull-Rom. jitter 순서(Halton 2,3)마다 서로 다른 가중치 집합을 쓰는 것이 성능을 올렸다. 저자 평가에서 variance clipping TAA보다 얇은 선 깜빡임과 잔상이 적었다.
- 비용 정보: RTX 3060, TensorFlow(Python, 32비트) 비최적화 구현, 640×480에서 프레임당 거의 200 ms(대부분 Catmull-Rom 구현), 순수 네트워크 추론은 3 ms 이하. 연산량은 작은 네트워크 기준 화소당 약 18,740 FLOP(곱셈-덧셈 정의는 원문 식), 전체 50,000 FLOP/화소 미만. 저자 서술로 TensorRT 등 최적화 전 수치.
- 우리 파이프라인과의 관계: resolve 하나가 31~41 µs인 우리에게 화소당 수만 FLOP는 맞지 않는다. 실시간 µs 수준에 쓸 수 없다. 얻을 것은 "jitter 위상별로 다른 가중치/규칙을 쓰면 위상 차이가 만드는 오거부를 줄인다"는 관찰 정도이며, 우리 T2x는 이미 위상이 2개뿐이라 같은 위상끼리 비교하는 구조와 일치한다.
- 이미 시험했는지: 아니오.
- 이전 조사: 있음(brief 목록, 본문은 이번에 읽음)
- 근거 파일 번호: T4-11

#### S46 Zeng 외, "Temporally Reliable Motion Vectors for Real-time Ray Tracing", CGF (Eurographics) 2021
- 서지: Zheng Zeng, Shiqiu Liu, Jinglei Yang, Lu Wang, Ling-Qi Yan / Temporally Reliable Motion Vectors for Real-time Ray Tracing / Computer Graphics Forum 40(2), pp. 79-90 / DOI 10.1111/cgf.142616 / https://sites.cs.ucsb.edu/~lingqi/publications/paper_trmv.pdf
- 종류: 논문
- 확인 범위: 3~4절 occlusion 부분, 성능 절, 결론. 그림과 그림자·글로시 반사 절은 훑기만.
- 핵심: 가림 해제로 새로 드러난 화소는 일반 motion vector가 가림 물체 위에 떨어져 history를 못 쓰거나(SVGF는 거부해서 과도하게 흐려짐), 쓰면 잔상이 생긴다. 이 논문은 가림 물체의 움직임을 한 번 더 따라가는 "dual motion vector"(역투영 다음 순투영)로 이전 프레임에서 색이 비슷한 위치를 찾는다. 단 색을 그대로 복사하면 반복 무늬가 생겨서 입사 radiance를 저장하는 방법을 쓴다. clamp(Salvi 방식)는 가림 물체 색이 배경과 전혀 달라서 이 경우 잔상을 못 막는다고 보인다.
- 비용 정보: NVIDIA TITAN RTX, 1920×1080, 500프레임 평균. 새 motion vector로 바꾼 비용은 0.23 ms 이하(원문: "always less than 0.23 ms"). 노이즈 제거 전체는 SVGF와 비슷한 약 3.11 ms/프레임(효과별), 간접광 radiance 저장은 색 재사용 대비 약 1.5 ms 증가. 래스터 TAA에 그대로 대응하는 수치는 아님.
- 우리 파이프라인과의 관계: 레이트레이싱 노이즈 제거용이고 rasterized SMAA에는 직접 못 쓴다. 가림 해제(c)에서 일반 clamp가 약하다는 정량 근거와 "가림 물체의 이동량으로 올바른 history 위치를 예측"하는 발상 정도만 의미가 있다. 우리 rigid object velocity가 비슷한 방향(가림 물체의 이동 보정)이다.
- 이미 시험했는지: 아니오(강체 object velocity는 다른 접근).
- 이전 조사: 있음(brief 목록, 본문 일부는 이번에 읽음)
- 근거 파일 번호: T4-12

#### S47 Schied, Peters, Dachsbacher, "Gradient Estimation for Real-Time Adaptive Temporal Filtering" (A-SVGF), HPG 2018 / PACMCGIT
- 서지: Christoph Schied, Christoph Peters, Carsten Dachsbacher / Gradient Estimation for Real-Time Adaptive Temporal Filtering / Proc. ACM Comput. Graph. Interact. Tech. 1(2), Article 24, 2018 (HPG 2018) / DOI 10.1145/3233301 / https://cg.ivd.kit.edu/publications/2018/adaptive_temporal_filtering/adaptive_temporal_filtering.pdf
- 종류: 논문
- 확인 범위: 서론, 3절(temporal gradient 정의, gradient 샘플 구성), 5.3절 성능, 5.4 한계. 4절 응용(그림자, RAE)은 훑기만.
- 핵심: history를 쓸지 판단하는 신호(temporal gradient)를 얻으려면 "같은 표면 위치"의 이전과 현재 음영을 비교해야 하는데, 현재 프레임 샘플은 매 프레임 위치와 난수가 달라 직접 비교가 안 된다. 그래서 3×3 화소마다 이전 프레임의 표면 샘플 1개를 현재로 순투영(forward projection)하고 같은 난수로 현재 프레임에서 다시 음영해(예산 일부를 gradient에 전용) 양쪽을 비교하며, 이 희소한 gradient를 à-trous 필터로 조밀화해 누적 계수 α를 정한다. 현재 깊이로 가려진 순투영 샘플은 버린다. Salvi 계열의 clamp와 달리 "같은 위치 비교" 방식이라 조명/그림자 변화도 잡는다.
- 비용 정보: NVIDIA Titan Xp, 1920×1080, 60 Hz Dungeon 장면에서 temporal filter 전체가 항상 2 ms 미만이고, gradient 샘플링과 재구성 전체 파이프라인이 1 ms 미만. 서문에서 "1080p에서 2 ms". 구현은 비주얼리티 버퍼와 GPU atomic을 요구한다.
- 우리 파이프라인과의 관계: 이 논문이 보이는 구조는 "거부 판정을 화소 전체가 아닌 3×3 층당 1표본의 희소 샘플로 하고 이웃 화소로 번지게 한다"는 것이다. 우리 같은 위상 비교(N vs N-2)는 이미 같은 위치 비교이고, 이를 3×3 층당 1화소에서만 하고 나머지는 필터로 채우는 것은 가능한 방향이나, 필터 패스가 추가되면 우리 구조에서 비싸다(빈 패스 약 51 µs). 그러므로 이 논문의 직접 적용 가능성은 낮고 "희소 판정"이라는 발상만 참고.
- 이미 시험했는지: 아니오.
- 이전 조사: 있음(brief 목록의 A-SVGF, 본문은 이번에 읽음)
- 근거 파일 번호: T4-14

#### S48 Malan, "Real-Time Global Illumination and Reflections in Dust 514", SIGGRAPH 2012 Advances (임시 업스케일 부분)
- 서지: Hugh Malan (CCP) / Real-Time Global Illumination and Reflections in Dust 514 / SIGGRAPH 2012 Advances in Real-Time Rendering in Games / https://advances.realtimerendering.com/s2012/CCP/Malan-Dust_514_GI_reflections(Siggraph2012).pptx
- 종류: 발표
- 확인 범위: 발표자 노트 전체(pptx 텍스트 추출). GI/반사 부분은 읽지 않고, "720p→1080p 시간 누적 업스케일"과 정적/변화 판정 부분(노트 26~42)을 읽음.
- 핵심: neighborhood clamp 계열의 원형. 화소가 "정적인지 변하는지"를 속도 버퍼 없이 **색**으로 판정한다. 해당 화소의 누적 색이 현재 저해상도 프레임 이웃 색의 범위(bounding box) 안이거나 매우 가까우면 정적으로 보고 누적하고, 아니면 누적을 버리고 현재 프레임만 쓴다. 색 분산, 휘도 분산, 휘도 범위 등과 비교했을 때 "색 범위(extent)"가 고대비 가장자리 근처에서 판정이 안정적이어서 가장 좋았다고 한다. 변화 판정이 난 화소에서도 색 범위가 작으면(평탄한 색) 이전 프레임 기여를 작게, 범위가 크면 크게 해서 평탄 영역 잔상을 막는다. 누적 가중 `1/(k+1)`는 history 색의 **alpha 채널에 저장**했다고 설명(상태를 같은 텍스처의 alpha에 둠). 1화소 폭 선이 jitter 때문에 프레임마다 위치가 바뀌어 "급변"으로 판정되는 문제를 지적하고, 이웃을 더 읽거나 이전 프레임을 더 읽는 것은 PS3에서 감당할 수 없다고 한다(5개 쌍선형 읽기가 한계).
- 비용 정보: PlayStation 3, 1280×720 → 1920×1080. 업스케일(누적 포함) 패스 3 ms, 대체한 FXAA 1.4 ms를 빼면 순증 1.6 ms. 삼중 버퍼를 2개로 줄여 RSX 메모리 9.2 MB 추가. 판정 항목별 비용은 원문에 없음.
- 우리 파이프라인과의 관계: (1) 판정이 "현재 프레임 이웃과 history 색 비교" 한 번뿐이라 history 읽기가 필수라는 구조를 확인해 준다(핵심 질문의 반대 사례). (2) 누적 상태를 alpha에 두는 방식은 별도 읽기 없이 history 읽기와 함께 얻는 상태 저장의 사례. (3) 1화소 선이 jitter 때문에 변화로 오판되는 현상은 우리 1화소 선 조각남 문제와 같은 원인이다(정지·이동 모두).
- 이미 시험했는지: 아니오(색 범위 판정은 ERD, ERD5가 비슷, 인계 문서 6절 "이웃 색 범위 검사(ERD, ERD5) 탈락").
- 이전 조사: 없음
- 근거 파일 번호: T4-18

### 2.5 주제 5. 얇은 선과 subpixel 구조 보존

#### S49 Wu 외, "Real-Time Neural Hair G-Buffer Anti-Aliasing", SIGGRAPH Asia 2026 (arXiv 2605.17557)
- 서지: Chenghao Wu, Yuefan Shen, Tao Huang, Kai Yan, Zahra Montazeri, Kui Wu / Real-Time Neural Hair G-Buffer Anti-Aliasing / SIGGRAPH Asia 2026 conference paper, arXiv v1 2026-05-17, v3 2026-08-31 / https://arxiv.org/abs/2605.17557 (HTML 판 https://arxiv.org/html/2605.17557v3)
- 종류: 논문
- 확인 범위: 초록 전체, HTML 본문의 요약본(4.1, 4.2, 6, 7절 내용). 원문 PDF는 크기 제한(10 MB 초과)으로 직접 못 읽음. 수식, 그림은 못 봄.
- 핵심: 이전 조사에서 인용된 논문이며 존재함을 열어서 확인했다. strand 기반 머리카락 G-buffer를 1 spp 입력에서 복원한다. 색이 아니라 화소당 coverage("fractional hair visibility")와 tangent를 신경망으로 공간 복원한 뒤, 이전 출력을 motion vector로 재투영하고 motion vector 차이 항을 넣은 순환 모듈로 residual을 더한다. support mask logit으로 머리카락 밖 예측을 억제하며, neighborhood clamp 같은 명시적 history 거부 규칙은 신경망 경로에 없다고 한다.
- 비용 정보: 1920×1080에서 공간 모듈 0.6 ms, temporal 누적 0.3 ms, analytic 필터 0.1 ms, 합 1.0 ms(동적 장면, 표 2). 표 1(정지 장면)은 0.8 ms. 비교 TAA 0.1/0.2 ms, DLSS·FSR 0.5~0.8 ms. GPU 이름은 원문에 없고 14,592 코어, 96 GB VRAM으로만 적혀 있다.
- 우리 파이프라인과의 관계: 머리카락 전용이며 신경망이라 ④ 대비 비용이 100배 이상이다. 직접 쓸 수는 없고, "얇은 구조는 색이 아니라 coverage를 별도 채널로 복원해 temporal 단계에 넘긴다"는 구조만 참고된다.
- 이미 시험했는지: 아니오
- 이전 조사: 있음(서지 인용만, 본문은 이번에 처음 읽음)
- 근거 파일 번호: T5-01

#### S50 Chajdas, McGuire, Luebke, "Subpixel Reconstruction Antialiasing for Deferred Shading", I3D 2011
- 서지: Matthäus G. Chajdas, Morgan McGuire, David Luebke / Subpixel Reconstruction Antialiasing for Deferred Shading / ACM SIGGRAPH Symposium on Interactive 3D Graphics and Games (I3D) 2011 / https://research.nvidia.com/sites/default/files/pubs/2011-02_Subpixel-Reconstruction-Antialiasing/I3D11.pdf
- 종류: 논문
- 확인 범위: 본문 전체(PDF 텍스트 추출, 그림은 못 봄)
- 핵심: 1x shading 격자는 유지하고 depth·normal 기하 샘플만 4~16개/화소로 늘려, 화소 안 기하 샘플 위치별로 joint bilateral 필터로 shading을 복원한다. 1x 입력에서 얇은 형상은 연속 edge가 없어 MLAA가 그 edge를 지워 버리지만, 기하 샘플이 그 정보를 듬성듬성 잡고 있어 SRAA는 edge를 복원한다고 한다(그림 10, 자전거 살과 고리). 한계도 적었다: 1x shading Nyquist 아래의 아주 얇은 형상(상자의 얇은 홈)에서는 품질이 가장 낮고, 균일 영역에서는 흐려진다.
- 비용 정보: GTX 480. 1280×720에서 SRAA 1.8 ms(4x 기하 샘플, depth+normal), 1920×1080에서 4.15 ms(표 1, depth+normal), depth만 쓰면 1920×1080에서 2.11 ms. 4x 복원은 화소당 G-buffer 58번 읽음. 추가 G-buffer 생성이 1280×720에서 1.4 ms.
- 우리 파이프라인과의 관계: "얇은 형상의 존재는 depth/normal 같은 기하 정보가 이미 갖고 있다"는 점을 이용하는 공간 방식의 대표 사례. 우리 쪽에는 깊이 버퍼가 이미 있어(DX11 + camera/depth reprojection) 깊이로 선 위치를 검출해 weight 패스에서 쓰는 구조의 근거가 된다. 그러나 SRAA는 서브샘플 G-buffer 추가 렌더가 필수라 우리 화면 한 번 읽기 2.5 µs 기준으로는 수백 µs 규모다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T5-09

#### S51 Jimenez, Masia, Echevarria, Navarro, Gutierrez, "Practical Morphological Anti-Aliasing", GPU Pro 2 (2011)
- 서지: Jorge Jimenez, Belen Masia, Jose I. Echevarria, Fernando Navarro, Diego Gutierrez / Practical Morphological Anti-Aliasing / GPU Pro 2 (ed. W. Engel), A K Peters 2011, pp. 95–113 / https://graphics.unizar.es/papers/JimenezMLAA.pdf (저자 사본)
- 종류: 논문(책 장)
- 확인 범위: 결과·논의 절(1.5, 1.6)과 초록. 알고리즘 본문의 패턴 처리는 얇은 선과 직접 관계가 없어 읽지 않음.
- 핵심: MLAA는 edge로 검출된 실루엣의 패턴 유형(L/Z/U)으로 coverage를 추정하는 방식이라, 한계로 "MSAA와 달리 subpixel 형상을 복원할 수 없다"고 직접 적었다. 얇은 선은 1x 입력에 연속 edge가 없어서 AA 대상이 되지 않거나 패턴 오분류로 흐려진다.
- 비용 정보: 720p에서 Xbox 360 3.79 ms, GeForce 9800 GTX+ 0.44 ms. 8x MSAA 평균 5 ms 대비 11.80배 빠르다고 보고(여러 게임 평균).
- 우리 파이프라인과의 관계: 우리 SMAA 공간 단계의 전신. 1x 공간 패스는 1화소 선을 정의상 복원하지 못한다는 근거(1X 기준선에서도 선이 끊기는 이유). 이 방향에서 얻을 개선은 없고, 한계를 확인하는 용도.
- 이미 시험했는지: 아니오
- 이전 조사: 없음(MLAA 원전 Reshetov는 이전 조사, 이 장은 별개)
- 근거 파일 번호: T5-10

#### S52 Epic Games, "Thin Geometry Detection in TSR" (Unreal Engine 5.9 문서)
- 서지: Epic Games / Thin Geometry Detection with Temporal Super Resolution / Unreal Engine documentation (UE 5.9 표기, 도입 버전은 문서에 없음) / https://dev.epicgames.com/documentation/en-us/unreal-engine/thin-geometry-detection-with-temporal-super-resolution
- 종류: 문서
- 확인 범위: 문서 전체(웹 요약기로 읽음). 셰이더 소스(TSR .usf)는 열지 않음.
- 핵심: TSR의 neighbor clamp가 Nanite 잎, 머리카락, 가는 edge 같은 sub-pixel 형상의 history를 거부해서 깜빡임이 생긴다고 진단한다. 부분 coverage 화소가 지터에 따라 전경/배경을 오가므로 history가 매 프레임 버려진다는 설명이다. 해결은 (1) depth와 GBuffer shading model ID에서 depth 변화가 있는 sub-pixel 군집을, 그리고 depth edge와 고대비 휘도 선을 별도 문턱으로 검출하고, (2) 화소별 coverage를 시간 이동평균으로 추정해 참 coverage 비율로 수렴시키고 통계 검정으로 장면이 바뀌면 리셋하며, (3) 부분 coverage 화소일수록 neighbor clamp 경계를 더 풀어주는 것이다. 고대비 선은 확률적 OR로 누적하고 무작위 감쇠(영역 안에서 더 느림)로 유지한다. 화소별이 아니라 군집 단위로 억제하려고 gated spatial diffusion을 쓴다. 한계로 법선 맵 세부와 균일한 밀집 평행선은 신호가 없어 못 잡는다고 인정한다.
- 비용 정보: "공짜가 아니다"라고만 하고 µs, ms 수치는 원문에 없음. 추가 compute 패스 3개(GBuffer coverage 측정, 검출과 edge 분석, weight relaxation)가 생긴다. 번역(translucency) 속도 패스가 async compute 겹침을 막는 비용이 가장 크다고 함.
- 우리 파이프라인과의 관계: 얇은 선 처리가 "공간 단계(깊이·휘도 대비 검출)에서 coverage/선 마스크 → 시간 이동평균 → clamp 완화"의 세 단계로 이루어진다는 구조의 실제 사례. 검출 입력이 현재 프레임 depth와 휘도뿐이라 history 읽기가 필요 없는 검출 단계가 있다. 그러나 coverage 이동평균과 선 누적 자체가 화면 크기 텍스처의 history 읽기·쓰기이므로 우리의 count read, 사슬 누적과 같은 종류의 비용이다. 별도 compute 패스 3개는 빈 compute 패스 약 51 µs 기준이면 우리 예산(④ temporal 55~66 µs)을 넘는다.
- 이미 시험했는지: 부분적으로 예(얇은 선 누적 사슬 T4~TF, `-thin-chain` 5a7dde5). 깊이 기반 검출은 아니오.
- 이전 조사: 없음
- 근거 파일 번호: T5-12

#### S53 NVIDIA, "DLSS Super Resolution Programming Guide" 310.6.0, 절 3.6.4 "Conservative raster on Motion Vector for thin features"
- 서지: NVIDIA / NVIDIA DLSS Super Resolution (version 310.6.0) Programming Guide, 2026-03 / https://raw.githubusercontent.com/NVIDIA/DLSS/main/doc/DLSS_Programming_Guide_Release.pdf (GitHub NVIDIA/DLSS 저장소 doc 폴더)
- 종류: 문서
- 확인 범위: 3.6.4절 전문, 3.7.4절 troubleshooting 일부, 알려진 한계(feature tracking) 절, 실행 시간 표 일부(PDF 텍스트 추출)
- 핵심: 얇은 기하는 입력 해상도의 rasterizer가 놓쳐서 화면에서 들락거린다. 놓친 프레임에는 색도 motion vector도 입력에 없으므로 DLSS가 이전에 그려진 그 물체를 배경의 motion vector에 잘못 대응시켜 구멍이 유지된다. 권장 우회책은 그 물체의 motion vector만 conservative rasterization(D3D11.3/12)으로 그리는 것이다. 색이 못 잡아도 velocity가 그 화소를 덮으므로 history가 물체와 함께 움직인다. 문서는 이것이 만병통치약이 아니고 DLSS가 history를 버리기로 결정할 수도 있다고 인정한다. 알려진 한계 절에는 아주 얇은 물체(전선), 작은 입자, 스크롤 텍스처, motion vector 누락 물체에서 feature tracking이 약해 DLSS가 특징을 지우거나 잔상을 낼 수 있다고 쓰여 있다.
- 비용 정보: 이 기법의 비용은 원문에 없음. DLSS 자체 실행 시간(Performance 모드, 입력은 출력의 1/4 화소, 호출 라이브러리 단독 측정): RTX 2080 Ti, 출력 1920×1080, 프리셋 E/F에서 0.41 ms(표의 행·열 정렬이 추출에서 애매해 이 값만 적음).
- 우리 파이프라인과의 관계: 문제 구조가 우리와 같다. 지터 때문에 선이 어떤 프레임에서 래스터화되지 않으면 그 화소의 velocity와 color가 모두 배경 값이라 history가 선과 함께 움직이지 못한다. 우리 velocity 패스는 깊이로 camera velocity를 계산하므로 velocity가 화소 단위 배경 값이다. 지오메트리 패스에서 conservative raster로 velocity를 따로 그리는 방식은 렌더러의 draw 변경이 필요하다. 우리 velocity는 깊이에서 계산하므로 놓친 선 화소에는 배경 깊이가 들어 있어 같은 효과를 내지 못한다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T5-15

#### S54 Lipp, Jarabo, Wimmer, Bode, "High-Performance Real-Time Implicit Strand-Based Hair Rendering via Software Rasterization", PACMCGIT 2026
- 서지: Lukas Lipp, Adrian Jarabo, Michael Wimmer, Lukas Bode / High-Performance Real-Time Implicit Strand-Based Hair Rendering via Software Rasterization / Proc. ACM Comput. Graph. Interact. Tech. 9(4), Article 58, 2026-07 / https://www.cg.tuwien.ac.at/research/publications/2026/LIPP-2026-HAIR/LIPP-2026-HAIR-paper.pdf (arXiv 2607.04230)
- 종류: 논문
- 확인 범위: 3.3절(필터), 4절 품질·성능, 한계 절 전후 내용(PDF 텍스트 추출, 그림 못 봄)
- 핵심: 1 spp에서 머리카락이 끊기는 문제를 temporal이 아니라 공간 한 패스로 푼다. 두 층을 같은 프레임에 쓴다. 화소 중심을 지나는 strand만 기록하는 중심 샘플층과, 화소에 닿는 모든 strand를 atomic min으로 기록하는 conservative 층이다. 필터 한 번(7×7 커널)에서 conservative 층에는 있는데 중심 샘플층에는 빠진 화소를 이웃 중심 hit 화소의 shading으로 "승격"해 끊긴 strand를 잇고, 접선 방향 blur를 건다. 투명도는 접선 방향 띠 안에서 중심 hit 수 대비 conservative hit 수의 비로 추정한다. conservative 단독은 고립 strand가 굵은 선이 되어 쓰지 않는다. 저자들은 temporal filtering 통합을 향후 과제로 남겼다(한계 절).
- 비용 정보: RTX 5080, 1920×1080(표 1). 재구성 필터는 보통 구성에서 약 0.6 ms를 더한다(그림 5 캡션의 분할 시간, 장면 해상도는 그림에 명시 없음). 먼 거리에서는 conservative 층의 atomic 경합으로 4.5 ms까지 급증, LOD를 켜면 0.4 ms. 필터 품질이 MSAA 4~8x에 가깝고 성능은 MSAA 2x에 가깝다고 보고.
- 우리 파이프라인과의 관계: "얇은 선이 있는 화소 정보를 같은 프레임에서 두 층으로 저장하고 한 번의 공간 패스에서 연결한다"는 구조로, 조사 목표(공간 패스 수준 비용으로 선 보존)에 가장 가까운 설계다. 다만 원 입력이 strand 래스터화(소프트웨어 래스터 + conservative 쓰기)여서 우리처럼 완성된 색 이미지만 받는 후처리에는 conservative 층이 없다. 우리 쪽 대응물은 깊이 버퍼의 최소/최대 같은 이미 있는 정보가 될 수 있으나 이는 추정이다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T5-18

#### S55 Tafuri, "Strand-based Hair Rendering in Frostbite", SIGGRAPH 2019 Advances in Real-Time Rendering
- 서지: Sebastian Tafuri (Frostbite) / Strand-based Hair Rendering in Frostbite / SIGGRAPH 2019 Advances in Real-Time Rendering in Games course / https://www.advances.realtimerendering.com/s2019/hair_presentation_final.pdf. 소속은 발표 텍스트에서 "Frostbite"만 확인함.
- 종류: 발표
- 확인 범위: 렌더링 절(스트랜드 폭, MSAA, visibility buffer, 중복 제거, 성능)과 노트. 산란, 시뮬레이션 절은 읽지 않음.
- 핵심: strand 폭이 화소보다 얇으면 끊기거나 사라지므로 tessellation 시 화소 크기에 맞춰 폭을 늘려야 하지만, 그러면 굵은 스파게티처럼 보이고 overdraw가 커진다고 명시한다. MSAA만 켜면 얇은 모양은 유지되나 overdraw가 늘어난다. 해법은 visibility buffer + MSAA 래스터 후 screen-space shading, 화소 안에서 비슷한 샘플은 한 번만 shading하는 sample dedup(약 2배 속도)이다. TAA 언급은 없다.
- 비용 정보: PS4, 900p, MSAA 없음, 모든 strand 렌더: 긴 머리 렌더 4.5 ms(strand 1만 개, 24만 점), 짧은 머리 1.9 ms(1.5만 개, 7.5만 점). 발표자가 WIP라고 명시.
- 우리 파이프라인과의 관계: 얇은 형상은 폭을 늘려 보존하면 굵어지고 샘플을 늘리면 비용이 는다는 trade-off의 선례. 후처리 SMAA에는 적용 불가.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T5-19

#### S56 Wyman, McGuire, "Hashed Alpha Testing", I3D 2017
- 서지: Chris Wyman, Morgan McGuire (NVIDIA) / Hashed Alpha Testing / ACM SIGGRAPH Symposium on Interactive 3D Graphics and Games (I3D) 2017, San Francisco / https://casual-effects.com/research/Wyman2017Hashed/Wyman2017Hashed.pdf
- 종류: 논문
- 확인 범위: 초록, 2~5절 일부, 결과(표 1과 비용 문장). 알고리즘 수식은 읽지 않음.
- 핵심: alpha 마스크가 붙은 울타리 철선, 잎이 거리가 멀어지면 5화소 폭에서 1화소 폭으로 깎이다 사라지는 현상(그림 3)이 TAA 이전의 입력 단계에서 생긴다고 진단하고, 고정 임계값 대신 객체 공간 좌표 해시로 임계값을 정해 안정된 노이즈로 형상 면적을 유지한다. 화소 규모 노이즈를 TAA가 시간 평균으로 처리하게 한다. 한계로 래스터 격자가 너무 성긴 경우(billboard 자체가 화면에 안 잡힘)는 풀지 못하며 conservative rasterization이나 multisampling이 줄여 준다고 적었다.
- 비용 정보: GTX 1080, 1920×1080에서 hashed alpha test가 프레임당 0.1~0.3 ms를 더한다(본문 문장, 장면 의존).
- 우리 파이프라인과의 관계: 얇은 선의 일부 원인(alpha test 소실)이 AA 이전 재질 단계에 있다는 근거. 우리 후처리 SMAA 바깥이라 직접 적용 불가이며, Minecraft 돌 이음매와 Bistro 의자 다리는 alpha test 형상이 아니라 기하/질감 선이므로 해당하지 않을 가능성이 크다(추정).
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T5-21

#### S57 Wang, Wyman, He, Sen, "Decoupled Coverage Anti-Aliasing", HPG 2015
- 서지: Yuxiang Wang, Chris Wyman, Yong He, Pradeep Sen / Decoupled Coverage Anti-Aliasing / High Performance Graphics 2015 / https://research.nvidia.com/sites/default/files/pubs/2015-08_Decoupled-Coverage-Anti-Aliasing/hpg15_DCAA.pdf
- 종류: 논문
- 확인 범위: 초록과 도입, 결과 서두(PDF 텍스트 추출). 알고리즘 상세와 성능 표 열 대응은 못 확인.
- 핵심: MSAA처럼 visibility 샘플을 많이 두되 depth, normal, coverage를 분리해 소수 표면으로 합치고(decoupled) 화소당 약 64개 visibility 상당의 coverage map을 유지해, 8x MSAA에도 남는 미세 기하(나뭇가지, 건물 디테일) 에일리어싱을 줄인다. 결과 절은 일반 경우에 시간적 아티팩트가 없다고 쓴다. "화소 안 얇은 형상의 coverage를 색과 따로 저장해 나중 단계에서 쓴다"는 해석적 AA 계열의 사례.
- 비용 정보: GeForce GTX 980, 1920×1080에서 장면별 AA 시간이 수 ms~수백 ms(표 1). 열 대응을 추출 텍스트에서 확인하지 못해 개별 수치는 적지 않음.
- 우리 파이프라인과의 관계: 지오메트리 패스에서 coverage를 만드는 방식이라 후처리 SMAA를 쓰는 우리 파이프라인에는 적용 불가이고 비용도 수 ms로 우리 µs 예산과 거리가 크다. 구조적 시사점(coverage를 색과 분리해 저장)만 참고.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T5-22

### 2.6 주제 6. SMAA T2x 자체와 재투영 기초

#### S58 Jimenez, Echevarria, Sousa, Gutierrez, "SMAA: Enhanced Subpixel Morphological Antialiasing", Computer Graphics Forum (Eurographics 2012)
- 서지: Jorge Jimenez, Jose I. Echevarria, Tiago Sousa, Diego Gutierrez / SMAA: Enhanced Subpixel Morphological Antialiasing / Eurographics 2012, CGF 31(2) / https://www.iryoku.com/smaa/downloads/SMAA-Enhanced-Subpixel-Morphological-Antialiasing.pdf , https://diglib.eg.org/items/a3a20587-e6cb-4685-acba-4b325bafe0a9
- 종류: 논문
- 확인 범위: 본문 전체(PDF를 텍스트로 변환해 4.3~4.4절, 5절 결과·비교 절 읽음)
- 핵심: 논문은 T2x를 "SMAA 1x 기능에 temporal supersampling을 더한 모드", 4x를 "S2x를 temporal로 흔든 모드"로 정의한다(1TX/2TX라는 이름은 논문에 없고 1x/T2x/S2x/4x만 쓴다). 두 프레임을 반 화소씩 흔들어(±0.25) 렌더하고, 모드별로 area 텍스처를 subsample 위치만큼 오프셋한다. 이전 프레임은 재투영하고, 이전 화소의 가중치를 w = 0.5·max(0, 1−K|v_c−v_p|)로 줄이며 K=30이다(식 6, 7). 재투영만으로는 disocclusion 잔상이 남아 velocity 가중이 필요하고, 이 경우 그 화소는 temporal AA가 안 되고 morphological 부분이 대신 처리한다고 쓴다. morphological AA가 화소를 섞으면 velocity map은 계단 그대로라 trail이 남으므로, velocity 크기를 color 버퍼 alpha에 넣어 SMAA가 color와 함께 처리하게 한다("공짜"로 처리된다고 서술).
- 비용 정보: NVIDIA GTX 470, 1080p에서 SMAA 1x 1.02 ms, T2x 1.32 ms, S2x 2.04 ms, 4x 2.34 ms. temporal supersampling의 추가 비용은 "0.3 ms"(논문 5절 Discussion). velocity 생성과 resolve 패스를 따로 나눈 수치는 없다.
- 우리 파이프라인과의 관계: ④의 설계 원본. 가중 w의 입력인 이전/현재 velocity 차이를 alpha에 실어 전달하는 구조가 우리 neighborhood 패스의 velocity alpha(인계 4절 "velocity alpha 계산 제거" 항목)에 해당한다. 원 설계는 모든 화소에서 resolve(이전 프레임 읽기)를 하는 구조이며, 건너뛰는 화소 판정은 다루지 않는다. 이동/정지 구분 없음.
- 이미 시험했는지: ④ 자체(O-T2X-R). velocity alpha 제거는 인계 4절에 있음.
- 이전 조사: 있음(서지만)
- 근거 파일 번호: T6-01, T1-09, T2-12, T3-08, T5-05

#### S59 iryoku/smaa, `SMAA.hlsl` 참조 구현 (SMAAResolvePS, SMAA_REPROJECTION)
- 서지: Jimenez 외 / SMAA.hlsl / 공개 소스 https://github.com/iryoku/smaa (raw: https://raw.githubusercontent.com/iryoku/smaa/master/SMAA.hlsl)
- 종류: 소스
- 확인 범위: 소스 파일(SMAA.hlsl 전체를 내려받아 temporal 관련 줄 190~230, 455~485, 1250~1340 확인)
- 핵심: T2x는 헤더 주석상 jitter (0.25,−0.25)/(−0.25,0.25)(y축 아래에서 위), subsampleIndices float4(1,1,1,0)/(2,2,2,0)로 정한다. SMAAResolvePS는 재투영을 켜면 velocity를 point 샘플해 부호를 뒤집고, 현재 화소와 `texcoord+velocity`의 이전 화소를 point 샘플해 alpha에 담긴 velocity 크기의 차이(`abs(a_c²−a_p²)/5`)로 가중 0.5·saturate(1−sqrt(delta)·SCALE)(기본 SCALE 30, 범위 0~80)을 정해 lerp한다. 재투영을 끄면 화소별 위치 그대로 50/50 혼합이다. neighborhood 블렌딩 패스는 blend weight가 전부 0인 화소(분기 `dot(a,1)<1e-5`)에서 color 한 번과 velocity 한 번만 읽고 alpha에 sqrt(5·|v|)를 넣는다. 헤더는 이전 depth 버퍼를 저장하는 방식이 정적 지오메트리에는 velocity 버퍼의 대안이라고 적는다.
- 비용 정보: 원문에 없음
- 우리 파이프라인과의 관계: resolve 패스 자체의 정확한 원형. 화소 한 개당 읽기가 velocity 1 + 현재 1 + 이전 1이고 이 읽기들이 resolve 비용의 대부분이다(인계 5절). neighborhood 패스가 이미 "blend weight 0이면 일찍 반환"하는 분기를 갖고 있어, 그 분기를 resolve 건너뛰기 판정의 입력으로 쓸 수 있는지가 쟁점이다. 그 판정에는 jitter 때문에 현재 프레임이 이전 위상과 다른 화소로 흔들리는 문제가 남는다.
- 이미 시험했는지: ④가 이 구현. 경계 선택(ER/ERDB/ERSP)은 인계 6절.
- 이전 조사: 없음
- 근거 파일 번호: T6-02, T2-09, T4-17

#### S60 Jimenez, "Filmic SMAA: Sharp Morphological and Temporal Antialiasing", SIGGRAPH 2016 Advances in Real-Time Rendering course
- 서지: Jorge Jimenez (Activision) / Filmic SMAA: Sharp Morphological and Temporal Antialiasing / SIGGRAPH 2016, Advances in Real-Time Rendering in Games course / https://advances.realtimerendering.com/s2016/Filmic%20SMAA%20v7.pptx
- 종류: 발표
- 확인 범위: 슬라이드 143장 텍스트와 발표자 노트 전체(pptx를 내려받아 슬라이드 XML의 텍스트만 추출해 읽음)
- 핵심: Filmic SMAA T2x는 두 단계로 나뉜다. (1) jitter를 푸는 temporal resolve(현재 N, 이전 N-1, 색 비교는 N과 N-2), (2) 그 뒤에 지수 history를 적용하는 temporal filter. 입력이 jitter에서 이미 안정된 뒤에 filter를 걸기 때문에 neighborhood clamp가 jitter 깜빡임을 만들지 않고, 같은 jitter 위상끼리(N과 N-2, N-1과 N-3) 비교하는 "color weighting"으로 disocclusion·무 velocity 물체의 잔상을 줄인다. temporal filter는 temporal contrast(현재와 history 차이)가 문턱 이하인 화소를 아예 건너뛰고, 처리할 화소를 deferred queue("temporal edges")에 넣어 소비한다. 노트에는 "temporal bilateral filter"로 설명된다. color weighting은 휘도를 프레임마다 저장하고 2×2 블록을 Gather로 비교해 읽기를 18개에서 2개로 줄였다고 한다. velocity는 8비트 두 구간 선형 인코딩, compute로 합성과 반해상도 다운샘플을 하면 7.91 MB에서 0.98 MB로 줄고, 가장 가까운 velocity 찾기를 10 샘플에서 gather 3번으로 줄인다. history는 Catmull-Rom 9탭(모서리 4개 생략한 5탭도 오차 작음)으로 샘플하되 temporal edge에서만 쓴다. jitter resolve의 재투영에는 Iñigo Quilez식 smoothstep 분수 좌표를 쓴 값싼 보간을 제안한다.
- 비용 정보: PS4, 1080p에서 Filmic SMAA 전체 0.75~1.05 ms(공간+temporal), 원본 구현보다 약 2배 빠르다고 함. 공간 부분만 0.774 ms에서 0.475 ms로(deferred queue, LDS 등). contrast-aware quincunx 0.02 ms(PS4 1080p). temporal 패스만의 시간은 원문에 없음.
- 우리 파이프라인과의 관계: 핵심 질문과 가장 가깝다. (a) "temporal contrast 문턱 아래 화소는 filter 생략 + 처리 화소 deferred queue"는 resolve 건너뛰기의 선례지만, jitter resolve 자체는 전 화소에 하고 건너뛰기는 그 뒤의 exponential filter에만 적용한다. 즉 jitter를 켠 채 jitter resolve를 건너뛰는 방법은 제시하지 않는다. (b) 같은 위상 비교(N, N-2)는 우리 ERSP의 "같은 위상 색 비교"와 같은 발상이다. (c) 반해상도 8비트 velocity와 velocity 합성은 camera velocity 패스(약 25 µs)와 velocity 읽기 비용에 닿는다. 적용은 이동/정지 모두.
- 이미 시험했는지: 같은 위상 색 비교는 ERSP(3066d58)에서 시험함. 반해상도 velocity, deferred queue로 temporal 소비, color weighting의 Gather 2×2는 아니오(인계 6절의 Gather G는 경계 선택 읽기에 대한 것이라 다름).
- 이전 조사: 없음
- 근거 파일 번호: T6-03, T4-08, T5-07

#### S61 Nehab, Sander, Lawrence, Tatarchuk, Isidoro, "Accelerating Real-Time Shading with Reverse Reprojection Caching", Graphics Hardware 2007
- 서지: Diego Nehab, Pedro V. Sander, Jason Lawrence, Natalya Tatarchuk, John R. Isidoro / Accelerating Real-Time Shading with Reverse Reprojection Caching / Graphics Hardware 2007 (Eurographics) / DOI 10.2312/EGGH/EGGH07/025-036 , https://gfx.cs.princeton.edu/pubs/Nehab_2007_ARS/NehEtAl07.pdf
- 종류: 논문
- 확인 범위: 본문 전체(PDF 11쪽을 텍스트로 변환해 3~6절 읽음, 7절 결과는 요약 수준)
- 핵심: 현재 화소의 이전 프레임 위치(vertex shader가 이전 행렬로 변환해 보간)에서 이전 depth와 비교해 cache hit/miss를 정한다(bilinear로 재구성한 depth가 맞지 않으면 miss). hit 경로와 miss 경로를 나누는 방법으로 동적 분기, 또는 2패스 early-Z(hit 패스에서 miss 화소만 depth를 밀어 두고 둘째 패스에서 miss 화소에만 비싼 셰이더를 실행)를 쓴다. lock-step 때문에 블록 안에 miss가 하나만 있어도 블록 전체가 느려지므로 공간적 일관성이 중요하다고 설명한다. 캐시를 주기적으로 갱신하는 정책(타일 단위, 무작위 2×2 단위)과, 같은 값을 여러 번 resample하면 고주파가 감쇠된다는 점을 서술한다.
- 비용 정보: 화소당 나눗셈 1회와 텍스처 읽기 2회(캐시 depth, payload)가 추가된다고 서술. 정점 변환이 두 배. 성능 이득은 효과별 fps로만 제시(예: 입체 렌더 28 fps에서 39~44 fps, 타일/무작위 갱신으로 35 fps에서 60~67 fps). µs 수치는 원문에 없음.
- 우리 파이프라인과의 관계: resolve의 depth 기반 disocclusion 판정(우리 ④ reprojection의 "depth" 쪽)과 같은 구조. hit 판정이 이전 프레임 depth 읽기를 요구하므로 "history를 읽지 않고 판정"하는 경우는 아니다. 다만 (1) miss 화소만 따로 비싼 경로로 보내는 early-Z/stencil 2패스 방식, (2) 블록 단위 분기 비용은 resolve 건너뛰기를 stencil이나 타일로 구현할 때 참고가 된다. 이동/정지 모두 해당.
- 이미 시험했는지: 아니오(인계 문서의 stencil 선택 경로는 edge 화소 대상이며 depth hit/miss 분기는 아님)
- 이전 조사: 없음
- 근거 파일 번호: T6-04, T1-03, T2-17, T4-15

#### S62 Yang, Nehab, Sander, Sitthi-amorn, Lawrence, Hoppe, "Amortized Supersampling", ACM TOG (SIGGRAPH Asia 2009)
- 서지: Lei Yang, Diego Nehab, Pedro V. Sander, Pitchaya Sitthi-amorn, Jason Lawrence, Hugues Hoppe / Amortized Supersampling / ACM Trans. Graph. 28(5), SIGGRAPH Asia 2009 / DOI 10.1145/1618452.1618481 , https://hhoppe.com/supersample.pdf
- 종류: 논문
- 확인 범위: 본문 전체(6쪽 PDF를 텍스트로 변환해 3~8절과 부록 일부 읽음)
- 핵심: 재투영 시 bilinear 재샘플링이 반복되면 history가 번진다는 점을 분석해(식 11, 모션의 소수부 속도와 smoothing factor에 의존), 번짐을 줄이는 방법을 제시한다. 화면 해상도 4개의 subpixel buffer를 두고 매 프레임 하나만 갱신(0,1,2,3, … 대신 번짐과 drift를 줄이는 불규칙 순서)하며, 읽을 때는 네 버퍼에서 번짐이 적은 쪽에 가중해 모은다. 화소별 smoothing factor α를 유효 sample 수와 속도에서 정해 번짐 한도를 지킨다. 정지 장면에서는 이전 추정이 그대로 반환되어 번짐이 없다고 서술한다.
- 비용 정보: AMD HD4870, 1024×768. 움직이는 절차적 장면에서 no AA 140 fps, jittered reprojection 88 fps, amortized 63 fps, 4×4 SS 11 fps(그림 1). 메모리는 backbuffer 약 3 MB에 대해 27 MB 추가. µs 단위 패스 시간은 원문에 없음.
- 우리 파이프라인과의 관계: ④ resolve가 history를 bilinear 대신 point로 읽는 점(SMAA.hlsl)과 대비된다. 이동 중 history 번짐 문제와 "정지면 재샘플링이 없다"는 관찰은 정지 구간 resolve 생략 후보(화소 이동량이 0이면 읽기 한 번 없이 현재 프레임만 쓸 수 있는지)에 닿는다. 그러나 이 논문의 판정도 이전 버퍼 읽기를 포함한다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T6-05, T1-10

#### S63 Herzog, Eisemann, Myszkowski, Seidel, "Spatio-Temporal Upsampling on the GPU", I3D 2010
- 서지: Robert Herzog, Elmar Eisemann, Karol Myszkowski, H.-P. Seidel / Spatio-Temporal Upsampling on the GPU / ACM SIGGRAPH Symposium on Interactive 3D Graphics and Games (I3D) 2010, pp. 91-98 / DOI 10.1145/1730804.1730819 , https://people.mpi-inf.mpg.de/alumni/d4/2016/rherzog/Papers/spatioTemporalUpsampling_preprintI3D2010.pdf (저자 preprint)
- 종류: 논문
- 확인 범위: 본문 전체(preprint를 텍스트로 변환해 3~5절, 표 1 읽음). 학회·쪽수·DOI는 검색 결과의 서지 정보로 확인(preprint 본문에는 학회명이 없음).
- 핵심: 매 프레임 저해상도(4×4 창의 한 위치)만 새로 shading하고 나머지는 이전 프레임에서 motion flow로 가져와 채운다. 현재 프레임 공간 upsampling과 재투영한 history의 비중을, 이전 값과 현재 값의 시간 gradient(차이를 공간 저역통과로 정규화한 값)로 화소마다 정해서 정지 화소는 history를 신뢰하고 변화가 큰 화소는 공간 쪽을 쓴다. 이 gradient 정규화가 깜빡임을 막는다고 쓴다. 저자들은 motion vector가 0인 특수 경우를 따로 다뤄 봤지만 품질이 같았고 motion vector 저장을 더 해 둘 이유가 없었다고 적는다.
- 비용 정보: GeForce GT 280, 1280×1024, 4×4 창. upsampling 시간만 Jeep 장면 1.1 ms, Horses (AO) 1.1 ms, (AO+GI) 1.6 ms, Elephant 1.8 ms(표 1, "ms"는 upsampling 단계). motion vector 계산 overhead는 모든 실험에서 1 ms 미만.
- 우리 파이프라인과의 관계: 화소별 "현재 대비 history 차이"로 history 사용 여부를 정하는 구조가 ERDB의 차이 band와 같은 계열이다. 이 판정은 history를 읽어야 얻을 수 있다. 이전 프레임 판정을 저장하는 변형은 아니다. 정지 프레임에서 velocity 0 특수 처리가 이득이 없었다는 서술은 우리 측정(정지에서 camera velocity 패스 생략 −24.5 µs)과 반대 방향이지만, 그쪽은 별도 velocity 버퍼를 안 쓰는 구조라 단순 비교는 안 된다.
- 이미 시험했는지: 차이 band는 ERDB(인계 4절)에서 시험함. 시간 gradient를 저해상도(2×2 등)로 계산해 재사용하는 방식은 아니오.
- 이전 조사: 없음
- 근거 파일 번호: T6-06

#### S64 Scherzer, Yang, Mattausch, "Exploiting Temporal Coherence in Real-Time Rendering", SIGGRAPH Asia 2010 Courses (강의 노트)
- 서지: Daniel Scherzer, Lei Yang, Oliver Mattausch / Exploiting Temporal Coherence in Real-Time Rendering / SIGGRAPH Asia 2010 Courses (서울, 2010-12) / https://www.cg.tuwien.ac.at/research/publications/2010/scherzer2010d/scherzer2010d-paper.pdf (노트 판 2010-09-23)
- 종류: 문서(강의 노트)
- 확인 범위: 일부(1~3절 reverse reprojection cache 전체, 특히 3.2.5 제어 흐름과 3.4.1 오버헤드, 4.2 amortized sampling 훑어봄; 5~7절 object space culling 부분은 읽지 않음)
- 핵심: reverse reprojection cache(RRC)를 구현할 때 hit/miss 분기를 1패스(셰이더 안 if), 2패스(첫 패스에서 miss 화소를 discard해 depth를 남기고 둘째 패스에서 depth test로 miss만 실행), 3패스(payload 읽기와 나머지 shading을 분리)로 나누어 비교한다. GPU 동적 분기는 연속된 큰 영역에서만 효율적이라 1패스는 이득이 거의 없고, 무작위 갱신은 2×2(또는 4×4) 블록 단위로 맞춰야 한다고 서술한다(화소 shader가 2×2 quad로 실행되므로). 평균 프레임 시간을 T(n)=h(n)·T_hit+(1−h(n))·T_miss로 모델링하며, 이득은 T_hit와 T_miss의 차이와 hit율이 결정한다고 쓴다.
- 비용 정보: 절대 시간 수치는 본문에서 얼마 못 확인함(그래프로만 제시, 원문에 µs 없음). 모델식과 "refresh quad 1×1에서 2×2로 가면 시간이 크게 준다"는 정성 결과.
- 우리 파이프라인과의 관계: 핵심 질문과 직접 닿는다. 화소별로 "resolve 불필요"를 판정해 같은 패스 안에서 분기하면 quad/warp 안에 한 화소라도 resolve가 필요하면 블록 전체가 비용을 내므로 건너뛰기 이득이 줄어든다(우리 ERSP가 FR보다 느린 이유의 일부일 수 있음, 가설). 이 문헌의 대안은 판정을 2×2 이상 블록에서 하거나 pass를 나누는 것이고, 우리 측정에서 빈 compute 패스 약 51 µs, edge 패스 UAV +23~29 µs라 패스를 나누는 쪽은 비용이 높다. 이동/정지 모두 해당.
- 이미 시험했는지: 패스 분리 후보(near mask 패스)는 인계 6절 "edge 패스에서 경계 근처 마스크 작성"에서 탈락. 블록 단위 판정은 아니오.
- 이전 조사: 없음
- 근거 파일 번호: T6-07

#### S65 Yang, Liu, Salvi, "A Survey of Temporal Antialiasing Techniques", Computer Graphics Forum 39(2) (Eurographics 2020 STAR)
- 서지: Lei Yang, Shiqiu Liu, Marco Salvi (NVIDIA) / A Survey of Temporal Antialiasing Techniques / CGF 39(2), pp. 607-621, Eurographics 2020 STAR / DOI 10.1111/cgf.14018 , http://behindthepixels.io/assets/files/TemporalAA.pdf (NVIDIA 연구 페이지가 연결한 저자 배포본)
- 종류: 논문(STAR)
- 확인 범위: 본문 전체(PDF를 텍스트로 변환해 1~7절 읽음, 8절 이후 관련 기법은 훑음)
- 핵심: TAA를 sample accumulation과 history validation(rejection/rectification) 두 요소로 정리한다. jitter 수열은 Halton/Sobol처럼 어느 부분수열도 고르게 퍼진 것을 권하고 UE4는 Halton(2,3) 8샘플, Inside는 16샘플, SMAA T2x는 Quincunx를 쓴다고 정리한다. motion vector는 움직이는 물체 화소만 저장하고 stencil로 표시하며, 나머지 화소는 TAA 패스에서 depth와 이전/현재 view-projection 행렬로 즉석에서 재구성하는 방식(UE4 기본)이 framebuffer 대역폭을 아끼는 방법으로 소개된다. 반복 bilinear 재샘플링은 번짐이 쌓이므로 Catmull-Rom 근사(bilinear 5회), BFECC 등을 쓴다. 6.3절은 jitter 때문에 매 프레임 현재 샘플이 달라져 history rectification이 정지 장면에서도 clip/clamp를 일으켜 깜빡이거나 누적이 꺼지는 문제를 별도로 서술하고 완화법(motion coherency 검사, 수렴 시간 조절, 공간 contrast 변화 추적)을 든다.
- 비용 정보: UE4 TAA 패스 0.14 ms(1920×1080), 0.24 ms(2560×1440), 0.52 ms(3840×2160), TAAU(2× 업샘플) 0.15/0.24/0.50 ms, NVIDIA RTX 2080 Ti(표 1). 이 수치에는 motion vector 생성 비용이 포함되지 않고(동적 물체 vector 생성은 별도), 해상도에 비례하며 장면과 무관하다고 서술한다.
- 우리 파이프라인과의 관계: ④의 resolve(31~41 µs)와 camera velocity(약 25 µs)를 외부 엔진 수치와 비교하는 기준. 다만 UE4 TAA는 SMAA T2x resolve와 구조가 달라(클램프, bicubic 포함) 직접 비교 대상은 아님. depth로 camera 움직임을 재구성하는 방식은 우리 `final-smaa-demo-fused-t2xr-depth-velocity`(552da4a)와 같은 접근이다. "움직이는 물체만 velocity 저장+stencil"은 ERSP-OV(물체 velocity)와 가깝다. 이동/정지 모두.
- 이미 시험했는지: depth 재구성 velocity는 552da4a에서 시험(이동 프레임에서 ④와 최대 78단계 달라 중단). 물체 velocity는 ERSP-OV에서 시험함.
- 이전 조사: 있음(Yang·Liu·Salvi TAA STAR, 본문 미확인이었음). 이번에 본문을 읽음.
- 근거 파일 번호: T6-08, T3-13, T4-07, T5-06

#### S66 Sitthi-amorn, Lawrence, Yang, Sander, Nehab, Xi, "Automated Reprojection-Based Pixel Shader Optimization", ACM TOG (SIGGRAPH Asia 2008)
- 서지: Pitchaya Sitthi-amorn, Jason Lawrence, Lei Yang, Pedro V. Sander, Diego Nehab, Jiahe Xi / Automated Reprojection-Based Pixel Shader Optimization / ACM Trans. Graph. 27(5), SIGGRAPH Asia 2008, pp. 1-11 / DOI 10.1145/1409060.1409080 , https://cse.hkust.edu.hk/~psander/docs/ascot.pdf
- 종류: 논문
- 확인 범위: 일부(1~5절 본문, 3패스 구현 설명, 성능 모델 4.4절, 6절 논의 읽음. 오차 모델 유도와 부록 수식은 읽지 않음)
- 핵심: Nehab 2007의 reverse reprojection cache에서 어느 중간값을 캐시할지와 갱신 주기를 자동으로 고르는 시스템이다. 구현은 3패스다. 1패스가 cache hit 화소만 처리하고 miss/갱신 화소는 depth를 밀어 두며, 2패스가 남은 화소의 payload를 계산하고, 3패스가 payload로 최종 shading을 한다. 이 3패스가 다중 렌더 타깃과 동적 분기를 요구하는 방식보다 pixel-bound 장면에서 빠르다고 보고한다. 프레임 시간을 hit 수와 miss 수의 선형 모델(hit 평균 시간, miss 평균 시간, 고정 overhead)로 맞추고 NVIDIA와 ATI 모두에서 측정과 잘 맞았다고 쓴다. 갱신은 4×4 화소 블록 단위 무작위 패턴.
- 비용 정보: NVIDIA GeForce 8600GT, ATI Radeon HD2900에서 측정. 3패스의 추가 비용은 "렌더링 패스 2개 추가"로만 서술하며 ms 수치는 그래프로만 제시(본문에서 확인 못 함).
- 우리 파이프라인과의 관계: 화소 선택(건너뛰기) 비용이 hit/miss 화소 수에 선형이라는 모델이므로, 우리 ERSP의 비용(경계 선택 비용 + 선택 화소 resolve 비용)을 같은 형태로 분해하는 틀로 쓸 수 있다. 3패스는 분기 균형을 위해 패스를 쪼개는 것이므로 우리의 "빈 compute 패스 약 51 µs" 같은 고정 패스 비용에서는 불리하다.
- 이미 시험했는지: 아니오(패스 분리 방식은 인계 6절의 mask/compute 시도로 유사하게 탈락)
- 이전 조사: 없음
- 근거 파일 번호: T6-09

#### S67 Scherzer, Jeschke, Wimmer, "Pixel-Correct Shadow Maps with Temporal Reprojection and Shadow Test Confidence", Eurographics Symposium on Rendering 2007
- 서지: Daniel Scherzer, Stefan Jeschke, Michael Wimmer / Pixel-Correct Shadow Maps with Temporal Reprojection and Shadow Test Confidence / EGSR 2007, pp. 45-50 / DOI 10.2312/EGWR/EGSR07/045-050 , https://www.cg.tuwien.ac.at/research/publications/2007/Scherzer-2007-PCS/Scherzer-2007-PCS-Preprint.pdf (저자 preprint)
- 종류: 논문
- 확인 범위: 본문 전체(preprint 300줄 텍스트)
- 핵심: shadow map 결과를 history buffer에 지수 누적한다. 이전 위치 찾기는 이전/현재 행렬 곱 하나(식 4)로 하고 history 읽기는 하드웨어 bilinear로 한다. 핵심은 새 sample을 history에 반영하는 가중치를 "그 sample의 confidence"로 정하는 것이다. confidence는 현재 프레임의 shadow map 격자 중심과 화소 위치의 거리(식 5)만으로 계산되어 history를 읽지 않고 현재 프레임 정보와 subpixel 위치만으로 정해진다. jitter는 광원 투영창의 Halton 이동과 회전이며, 이동 중에는 평활 계수 m을 낮추고 정지한 프레임마다 0.1씩 올린다(정지 프레임 수를 상태로 유지). history buffer는 읽기용 쓰기용 2벌이고 화면과 history를 MRT로 한 패스에 쓴다.
- 비용 정보: NVIDIA GeForce 8800GTX, 1024×1024에서 장면 평균 프레임 15 ms 중 이 방법의 overhead 약 1.5 ms. history buffer 메모리는 16비트 float 두 벌로 해상도 1024²에서 4 MB.
- 우리 파이프라인과의 관계: 핵심 질문의 "현재 프레임 정보만으로 history 가중을 정한다"의 가까운 선례다. 다만 이 논문에서는 jitter한 sample이 격자 중심에 가까운지(confidence)로 가중을 정하며 skip하는 것이 아니라 weight를 줄이는 것이다. SMAA T2x에서 jitter ±0.25가 고정된 두 위상이므로 화소별 confidence가 상수가 되어 이 경로는 그대로 쓸 수 없다. 정지 프레임 수를 세어 가중을 올리는 아이디어(상태 기반)와 화면·history 동시 쓰기(MRT)는 우리 FR과 같은 구조다.
- 이미 시험했는지: MRT 동시 쓰기는 FR에서 시험함(인계 4절). 정지 프레임 수 기반 가중은 아니오.
- 이전 조사: 없음
- 근거 파일 번호: T6-10

#### S68 Bowles, Mitchell, Sumner, Moore, Gross, "Iterative Image Warping", Computer Graphics Forum (Eurographics 2012)
- 서지: Huw Bowles, Kenny Mitchell, Robert W. Sumner, Jeremy Moore, Markus Gross / Iterative Image Warping / CGF 31(2) (Eurographics 2012), pp. 237-246 / DOI 10.1111/j.1467-8659.2012.03002.x , https://la.disneyresearch.com/wp-content/uploads/Iterative-Image-Warping-Paper.pdf (Disney Research 게시본)
- 종류: 논문
- 확인 범위: 일부(초록, 1~3.4절 방법, 4~5절 구현과 성능 읽음, 오차 분석 비교는 훑음)
- 핵심: 이전 프레임의 색과 이전 프레임 기준으로 저장된 motion vector를 가지고, 현재 프레임 화소에 해당하는 이전 위치를 고정점 반복(x_{i+1}=G(x_i))으로 찾는 reverse warp이다. 현재 프레임 geometry를 다시 처리하지 않고 화면 전체 quad 한 패스로 끝낸다. 수렴 조건 |G'|<1이 만족되는 영역에서만 반복이 수렴하고, 불연속(disocclusion/occlusion)에서는 점 샘플로 바꾼다. 휴리스틱 변형은 반복 3회로 고정해 풀어서 쓴다.
- 비용 정보: PlayStation 3 RSX, 720p에서 reprojection 패스 평균 0.85 ms. NVIDIA GTX 580, 720p에서 휴리스틱 변형 평균 0.2 ms 미만, 적응형 quad 세분화를 쓰는 강건한 변형 0.7 ms(Mark 외 워프 약 2.5 ms, RRC cache lookup 패스 6.64 ms는 비교 대상, 같은 장면의 전방 렌더 15.29 ms).
- 우리 파이프라인과의 관계: velocity가 "이전 프레임 기준"으로 저장된 경우 현재 위치에서 이전 위치를 찾으려면 반복이 필요하다는 점이 camera velocity 패스(약 25 µs)와 다르다. 우리 camera velocity는 현재 프레임 depth에서 직접 역투영하는 방식이라 반복이 필요 없다. 이 논문은 velocity 패스를 줄이는 근거는 아니고, 재투영 일반론과 비용 규모의 참고다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T6-11

#### S69 Shen, Fu, Jiang, Reis, "Introducing Snapdragon Game Super Resolution 2", Qualcomm Developer blog (2024-10-22)
- 서지: Qian Shen, Ting Fu, Xiangwei Jiang, Rodrigo Holztrattner Reis / Introducing Snapdragon Game Super Resolution 2 / Qualcomm Developer blog, 2024-10-22 / https://www.qualcomm.com/developer/blog/2024/10/introducing-snapdragon-game-super-resolution-2 (공개 소스 https://github.com/SnapdragonGameStudios/snapdragon-gsr 는 README만 확인, sgsr/v2 셰이더는 열지 못함)
- 종류: 블로그(공식)
- 확인 범위: 일부(WebFetch 요약으로 읽음, 표 값 포함)
- 핵심: 시간적 업스케일러 SGSR2를 "convert 패스"(motion buffer와 depth clip buffer 준비)와 "upscale 패스"(최적화된 Lanczos), 선택적 sharpen 패스로 구성한다. 같은 알고리즘을 compute shader와 fragment shader로 만들어 비교했고 fragment shader 구현이 compute 구현의 대략 절반 시간이다.
- 비용 정보: Snapdragon 8 Gen 3, 최대 GPU 클록, 출력 1260×2800. 2.0배(입력 630×1400): 2패스 CS 1.801 ms, 2패스 FS 0.905 ms, 3패스 CS 2.015 ms. 1.7배: 1.910 / 1.024 / 2.199 ms. 1.5배: 1.998 / 1.107 / 2.397 ms. 최저 GPU 클록에서는 최대 4배(2 ms → 8 ms)까지 늘 수 있다고 서술.
- 우리 파이프라인과의 관계: 같은 작업을 compute 대신 pixel shader로 하면 모바일 GPU에서 절반이라는 측정이 있어, 우리가 측정한 "빈 compute 패스 약 51 µs"가 compute 디스패치 구조의 고정비라는 해석과 방향이 같다. 다른 아키텍처이므로 µs 환산은 하지 않는다. 우리 pass 분리 시도는 pixel shader 쪽으로 가야 한다는 근거(인계 문서의 mask-split 후속 기록과 일치).
- 이미 시험했는지: compute 마스크는 탈락(인계 6절). pixel shader 마스크 패스는 아니오.
- 이전 조사: 없음
- 근거 파일 번호: T6-16

#### S70 Scherzer, Yang, Mattausch, Nehab, Sander, Wimmer, Eisemann, "A Survey on Temporal Coherence Methods in Real-Time Rendering", Eurographics 2011 STAR
- 서지: Daniel Scherzer, Lei Yang, Oliver Mattausch, Diego Nehab, Pedro V. Sander, Michael Wimmer, Elmar Eisemann / A Survey on Temporal Coherence Methods in Real-Time Rendering / Eurographics 2011 State of the Art Report / https://cse.hkust.edu.hk/~psander/docs/tempco.pdf . 이 STAR의 확장판이 CGF 31(8) 2012, pp. 2378-2408 "Temporal Coherence Methods in Real-Time Rendering"이지만 그쪽은 열지 못했다(확인 못 한 출처 절 참조).
- 종류: 논문(STAR)
- 확인 범위: 일부(1~3절 reprojection 방법과 control flow, 5.3절 shading antialiasing 읽음. 쉐도우, GI, culling 절은 훑기만 함)
- 핵심: reprojection cache를 순방향/역방향, 제어 흐름(1·2·3패스), 갱신 패턴으로 정리한다. amortized supersampling을 shading antialiasing에 쓸 때 작은 지수 평활 계수가 필요하고 그 결과 반복 재샘플링으로 과하게 흐려지며, 이를 2×2 고해상도 running average(4개 subpixel buffer, 한 프레임에 하나씩 갱신)로 막는다고 정리한다. 갱신 영역은 GPU가 2×2 quad로 lock-step 실행하므로 더 큰 단위로 둬야 한다고 서술한다.
- 비용 정보: 원문에 ms 단위 수치는 그래프 위주로 보였고 본문에서 µs/ms를 직접 확인한 항목은 없음(Amortized: 88 fps 대 64 fps 등 S62와 같은 수치 재인용)
- 우리 파이프라인과의 관계: S64과 같은 내용의 요약판. 별도의 새 정보는 적다. 이동/정지 모두 해당하는 일반 지식.
- 이미 시험했는지: 아니오
- 이전 조사: 없음
- 근거 파일 번호: T6-17

#### S71 Sousa, "Anti-Aliasing Methods in CryENGINE 3", SIGGRAPH 2011 course "Filtering Approaches for Real-Time Anti-Aliasing"
- 서지: Tiago Sousa (Crytek) / Anti-Aliasing Methods in CryENGINE 3 / SIGGRAPH 2011 Courses (Filtering Approaches for Real-Time Anti-Aliasing) / https://iryoku.com/aacourse/downloads/13-Anti-Aliasing-Methods-in-CryENGINE-3.pdf (저자·학회는 파일명과 Jimenez 2016 슬라이드의 참고문헌 표기로 확인, 슬라이드 표지 텍스트는 추출되지 않음)
- 종류: 발표
- 확인 범위: 일부(슬라이드 39장 중 텍스트로 추출된 부분만. 그림 위주의 슬라이드는 읽지 못함)
- 핵심: 읽은 텍스트는 temporal AA 설계 선택지 목록이다. "||V||>0이면 누적을 끄는" 방식은 플레이어가 멈추는 경우가 드물고 카메라 이동 중에도 AA가 필요하므로 부적합하다고 평가한다. 색 가중은 sub-pixel/고주파 세부에서 깜빡임을 만든다고 쓴다. Crysis 2에 쓴 방식은 reprojection 범위 clamp이며, 화소 가중을 velocity 길이와 최대 길이의 비로 정하고(blend weight = saturate(1 − 길이/최대길이)), coarse depth를 subsample 버퍼 alpha에 저장해 속도가 문턱을 넘고 현재 depth가 이전보다 크면 마스크한다. alpha 8비트로는 넓은 범위를 못 덮어 가까운 곳으로 제한된다고 쓴다. SMAA 논문 식 6의 velocity 가중과 같은 계열의 출발점.
- 비용 정보: 원문(읽은 부분)에 시간 수치 없음. G-buffer 메모리 규모 정도만 언급(PC 720p 49 MB 등).
- 우리 파이프라인과의 관계: "velocity가 0이 아니면 누적을 끄는" 접근이 이동 중 AA를 잃는다는 1차 서술이다. 우리 선택 경로(A-SEL)가 이동 중 jitter 없이 1X 모양이 되는 것과 같은 선택이며, 이동 구간에서 마우스를 조금씩 움직이면 번쩍인다는 사용자 확인(인계 4절 품질표)과 연결된다. 이 방식으로 resolve를 건너뛰는 것은 이동 AA 품질 손실을 대가로 한다.
- 이미 시험했는지: 선택 경로 이동 중 jitter 끄기와 같은 계열(22번, SEL). O-ERSC(카메라 velocity 이동 잔상 검사)는 인계 6절.
- 이전 조사: 없음
- 근거 파일 번호: T6-18, T1-11, T1-20, T4-19


### 서지 대조 메모

에이전트가 기록한 서지 중 아래는 이 문서 작성자가 웹 검색으로 다시 대조했다. 모두 기록과 일치했다.

- Hollaender 외 JCGT 2013(S37): JCGT 목록은 Hollaender, 논문 PDF와 후속 인용은 Holländer로 쓴다. Hollaender로 통일했다.
- Guertin 외(S11): HPG 2014, DOI 10.2312/hpg.20141093, 51~60쪽. NVIDIA 기술 보고서판(2013, GTX 480 720p 약 3 ms)과 정식판(GTX 780 2 ms 미만)의 성능 수치가 다르다.
- Wihlidal GDC 2017(S38): 제목, 발표자, 행사 일치. 읽은 범위는 슬라이드 약 100/154장분이다.
- Ikkala 외(S44): SIGGRAPH Asia 2024 Technical Communications, DOI 10.1145/3681758.3697996. 프로젝트 페이지의 오버헤드 서술은 0.2 ms다.
- Chajdas 외 SRAA(S50): I3D 2011, 저자 세 명 일치.
- Herveau 외(S45): HPG 2023, DOI 10.2312/hpg.20231134, 33~41쪽.
- Wang 외 DCAA(S57): HPG 2015, DOI 10.1145/2790060.2790068, 33~42쪽.
- Lipp 외(S54): arXiv 2607.04230, PACMCGIT 9(4) Article 58, DOI 10.1145/3820015. TU Wien 목록은 같은 논문을 I3D 2026 행사 항목으로도 적고 있어 행사 표기가 두 가지다. 이 문서는 PACMCGIT 표기를 쓴다.

다음 항목은 다시 대조하지 않았고 에이전트 기록을 그대로 썼다.

- S49(Wu 외, SIGGRAPH Asia 2026, arXiv 2605.17557): 에이전트가 arXiv 페이지를 열어 존재를 확인했다. 원문 PDF는 10 MB 한도 때문에 못 읽었고 HTML 요약판만 읽었다.
- S52(Epic, UE 5.9 문서): 문서에 도입 버전이 없다. 웹 요약기로 읽었다.
- 나머지 논문과 발표의 서지는 각 에이전트가 학회, 출판사, 저자 페이지에서 확인한 기록이다.

### 2차 대조 (2026-12-16)

결론에 영향이 큰 15개 출처를 따로 다시 열어 서지와 이 문서가 인용한 주장을 대조했다. 15개 모두 실제로 있었고 서지 오류는 없었다. 주장이 원문과 다르거나 확인되지 않은 항목은 본문을 고쳤다.

| 출처 | 서지 | 주장 대조 |
|---|---|---|
| S02 INSIDE 소스 | 일치 | 맞음. 화면 전체 패스가 depth로 camera velocity를 만들고, 태그된 물체를 뒤에 그린다. "덮어쓴다"는 그리는 순서에서 추론한 것이다 |
| S03 Pedersen 슬라이드 | 일치. 행사·연도는 파일 이름에서 온 것이다 | 맞음. 정적 장면 재투영 수식이 있다 |
| S13 NVIDIA Shaders | 일치 | 맞음. UAV 쓰기는 Early-Z를 끌 "수 있다"고 쓴다 |
| S22 AMD RDNA3 | 일치 | UAV 부분 쓰기 압축 오버헤드: 맞음. barrier가 GPU를 비운다는 표현은 없다. 작은 작업을 직렬화하는 barrier를 줄이라고 쓴다 |
| S29 TSCMAA 문서 | 일치. 표지 저자는 Sungye Kim 한 명이다 | 경계 후보 50% 사용, 비후보는 CMAA 결과 유지: 맞음. 서브픽셀 jitter 서술은 없다(VR head pose의 jitter만 나온다) |
| S31 ATAA (HPG) | 일치 | 분류 이력 32비트 저장, TAA 패스 안에서 생성: 맞음. 이력이 jitter 때문에 필요하다는 서술은 이 논문에 없다. S32(Ray Tracing Gems 장)의 서술이며 S32는 다시 대조하지 않았다 |
| S35 NVIDIA Adaptive Shading | 일치 | 부분. 웹 요약기로 읽었다 |
| S36 VALAR | 일치 | 8×8 타일, compute 판정: 맞음. 감소 폭은 15~34%가 아니라 약 1~34%다 |
| S44 k-DOP | 일치 | 본문 PDF가 10 MB를 넘어 열지 못했다. GTX 1080 Ti 0.45/0.66 ms는 찾지 못했고 RTX 3090 160/210 µs는 검색 요약에만 있다 |
| S49 neural hair | 일치(v2 2026-06-10도 있다) | arXiv 주석이 "SIGGRAPH ASIA 2026 Conference Paper"다 |
| S52 UE TSR thin geometry | 일치, UE 5.9 문서 | 검출과 history 거부 완화: 맞음. 질감을 선으로 오검출한다는 한계 서술은 찾지 못했다 |
| S53 DLSS 가이드 | 일치. 310.6.0, 2026-03-31, 3.6.4절 19쪽 | 맞음 |
| S60 Filmic SMAA | 강의 페이지와 일치 | pptx가 약 230 MB라 2차 대조에서는 열지 못했다. 1차 조사는 pptx 텍스트를 읽었다. N 대 N−2 비교, 휘도 Gather, 필터 건너뛰기는 1차 조사 기록에 의존한다 |
| S65 TAA STAR | 일치(권호는 NVIDIA 페이지에서 직접 보지 못함) | 저자 배포본이 인증서 오류였고 Eurographics 서버는 시간 초과였다. "UE4는 움직이는 물체만 velocity를 저장한다"는 확인하지 못했다. 검색 요약은 UE4가 camera와 물체 움직임 모두에 앱이 만든 motion vector를 쓴다고만 한다 |
| S69 SGSR2 | 일치 | 맞음. 출력 1260×2800, 2배 배율에서 CS 1.801 ms, FS 0.905 ms |

코드로 확인한 것(같은 날):

- 우리 velocity 텍스처는 이미 `R16G16_FLOAT`다(`vaSMAAWrapperDX11.cpp`). §3의 9번(velocity 형식 줄이기)은 8비트로 내리는 것 말고는 여지가 없다.
- 6절 G 변형은 RG 두 채널 edge 텍스처에 `GatherRed`와 `GatherGreen`을 한 번씩 썼다(`FusedT2xReprojection.hlsl`의 `FusedNearEdge`). §3의 2번이 전제한 "2채널이라 Gather가 2번 필요"는 코드와 맞다.
- camera velocity 패스(`DX10_SMAAGenerateCameraVelocityPS`)는 depth 1번 읽기와 행렬 곱 세 번이 전부다. 이 패스의 약 25 µs는 대부분 패스 자체와 render target 쓰기 비용이다.

## 3. 후보 아이디어 순위

순위 기준은 네 가지다. (1) 우리 측정값으로 따진 temporal 시간 감소 폭, (2) ④ 품질 위험, (3) 인계 문서 6절 탈락 방향과의 중복, (4) 시험 전에 필요한 확인의 비용. µs는 모두 추정이고, 근거는 우리 측정(화면 전체 texel 읽기 약 2.5 µs, 빈 compute 패스 약 51 µs, edge 패스 UAV 쓰기 +23~29 µs, camera velocity 패스 약 25 µs)에서 곱셈과 뺄셈으로 얻었다. 문헌에는 우리와 같은 구조(SMAA T2x, 화면 전체 resolve)에서 건너뛰기나 패스 제거를 µs로 보고한 곳이 없다.

문헌 전체에서 먼저 확인된 사실 세 가지.

- camera velocity 패스나 depth 재투영의 GPU 시간을 µs 또는 ms로 따로 보고한 출처는 없다. 가장 가까운 수치는 temporal 패스 전체 약 1.7 ms(Xbox One, 1080p, S03)와 SMAA T2x가 1x보다 0.3 ms 늘어난다는 서술(GTX 470, 1080p, S58)이다.
- 읽은 구현은 camera velocity를 전체 화면 패스로 따로 만들거나(S02, S06, S03), 입력으로 받거나(S01, S04), 물체 velocity 없이 TAA 셰이더 안에서 depth로 직접 구한다(S29, S34).
- jitter를 켠 채 resolve를 일부 화소에서 건너뛰는 사례는 없다(§4).

### 순위

**1. depth 재투영 camera velocity의 차이를 화소 값 단위로 분해한 뒤 재시도** (근거 S03, S04, S08, S09, S10, S40, S61, S62, S65)

- 바뀌는 비용: camera velocity 패스(약 25 µs). 이동 구간만 해당하고 정지 구간은 이미 생략 중이다.
- 방향과 근거: 이 순위에서 가장 큰 후보다. FR 기준 이동 43.9/44.7 µs에서 패스 약 25 µs를 빼고 neighborhood에 depth 읽기 1번(약 2.5 µs)과 행렬 곱을 더하면, 이동 구간이 약 15~20 µs 줄어든다고 추정한다. 인계 문서 4절의 19번(velocity를 edge 패스로 옮김, 이동 −12.3~−15.3 µs)보다 크다.
  - 정지 장면의 재투영을 depth와 이전 행렬로 하는 수식을 Pedersen(S03)이 보인다. Karis(S40)는 jitter를 재투영에서 빼라고 한다. UE4가 움직이는 물체만 velocity를 저장하고 나머지를 TAA 셰이더에서 재구성한다는 서술은 1차 조사에서 STAR(S65) 본문으로 기록했으나, 2차 대조에서는 원문을 다시 열지 못해 확인하지 못했다(§2 끝 2차 대조). Intel TSCMAA 문서(S29)와 checkerboard 샘플(S34)도 depth와 행렬로 이전 위치를 셰이더 안에서 구한다.
  - 552da4a가 78단계 차이로 멈춘 원인을 문헌이 직접 설명하지는 않는다. 점검할 후보는 네 가지다: 화소 중심 0.5 오프셋, jitter가 depth 위치나 행렬에 섞임(S04는 motion vector에 jitter를 넣지 않는다고 정의한다), ④가 velocity를 텍스처에 저장할 때의 반올림이 셰이더 안 직접 계산에는 없음(S04는 fp16, S10은 R16G16_FLOAT), 합성 행렬과 분리 행렬의 float 반올림과 depth 복원 오차(S08, S09). Nehab(S61)과 Yang 외(S62)는 재투영 위치의 소수 부분이 bilinear history 읽기에서 누적 흐림이 된다고 분석한다.
- ④ 품질 위험: 원인이 반올림 형식이면 같은 형식으로 맞춰 1/255 안으로 수렴할 수 있다. 계산 차이가 구조적이면 78단계가 남는다. 물체 velocity는 따로 필요하다(S04는 camera velocity를 TAA 셰이더에서 구하면 물체 velocity와 합치는 추가 패스가 든다고 적는다).
- 시험 방법: 구현 변경 전에 화소별 velocity 값을 ④와 새 계산에서 모두 덤프해 최대 차이가 0.01 화소 수준인지 0.5 화소 수준인지부터 본다. 측정이 필요 없는 단계다.
- 인계 문서와의 관계: 552da4a는 4절에 "78단계로 멈춤"으로만 있고 6절 탈락 목록에는 없다.

**2. ERSP 경계 판정의 raw edge 읽기 6번을 비트 패킹과 Gather 1번으로** (근거 S25, S13, S16, S30, S60)

- 바뀌는 비용: ERSP의 경계 선택(현재와 이전 raw edge 3곳씩, 읽기 6번 약 15 µs 추정). 이동과 정지 모두.
- 방향과 근거: gather4는 채널 하나의 texel 4개만 돌려준다(S25). edge 텍스처가 2채널이면 위치당 Gather가 2번 필요해서, 인계 6절의 Gather 시험(G, 이동 +6.5~7.5 µs)이 느렸던 이유가 이것일 수 있다(명세에서 추론한 가설). NVIDIA는 단일 채널 Gather가 연속 Sample보다 지연을 줄인다고 하고(S13), AMD도 Gather4가 주소 계산과 texture 유닛 트래픽을 줄인다고 한다(S16). CMAA2는 edge를 4비트/화소로 묶어 둔다(S30). Filmic SMAA는 휘도 비교 읽기를 18개에서 2개로 줄였다(S60). edge를 R8 하나에 비트로 묶으면 읽기 6번이 2번 안팎이 된다. 상한은 읽기 4번 × 2.5 µs ≈ 10 µs이고, weight 패스의 edge 해독 비용이 일부를 상쇄한다(추정).
- ④ 품질 위험: 없음. 같은 판정이라 출력이 같아야 한다.
- 시험 방법: 먼저 6절 G가 읽은 텍스처의 채널 수를 확인한다. 2채널이면 edge 패스 출력만 비트 패킹으로 바꾸고 ERSP 선택부만 Gather로 바꿔 O-ERSP와 바이트 비교, 시간 비교.
- 인계 문서와의 관계: G와 대상 텍스처의 형식이 다르다. N(UAV 마스크)과도 다르다.

**3. 정지 구간 판정 저장과 재사용(수명 N프레임)** (근거 S31, S32, S01, S60, S40)

- 바뀌는 비용: 정지 구간의 경계 선택과 같은 위상 검사. ERSP 정지 38.8/41.6 µs와 FR 15.4/16.0 µs의 차이 약 23 µs가 겨냥하는 몫이다.
- 방향과 근거: ATAA는 분류 결과를 32비트 한 텍스처에 이전 프레임 분류와 함께 저장하고, 몇 프레임 유지한다. Ray Tracing Gems 장(S32)은 jitter가 매 프레임 걸리므로 이 이력이 마스크를 안정시키는 데 중요하다고 쓴다. HPG 논문(S31)은 이력이 분류가 빠르게 바뀌며 생기는 깜빡임을 줄인다고만 쓰고 jitter와 연결하지 않는다(2차 대조). FSR2의 lock은 화소별 수명을 jitter 시퀀스 길이만큼 줄여 간다(S01). 판정을 매 프레임 다시 하지 않고 수명이 남은 동안 저장된 판정을 읽는다. 판정 비용 약 23 µs를 N=4로 나누고 판정 텍스처 읽기와 쓰기를 각 2.5 µs로 보면 정지 구간이 ERSP보다 약 10~13 µs 짧아진다(추정). 판정 결과를 neighborhood 패스의 MRT(R8)로 쓰고 다음 프레임에 1번 읽어 이전 raw edge 3곳 읽기를 1곳으로 줄이는 변형은 약 −5 µs에서 RT 쓰기 비용을 뺀 값이다(추정, 3번째 RT를 더할 때의 비용은 측정된 적이 없다).
- ④ 품질 위험: 갱신 사이 프레임에서 카메라 정지 중 물체가 움직이면 최대 N−1프레임 잔상이 돌아온다(ERSP가 풀었던 문제). 수명을 물체 velocity 판정과 연동해야 한다. 이동 프레임에는 쓸 수 없다.
- 시험 방법: ERSP-OV에 판정 텍스처를 붙이고 정지 프레임에서만 N=2, 4를 시험한다. ERSP와 다른 화소 수, 이동 물체 영역 PSNR, 정지 구간 µs를 비교한다.
- 인계 문서와의 관계: 6절 N은 edge 패스에 UAV로 쓴 것이고, 이 후보는 neighborhood 패스의 MRT다. 7절 마지막 줄("정지 프레임만 다른 처리")과 같은 방향이다.

**4. 선택 마스크의 warp 단위 균일도 점검, 그 뒤 타일 단위 판정** (근거 S61, S64, S70, S37, S36, S69)

- 바뀌는 비용: neighborhood 패스의 history 읽기와 경계 선택 비용. 정지 구간에서 효과가 가장 클 가능성이 있다.
- 방향과 근거: Nehab(S61), Scherzer 외 강의 노트(S64)와 STAR(S70)는 GPU가 2×2 quad 단위로 같이 실행하므로 한 블록 안에 miss가 하나만 있어도 블록 전체가 비용을 낸다고 설명하고, 갱신 영역을 큰 블록으로 맞춰 이득을 얻었다. Hollaender 외(S37)도 화소 단위 분기는 divergence 때문에 절감이 판정 비율만큼 나지 않는다고 보고한다. 우리 ERSP의 선택은 경계 화소, 이웃, band 화소가 흩어져 있어서 한 warp 안에 선택과 비선택이 섞이면 history 읽기를 건너뛴 몫이 실제로는 줄지 않을 수 있다(가설, 우리 측정으로 확인되지 않았다). 인계 문서가 원인으로 든 "판정용 history 읽기"와 따로, 또는 겹쳐 작용할 수 있다.
  - 1단계는 비용이 0이다. 기존 ERSP 선택 마스크 캡처에서 2×2, 8×4 타일 중 전부 비선택인 비율을 센다. 그 비율이 선택 화소 비율의 보수 값보다 한참 낮으면 가설이 맞다.
  - 2단계는 선택 마스크를 팽창해(안전한 쪽만 확장) 타일 단위로 분기하는 변형이다. 마스크는 저해상도 pixel shader 패스로 만들 수 있다. SGSR2는 같은 알고리즘을 fragment shader로 만들었을 때 compute의 약 절반 시간이었다(S69, Snapdragon 8 Gen 3, 출력 1260×2800에서 2패스 CS 1.801 ms 대 FS 0.905 ms). VALAR는 8×8 타일(다른 업체 16×16)로 판정한다(S36). 마스크 패스 비용은 모르고, 빈 compute 패스 51 µs보다 작을 근거는 없다(미해결).
- ④ 품질 위험: 팽창은 resolve 화소를 늘리는 쪽이라 ④와 같거나 가깝다. 타일 안의 필요한 화소를 건너뛰면 jitter 흔들림이 생기므로 그 방향의 확장은 쓰지 않는다. 경계가 많은 장면(Minecraft)에서는 효과가 작을 것이다.
- 인계 문서와의 관계: 마스크를 만드는 곳이 6절 N(edge 패스 UAV), Direct(화면 전체 compute)와 다르다.

**5. 정지 프레임에서 history를 Sample 대신 Load(점 읽기)로** (근거 S13, S24)

- 바뀌는 비용: FR과 ERSP의 history 읽기. 정지 구간만(카메라 행렬이 같으면 CPU가 이미 안다).
- 방향과 근거: 정지 프레임은 재투영 좌표가 화소 중심이라 bilinear 보간이 필요 없다. NVIDIA는 native 해상도로 읽는 texture에서 점 필터가 TEX 유닛의 빠른 경로를 타 최대 2배라고 한다(S13). 이득은 읽기 1번(약 2.5 µs) 이하로 추정한다.
- ④ 품질 위험: 같은 texel이라 거의 없다. 가중치 반올림 차이가 있으면 최대 1/255.
- 시험 방법: 정지 프레임 전용 셰이더 변형에서 `Sample`을 `Load`로 바꿔 FR 정지 시간을 비교한다. 시도 비용이 가장 작다.

**6. 1화소 선: 원인 분류(오프라인) 뒤 ridge 플래그를 기존 채널에 얹기** (근거 S01, S21, S52, S59, S40, S41, S65)

- 바뀌는 비용: temporal 시간 중립이 목표다. 품질(이동 중 1화소 선 조각남) 개선용이다.
- 방향과 근거: 읽은 출처에서 1화소 선을 살리는 방법은 정보를 더하거나(ray, 서브샘플 G-buffer, conservative raster 층과 velocity: S04, S50, S53, S54) 상태를 다음 프레임으로 넘기는 것(FSR2 lock, UE TSR의 coverage 평균과 선 누적: S01, S21, S52)이다. 상태를 넘기는 방식은 모두 선을 현재 프레임 3×3의 휘도나 깊이에서 검출하고, 비용은 상태 텍스처를 읽고 쓰는 쪽에서 난다. 우리 이동 구간 여유는 A-ERSP-OV가 ④보다 0.1~3.2 µs뿐이라 상태 텍스처를 새로 읽으면 넘는다(인계 6절의 얇은 선 누적 사슬이 같은 결과).
  - 1단계(비용 0, 오프라인): 기존 캡처에서 1화소 선 화소를 (a) 현재 입력에 선이 없음, (b) 있으나 velocity 가중이나 같은 위상 검사로 history가 거부됨, (c) 섞였으나 위상 때문에 점선처럼 보임으로 나눠 센다. (a)가 대부분이면 history 상태 없이는 못 고친다. (b)가 크면 선 화소만 거부 기준을 푸는 것으로 충분할 수 있다. Salvi(S41)는 선이 현재 분포에서 빠져 history가 리셋되는 것을, STAR(S65)는 샘플링을 놓치는 것을 원인으로 든다.
  - 2단계: ridge 검출을 edge/weight 패스에서 하고 결과를 neighborhood 패스가 이미 읽는 채널의 남는 비트에 얹는다. 검출 규칙은 FSR2의 것(3×3에서 중앙이 극값이고 그 중앙을 포함하는 2×2 블록 중 전부 비슷한 것이 없을 때, S01, S21)이다. 채널이 비어 있으면 이동 +0~3 µs 추정이고, 새 렌더 타깃이나 UAV를 쓰면 6절 N이 선례라 탈락 가능성이 높다. SMAA T2x는 alpha에 velocity를 쓰고 FR, ERSP는 그것을 비중에 쓰므로(인계 4절) 빈 채널이 있는지 코드에서 먼저 확인해야 한다(S59).
- ④ 품질 위험: lock이 틀리면 선 지나간 자리에 잔상(S21이 FSR2에서 인정), 검출 누락(S52의 한계 절은 평면 위 노멀맵 세부, 고른 coverage 손실, 울타리 같은 반복 구조처럼 놓치는 경우를 든다. 질감 세부를 선으로 오검출한다는 서술은 2차 대조에서 찾지 못했다). jitter는 유지하므로 A-SEL의 1X 모양 번쩍임과는 다르고, 위험이 선 화소에 한정된다.
- 시험 방법: 1단계 결과가 나온 뒤에 2단계를 정한다. 플래그 화소를 PNG에 칠해 선과 질감이 구분되는지 먼저 본다.
- 점검 항목: ERSP의 선택 집합에 1화소 선 화소가 모두 들어가는지 확인한다. TSCMAA는 CMAA 경계 후보의 50%만 TAA 후보로 쓰고(S29), 선택 기준은 문서에 없다. 선 화소가 temporal 밖에 남으면 그 부분이 1X처럼 보인다.

**7. 같은 위상 비교를 휘도 1채널 저장과 Gather로** (근거 S60, S43, S33)

- 바뀌는 비용: ERSP의 같은 위상 색 비교(정지 +2.9~5.2 µs, ERSP − ERDB).
- 방향과 근거: Filmic SMAA는 프레임마다 휘도를 따로 저장하고 2×2 블록을 Gather로 비교해 읽기를 18개에서 2개로 줄였다(S60). N 대 N−2 비교는 Killzone(S43)과 HRAA(S33)에도 있다. 읽기 1~2개를 줄이면 약 2.5~5 µs지만 휘도 R8 쓰기가 상쇄할 수 있다(추정).
- ④ 품질 위험: 비교가 sRGB 색 1.5/255에서 휘도로 바뀌어 색차만 있는 잔상을 놓친다. 문턱의 의미를 다시 맞춰야 한다.
- 시험 방법: 코드에서 현재 읽기 횟수를 먼저 센다. 변형은 정지 구간 ERSP − ERDB 차이만 비교한다. 6절 G가 이동 +6.5~7.5 µs 손해였으므로 우선순위는 낮다.

**8. 물체 velocity를 camera velocity 타깃의 남는 채널이나 기존 alpha 인코딩에 합쳐 읽기를 하나 줄이기** (근거 S59, S01, S48)

- 바뀌는 비용: ERSP-OV에서 물체가 움직일 때 늘어나는 +3.2~3.5 µs. 이동 구간.
- 방향과 근거: SMAA 원본은 velocity를 AA 결과 색의 alpha에 써서 이전 색 읽기 하나로 속도 차를 얻는다(S59). FSR2는 depth clip을 입력 색의 alpha에 싣는다(S01). Malan은 누적 가중을 history alpha에 둔다(S48). 최대 −2.5 µs(읽기 1개, 추정)이고 물체가 없으면 이득이 없다.
- 위험: SMAA의 8비트 alpha는 이미 velocity 크기(sqrt(5·length))용이라 비트가 부족할 수 있다. 인계 4절의 "velocity alpha 계산 제거 −6.6~−7.9 µs"는 선택 경로에서만 가능한 항목이라, alpha를 다른 신호로 바꾸는 설계가 ERSP 계열에서는 충돌한다.

**9. camera velocity 타깃의 형식을 줄이기(패스는 유지)** (근거 S02, S04, S07, S10, S11, S12)

- 바뀌는 비용: camera velocity 패스의 쓰기 대역폭. 이동 구간.
- 방향과 근거: 출처마다 R16G16_FLOAT(S10), RGHalf(S02), fp16 권장(S04), R8G8 gamma 2.0(S12)을 쓴다. 우리 형식은 인계 문서에 없어서 모른다. RG32F라면 RG16F로 줄일 여지가 있다. 8비트는 정밀도 문제가 보고되어 있다(S07, S11, S12).
- 크기: 문헌에 수치가 없고 순수 추정이다. 25 µs 패스가 대역폭 지배라면 수 µs 단위다.
- ④ 품질 위험: RG16F면 낮고, 8비트면 history 읽기 위치가 달라져 높다.
- 시험 방법: 현재 형식을 먼저 확인한다.

**10. 이동 구간 jitter 크기를 속도에 따라 연속으로 줄이기(보조)** (근거 S39)

- Jimenez의 Call of Duty 발표는 정점 셰이더에서 속도에 따라 jitter를 코사인으로 줄이고 약 0.5 px 속도에서 끈다(S39). 시간 이득은 직접 없다. A-SEL의 이동 중 이진 jitter 끄기("마우스를 조금씩 움직일 때 번쩍임")를 연속 스케일로 바꾸면 번쩍임이 줄어드는지 보는 용도다. 다른 건너뛰기 후보(4번)의 허용 오차를 줄이는 보조로도 쓸 수 있다. 정지 직후 jitter 복원이 잔상과 얽히는 위험이 있다.

**11. edge 패스 마스크를 UAV 대신 render target으로 쓰기** (근거 S15, S22, S13, S27)

- 6절 N(경계 근처 마스크, edge 패스 +23~29 µs)의 변형이다. AMD는 UAV 부분 쓰기가 압축 오버헤드를 키운다고 하고(S15, S22), NVIDIA는 UAV 쓰기가 Early-Z를 끌 수 있다고 한다(S13). N의 절감분이 9~11 µs였으므로 쓰기 증가를 14 µs 아래로 낮춰야 이득이 난다. 근거가 다른 GPU 설명이어서 확신이 낮다. 사용자가 판단해 시험할 항목이다.

**12. velocity 크기가 큰 화소는 history 읽기를 생략** (근거 S07, S59, S71)

- Wronski는 약 2화소/프레임보다 빠르면 history를 섞지 않고(S07), Sousa와 SMAA 참조 구현도 velocity 크기로 가중을 줄이거나 끈다(S71, S59). velocity는 이미 읽으므로 판정에 history가 필요 없다. 그러나 줄어드는 것이 history 1 texel(약 2.5 µs 이하)이고, SMAA의 weight는 카메라가 균일하게 움직이면 velocity 차가 작아 history를 살리는 설계라 빠른 이동에서 끄면 T2x 이득을 잃는다. 6절 O-ERSC(이동 PSNR 손실)와 겹칠 가능성이 크다. 시험 전에 velocity 크기 분포(화소 비율)만 측정해 상한을 본다.

### 권하지 않는 것

- 3×3 가장 가까운 depth velocity dilation(S02, S01, S04, S41): 읽기를 최대 8탭 늘려 이동 +5~10 µs 안팎(추정)으로 A-ERSP-OV의 여유를 넘는다. 얇은 선과의 관계도 문헌에서 확인되지 않았다.
- k-DOP clip(S44): 프로젝트 페이지는 오버헤드를 약 0.2 ms로 적는다. 검색 결과 요약으로는 RTX 3090에서 AABB 약 160 µs, 32-DOP 약 210 µs이고, 본문에서는 확인하지 못했다. 처음 적은 GTX 1080 Ti 0.45/0.66 ms는 2차 대조에서 찾지 못했다. 우리 resolve 전체가 31~41 µs이므로 clip 계열은 도입할 수 없다.
- 가림 해제 depth 검사(S60, S01, S61): 읽기를 늘려 시간이 늘어나는 방향이다.
- camera velocity를 base pass MRT에 쓰기(S05, S71): 패스는 없어지지만 장면 셰이더를 고쳐야 하고, 보간 정밀도 때문에 ④와 화소 단위로 어긋날 수 있다(S61, S62). 이득 수치도 문헌에 없다. 후처리로만 쓰는 SMAA 파이프라인 밖이라 사용자 판단 사항이다.
- 누적 history 계열(AC, AVR, AVL, 선 누적 사슬), 이웃 색 범위 검사, 검사 순서 변경: 6절과 같다.
- 서브샘플 G-buffer, ray, conservative 층 기반 선 보존(S04, S50, S54): 렌더러 수정과 ms 단위 비용이 든다.

### 인계 문서 6절 측정 결과에 대한 문헌 설명

설명이 문헌에서 나온 것은 가설로 표시한다.

- 빈 compute 패스 약 51 µs: NVIDIA는 graphics↔compute 전환(subchannel switch)과 UAV barrier를 wait-for-idle 원인으로 든다(S19, DX12/Vulkan 기준이고 DX11 드라이버가 같은 규칙을 쓴다는 문장은 없다). AMD도 작은 작업을 직렬화하는 barrier를 줄이라고 한다(S16, S22). S22에 GPU를 비운다는 표현은 없다(2차 대조).
- edge 패스 UAV 쓰기 +23~29 µs: UAV 쓰기가 Early-Z를 끌 수 있다(S13). AMD는 UAV 표면이 압축되지 않거나 부분 쓰기에서 압축 오버헤드가 커진다고 한다(S15, S22). NVIDIA 하드웨어에서 같은 메커니즘이라는 근거는 없다.
- Gather가 별도 fetch보다 느림(+6.5~7.5 µs): gather4는 채널 하나만 읽으므로 다채널 texel에는 여러 번 필요하다(S25, 명세에서 추론한 가설이고 측정으로 확인되지 않았다).
- 화면 전체 texel 읽기 약 2.5 µs: 같은 크기의 문헌 수치는 없다.

## 4. 핵심 질문에 대한 문헌상 답

질문: jitter를 켠 상태에서 history를 읽지 않고도 "이 화소는 resolve가 필요 없다"고 판정하는 방법이 있는가?

**결론.** 읽은 범위의 문헌에는 jitter가 켜진 채로 history를 읽지 않고 "건너뛰어도 깜빡이지 않는다"를 보증하는 방법이 없다. 화소를 건너뛰는 사례(TSCMAA, S29)는 문서에 서브픽셀 jitter 서술이 없다. jitter를 다루는 문헌(S41, S65, S32)은 현재 프레임만으로 만든 판정이 jitter 때문에 프레임마다 흔들린다는 실패 모드를 보고하고, 해법으로 이전 프레임 판정 저장이나 history 비교를 쓴다. 인계 문서가 적은 "TSCMAA는 jitter를 끈다"는 TSCMAA 코드 샘플 문서(S29)로 확인되지 않는다. 문서에 jitter 서술이 없고 샘플 소스는 열지 못했다. 인계 문서의 이 서술은 연구에서 따로 확보한 샘플 소스에서 나왔다. 그 소스는 TSCMAA를 고르면 jitter 체크박스를 끄고 비활성화한다(`AntiAliasingStandalone.cpp`). 공개 출처가 아니므로 논문에는 인용하지 않는다.

**(a) 현재 프레임 정보만 쓰는 판정**

- TSCMAA(S29): 현재 프레임 luma 차이 문턱으로 CMAA 경계 후보를 뽑고 그중 50%만 TAA 후보로 쓴다. 후보가 아닌 화소는 CMAA 결과를 그대로 낸다. 선택된 화소의 history는 읽지만 선택 판정은 현재 프레임이다. 50%를 고르는 기준은 문서에 없다.
- Marrs 외(S31, S32): motion vector로 disocclusion을 판정하는 단계가 다른 기준을 덮어쓰고 early exit한다(이전 색을 읽지 않는다). 이어서 깊이, 법선, mesh ID, 휘도의 3×3 도함수를 쓴다. 저자들은 각 신호가 놓치는 경우가 다르다고 평가하고 조합해 쓴다.
- FSR2(S01): depth clip은 현재 깊이와 재투영한 이전 깊이만 비교해 disocclusion 마스크를 만들고 이전 색은 읽지 않는다. 이 신호는 "history가 틀렸다"를 알리는 것이지 "history 없이 안전하다"를 알리는 것이 아니다.
- checkerboard 재구성(S34): 이번 프레임에 렌더된 화소면 그대로 쓰고, 움직임이 없으면 이전 프레임 값을 그대로 읽고 끝낸다. 입력은 motion vector와 깊이다. 이 경우는 jitter가 아니라 렌더 격자가 판정을 대신한다.
- Hollaender 외(S37): 깊이 분산, 법선 원뿔, 휘도 범위로 화소별 샘플 수를 정한다. temporal이 아니다.
- 실패 모드: Salvi(S41)와 STAR(S65)는 jitter가 매 프레임 다르면 정지 상태에서도 한 화소의 현재 샘플이 프레임마다 바뀌고, 현재 프레임 분포로 만든 판정(clamp 범위, 분산)이 번갈아 달라져 깜빡인다고 한다. Marrs 외(S32)는 서브픽셀 기하가 jitter 한 샘플에만 잡히면 마스크에 나타났다 사라진다고 마스크에서 확인한다.
- "비경계 화소는 두 jitter 위상에서 색이 같다"고 서술하거나 그 가정으로 건너뛰는 출처는 찾지 못했다. SMAA 논문(S58)은 resolve를 화면 전체에 적용하는 것으로 설명하고, STAR(S65)는 jitter 때문에 모든 화소의 샘플 색이 바뀐다고 쓴다. 추정으로, 색 기울기에 jitter 이동량(약 0.25 화소)을 곱한 값이 허용 오차(예: 1/255) 이하인 화소만 두 위상에서 같다고 볼 수 있다. 평탄한 화소에만 성립하고, 질감 세부와 스페큘러가 있는 화소는 비경계여도 위상마다 달라질 수 있다. 우리 ERDB의 차이 band(정지 중 세부 화소가 오가던 비율 Bistro 2.09%→0.004%)가 이 문제의 실측이다. 이 방식은 6절의 이웃 색 범위 검사(ERD, ERD5)와 같은 실패를 반복할 수 있어 시험 전에 그 브랜치의 판정 입력을 확인해야 한다.
- 비용: 현재 프레임 판정은 추가 history 읽기가 없다. 단 TSCMAA는 후보 목록과 indirect dispatch를 쓴다(S29, S30). 우리 측정으로 빈 compute 패스 약 51 µs, edge 패스 UAV 쓰기 +23~29 µs라 후보 목록이나 마스크를 만드는 비용이 따로 든다.

**(b) 이전 프레임 판정을 저장해 쓰는 방식**

- Marrs 외(S31, S32): 마스크를 half 정수 두 개로 32비트 한 텍스처에 묶어 저장한다(방식 값, 이전 프레임 분류 이력). 한 번 분류된 화소는 몇 프레임 같은 분류를 유지하고 motion vector가 크게 바뀌면 초기화한다. Ray Tracing Gems 장(S32)은 jitter가 매 프레임 걸리므로 이 이력이 마스크를 안정시키는 데 중요하다고 설명한다. HPG 논문(S31)은 분류가 빠르게 바뀌며 생기는 깜빡임을 줄인다고만 쓴다(2차 대조). 마스크 생성은 기존 TAA 패스 안에서 하며 별도 패스가 없다.
- FSR2 lock(S01): 화소별 R16G16 float(남은 수명, 생성 시 휘도)를 이중 버퍼로 두고 재투영해 읽는다. 수명은 프레임마다 (초기 수명 / jitter 시퀀스 길이)씩 줄고 휘도가 크게 달라지면 무효다. 이것은 history를 더 믿게 하는 방향이다.
- VALAR와 NVIDIA Adaptive Shading(S35, S36): 다음 프레임의 shading rate를 이전 프레임 입력의 휘도와 velocity로 만든다. 판정이 한 프레임 늦다.
- Filmic SMAA(S60): T2x resolve는 전 화소에서 하고, 건너뛰는 것은 그 뒤의 지수 history 필터다. temporal contrast가 문턱 아래인 화소를 deferred queue로 건너뛴다. jitter resolve 자체를 건너뛰지 않는다.
- 비용과 실패 모드: 판정 텍스처 읽기 한 번과 쓰기 한 번이 더해진다(추정: 읽기 약 2.5 µs). 판정이 한 프레임 늦어 갑자기 움직이는 물체에 반응이 늦고, ATAA는 motion vector 변화를 초기화 조건으로 둔다. VALAR는 판정이 프레임마다 흔들려도 temporal 불안정이 생긴다고 경고한다(S36).

**(c) 타일 단위 판정**

- VALAR와 NVIDIA Adaptive Shading(S36, S35): 16×16 타일(Intel 8×8)별로 이전 프레임 입력의 휘도와 velocity로 shading rate를 정한다. 판정은 compute 패스로 하고 비용이 화면 크기에 비례해 고정이다. Arc A370M 4K에서 셰이딩 호출이 민감도 설정별로 약 1~34% 줄었다(문턱 0.25/0.50/0.75에서 각각 약 1~2%, 15~20%, 30~34%). 쿼터 레이트에서는 coarse 화소가 temporal 정보를 덜 가져 XeSS와 함께 깜빡이거나 깨질 수 있다고 한다.
- CMAA2(S30): 후보 목록과 DispatchIndirect를 쓴다. 문서는 pixel shader 스텐실 마스크 방식이 마스크된 화소에도 스레드를 띄워 낭비한다고 비교한다. Hollaender 외(S37)는 stencil/depth로 같은 k 화소를 모으는 방식이 모든 테스트에서 약 20% 느렸다고 보고했다.
- STAR(S65): UE4의 responsive AA와 Uncharted 4의 stencil 마스크는 "history를 덜 믿을 화소"를 고르는 화소 단위 마스크다. resolve 자체를 건너뛰는 타일 판정은 확인하지 못했다.
- 판정: 타일 판정으로 비용을 줄이려면 판정이 compute 패스 없이 이미 있는 패스의 출력에서 나오거나 아주 작은 해상도의 pixel shader 패스에서 나와야 한다. 문헌 속 구현(S35, S36, S30)을 그대로 쓰면 우리 측정으로는 이득보다 비용이 크다.

**(d) 이미 읽는 값에 신호를 얹는 방식(추가 읽기 없음)**

history 읽기 없이 거부 신호를 얻는 방법으로 문헌에서 찾은 것은 "이미 하는 읽기에 신호를 싣는" 형태뿐이다. SMAA 참조 구현은 velocity를 색 alpha에 실어 이전 색 읽기 하나로 속도 차이를 얻는다(S59). FSR2는 depth clip을 입력 색 alpha에 싣는다(S01). Malan은 누적 가중을 history alpha에 둔다(S48). 이것은 거부 신호를 싸게 얻는 방법이고, jitter를 켠 채 resolve를 건너뛰어도 되는지를 판정하는 방법은 아니다.

**우리 파이프라인에 주는 의미.** 건너뛰기 판정에서 history 읽기를 없애려면 (i) 판정을 현재 프레임 값(깊이, 경계, 휘도 기울기)으로 하되 jitter에 의한 위상 간 색 차이를 허용 오차로 흡수하거나(ERD 계열 위험), (ii) 판정을 이전 프레임에 저장해 수명 동안 재사용하거나(§3의 3번), (iii) 판정 단위를 warp보다 크게 올려 읽기 절감이 실제로 실현되게 해야 한다(§3의 4번). 어느 쪽도 jitter 흔들림 방지를 문헌이 보증하지 않는다.

## 5. 확인 못 한 출처

열려고 했으나 본문을 읽지 못한 것과 시도하지 않은 것이다. 50개에 세지 않았다.

본문을 열지 못한 것

- Yang, Zhdan, Kilgariff, Lum, Zhang, Johnson, Rydgård, "Visually Lossless Content and Motion Adaptive Shading in Games", PACMCGIT 2(1), I3D 2019: 서지는 검색 결과로 확인했고 ACM 페이지가 403이다. NVIDIA 해설 블로그(S35)로 대신했다.
- Mark, McMillan, Bishop, "Post-Rendering 3D Warping", I3D 1997: 서지만 검색 결과로 확인, 본문 링크가 비어 있거나 접근 거부.
- Walter, Drettakis, Parker, "Interactive Rendering using the Render Cache", Eurographics Workshop on Rendering 1999: 서지만 확인, 본문 서버에 연결하지 못했다.
- Scherzer 외, "Temporal Coherence Methods in Real-Time Rendering", CGF 31(8), 2012(STAR): 서버 시간 초과. 같은 저자들의 Eurographics 2011 STAR(S70)와 SIGGRAPH Asia 2010 강의 노트(S64)를 읽었다.
- Stappen, Unterguggenberger, Kerbl, Wimmer, "Temporally Stable Content-Adaptive and Spatio-Temporal Shading Rate Assignment for Real-Time Applications", Pacific Graphics 2021 단신: 서지만 확인, diglib 연결 실패.
- Vaidyanathan 외, "Coarse Pixel Shading", HPG 2014: PDF 접근 거부 또는 크기 한도 초과. 서지(DOI 10.2312/hpg.20141089)만 확인.
- Guo, Chen, Dong, Tong, "Classifier Guided Temporal Supersampling for Real-time Rendering", Pacific Graphics 2022: diglib 연결 시간 초과.
- Persson, GPAA/GBAA(Humus 사이트와 GPU Pro 2): 호스팅 보안 확인 페이지만 반환.
- Drobot, GPU Pro 6 "Hybrid Reconstruction Antialiasing" 장: 책 본문은 못 열고 SIGGRAPH 노트(S33)만 읽었다.
- Lottes, TSSAA 블로그(2011): 원본 링크가 사라졌다고 Filmic SMAA와 Call of Duty 발표가 적고 있다.
- Reshetov, "Morphological Antialiasing", HPG 2009: 이번 조사에서는 열지 않았다(이전 조사에서도 본문 미확인).
- Intel TSCMAA 샘플 소스: 코드 샘플 PDF(S29)는 첨부 패키지로만 언급하고 GameTechDev GitHub에도 저장소가 없다. "TAA 후보 50% 기준"과 jitter 처리 여부를 소스로 확인하지 못했다.
- Unreal Engine 소스(`PostProcessTemporalAA.usf`, `VelocityCommon.ush`, `BasePassPixelShader`)와 UE TSR 발표(Abadie, SIGGRAPH 2022 Advances): 공식 저장소는 계정 연동이 필요해 raw 주소가 404였고 공개 사본을 찾지 못했다. "UE는 velocity buffer를 움직이는 물체에만 쓰고 정적 화소는 depth로 재투영한다"는 서술은 STAR(S65)와 Epic 문서(S05)와 AMD 글로만 간접적으로 확인했고, 소스로는 확인하지 못했다.
- Schied 외, SVGF(HPG 2017), Salvi 2017 "Deep learning: the future of real-time rendering", Čech 2023(TU Wien TAA 보고서), Csébfalvi, "Fast Catmull-Rom Spline Interpolation for High-Quality Texture Sampling"(CGF 2018): 검색 결과로 존재만 확인했거나 크기 한도 초과로 본문을 못 읽었다.
- McGuire 외, "A Reconstruction Filter for Plausible Motion Blur", I3D 2012: 서지만 확인, PDF가 크기 한도 초과. 후속 논문(S11)을 읽었다.
- Xiao 외, "Neural Supersampling for Real-time Rendering"와 ExtraSS: 이번 조사에서 얇은 구조 서술을 찾지 않았다(이전 조사에 서지가 있음).
- Wihlidal, "Optimizing the Graphics Pipeline with Compute", GDC 2016, El Mansouri, "Rendering Rainbow Six Siege", GDC 2016: GDC Vault 유료 접근 또는 링크 404.

시도하지 않았거나 검색 요약만 본 것

- Unigine TAA 문서, Amulet(arXiv 2608.10423), US10319064 등 특허 서술, gamedev.net 포럼 글, Wicked Engine 블로그, Intel GPU 최적화 가이드, NVIDIA Nsight 문서, Arm Bjørge "Bandwidth-Efficient Rendering"(모바일 tile GPU 중심이라 제외), Gubran 외 arXiv 1903.06658(목적과 맞지 않아 제외).
- 얇은 선 깜빡임과 끊김에 대한 지각 연구: 검색에서 얇은 선 렌더링에 특화된 연구를 찾지 못했다.

읽었으나 이번 질문과 관련된 내용이 없어 출처 수에서 제외한 것

- Marrs 외 ATAA를 velocity와 대역폭 관점에서 읽은 것(S31은 다른 주제에서 셌다), NVIDIA DLSS 프로그래밍 가이드(S53은 얇은 선 절만 셌다), Diligent TAA, FSR2 문서의 시간 표(총 시간만 있고 패스별 수치 없음), Qualcomm Adreno의 TAA 단독 시간(찾지 못함).

주의: SMAA 논문(S58)에는 "1TX/2TX"라는 용어가 없다. 1TX는 Sousa 2013(S12)의 SMAA 1TX를 Filmic SMAA 발표(S60)가 인용한 것이고, 이 문서의 S12는 Sousa 2013 슬라이드의 일부(앞 100,000자)만 읽었다.

## 부록. T번호와 S번호 대응

- S01: T1-01, T3-09, T4-13, T2-19, T2-22, T5-11
- S02: T1-02, T4-10, T5-14
- S03: T1-14
- S04: T1-07, T4-16
- S05: T1-05, T2-08
- S06: T1-06
- S07: T1-08, T6-14
- S08: T1-15
- S09: T1-16
- S10: T1-17
- S11: T1-18
- S12: T1-19, T2-26
- S13: T2-01
- S14: T2-02
- S15: T2-03
- S16: T2-04
- S17: T2-05
- S18: T2-07, T6-15
- S19: T2-10
- S20: T2-11
- S21: T2-13, T5-20
- S22: T2-14
- S23: T2-15
- S24: T2-16
- S25: T2-18
- S26: T2-20
- S27: T2-21
- S28: T2-23
- S29: T3-01, T1-12, T5-16
- S30: T3-02, T2-06, T5-17
- S31: T3-03, T4-20, T5-04
- S32: T3-12
- S33: T3-06, T2-24, T4-04, T5-08
- S34: T3-07, T1-13
- S35: T3-04
- S36: T3-05
- S37: T3-11
- S38: T3-15
- S39: T3-10, T4-05
- S40: T4-01, T2-25, T5-02, T6-12
- S41: T4-02, T1-04, T3-14, T5-03, T6-13
- S42: T4-09, T5-13
- S43: T4-03
- S44: T4-06
- S45: T4-11
- S46: T4-12
- S47: T4-14
- S48: T4-18
- S49: T5-01
- S50: T5-09
- S51: T5-10
- S52: T5-12
- S53: T5-15
- S54: T5-18
- S55: T5-19
- S56: T5-21
- S57: T5-22
- S58: T6-01, T1-09, T2-12, T3-08, T5-05
- S59: T6-02, T2-09, T4-17
- S60: T6-03, T4-08, T5-07
- S61: T6-04, T1-03, T2-17, T4-15
- S62: T6-05, T1-10
- S63: T6-06
- S64: T6-07
- S65: T6-08, T3-13, T4-07, T5-06
- S66: T6-09
- S67: T6-10
- S68: T6-11
- S69: T6-16
- S70: T6-17
- S71: T6-18, T1-11, T1-20, T4-19
