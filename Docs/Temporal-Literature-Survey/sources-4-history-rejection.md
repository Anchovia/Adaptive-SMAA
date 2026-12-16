# 주제 4: history 거부와 잔상

범위: temporal history를 언제 버리거나 줄이는지(neighborhood clamp/clip, 같은 위상·깊이·object ID·velocity 검사, reactive mask, 신경망 보정, 레이트레이싱 재투영 검증)와 각 검사의 비용 및 막는 잔상 종류.

비고: 비용은 "history 검사 자체에 드는 추가 texture 읽기, 추가 패스, 메모리"를 중심으로 적는다. 잔상 종류는 (a) 카메라 정지 + 물체 이동, (b) 카메라 + 물체 이동, (c) 가림 해제(disocclusion)로 구분한다.

### T4-01 Karis, "High Quality Temporal Supersampling", SIGGRAPH 2014 Advances in Real-Time Rendering
- 서지: Brian Karis (Epic Games) / High Quality Temporal Supersampling / SIGGRAPH 2014 Advances in Real-Time Rendering in Games / https://de45xmedrsdbp.cloudfront.net/Resources/files/TemporalAA_small-59732822.pdf (advances.realtimerendering.com/s2014 에 pptx로 올라와 있음, 이번에는 위 PDF 사용)
- 종류: 발표
- 확인 범위: 슬라이드 전체(PDF 55쪽, pdftotext로 본문 추출)
- 핵심: 현재 프레임 3×3 이웃의 min/max(두 가지 이웃 범위를 평균해 둥글게 만든 모양)를 YCoCg 상자로 잡고, history를 clamp하지 않고 상자에 선분으로 clip한다(clamp는 색이 상자 모서리에 몰림). 속도 가중이나 깊이 비교는 "샘플마다 깊이가 다르고 음영이 바뀌어서" 신뢰하기 어렵다고 보고 neighborhood clamp를 주된 거부 수단으로 쓴다. 반투명 물체는 "Responsive AA" 재질 플래그로 stencil을 쓰고 TAA 패스가 stencil을 읽어 feedback을 최소로 한다. 깜빡임 방지로는 history가 clamp 경계 근처일 때 blend factor를 낮춘다(별도 저장 없음, 이전 시도는 alpha 채널에 분산 이력(clamp가 일어난 기억)을 저장하고 blend 계수를 줄였다가 회복시켰으나 반응성 문제 등이 있어 지금 방식으로 바꿨다고 서술).
- 비용 정보: 원문에 없음(ms 수치 없음, 슬라이드에는 '노이즈 필터는 추가 비용 없음'이라는 문장만 있고 clamp 비용 서술은 없음). 아래는 슬라이드 구조에서 읽은 것: clamp는 현재 프레임 3×3 이웃 읽기와 history 읽기 1회, Responsive AA는 stencil 테스트 1회.
- 우리 파이프라인과의 관계: resolve 비용 중 이웃 min/max 계산이 history 읽기와 함께 한 패스에 들어 있다. "history를 clamp 범위 근처에서 blend 낮춤"과 "alpha에 clamp 이력 저장"은 history 읽기 한 번으로 거부 신호를 얻는 선례다(이동/정지 모두). 단 SMAA T2x는 clamp 없이 같은 위상 비교로 가므로 직접 대체는 아니다.
- 이미 시험했는지: 아니오(우리 ERSP 계열은 clamp를 쓰지 않음).
- 이전 조사: 없음(brief의 이전 조사 목록에 없음)

### T4-02 Salvi, "An Excursion in Temporal Supersampling", GDC 2016 (NVIDIA)
- 서지: Marco Salvi (NVIDIA) / An Excursion in Temporal Supersampling / GDC 2016 Developer Tools & Techniques / https://developer.download.nvidia.com/gameworks/events/GDC2016/msalvi_temporal_supersampling.pdf
- 종류: 발표
- 확인 범위: 슬라이드 전체(56쪽, 발표자 노트 본문 추출)
- 핵심: 지난 프레임 resolve 색은 현재 프레임 샘플의 볼록 껍질 안에 있어야 일관적이라고 보고, 밖이면 segment를 껍질(실제로는 AABB)에 clip한다. AABB가 너무 느슨해 잔상이 생기는 경우를 줄이려고 현재 이웃 색의 평균 μ와 표준편차 σ로 상자를 만든다(variance clipping, γ=1 권장, 큰 γ는 안정성↑ 잔상↑). 원래 min/max 상자와 교차시켜 더 커지지 않게 한다. 1차·2차 moment를 blur 패스로 미리 필터링하면 큰 창(7×7)에서도 싸게 할 수 있다고 제안한다. variance가 줄면 history가 매번 현재색으로 리셋되어 정지 중에도 깜빡임이 생긴다고 경고한다(얇은 선이 jitter 때문에 샘플에서 빠질 때).
- 비용 정보: 원문에 없음(ms 수치 없음). 구조상 추가 비용은 이웃 3×3에서 첫 두 moment를 구하는 연산이고 history 읽기는 기존과 같다(이는 슬라이드 구조에서 읽은 것이며 원문이 수치로 밝힌 것은 아님). 큰 창은 moment를 미리 blur해 싸게 할 수 있다고 제안.
- 우리 파이프라인과의 관계: 거부 신호를 "이미 읽는 이웃에서 통계로 만든다"는 점이 핵심. 이웃 moment를 현재 프레임 패스에서 만들어 두면 resolve에서 history 읽기만 추가하면 된다. 정지 중 얇은 선 깜빡임 설명은 우리 1화소 선 조각남(④ 공통)과 같은 현상.
- 이미 시험했는지: 아니오.
- 이전 조사: 없음

### T4-03 Valient, "Taking Killzone Shadow Fall Image Quality into the Next Generation", GDC 2014 (Guerrilla Games)
- 서지: Michal Valient (Guerrilla Games) / Taking Killzone Shadow Fall Image Quality into the Next Generation / GDC 2014 / https://www.guerrilla-games.com/media/News/Files/GDC2014_Valient_Killzone_Graphics.pdf
- 종류: 발표
- 확인 범위: 슬라이드 전체(112쪽, 텍스트 추출; 슬라이드 그림 세부는 안 봄)
- 핵심: 멀티플레이 960×1080 체커보드(홀짝 화소 번갈아 렌더링)에서 이전 두 반해상도 프레임을 보관하고 N과 N-2의 색 이웃 유사도와 motion 연속성을 검사해, 비슷하면 N-1 화소를 받아들이고 아니면 N에서 보간한다. 같은 위상끼리 비교하므로 jitter의 영향을 받지 않는다. TAA 쪽은 history 약 16프레임 분량을 쌓고 "색 유사도" 기준으로 blend하며, 반사에는 이웃 색 범위를 쓴다. 볼륨 버퍼에는 `lerp(current, previous, 0.5*saturate(similarity))` 식으로 색·깊이 유사도로 가중한다. 재투영은 "motion이 일관적이고 색이 비슷한 안전한 경우에만" 한다고 쓴다.
- 비용 정보: 해당 부분에 ms 수치 없음. 체커보드 재투영 전체가 "보통 80% 성능 향상"이라고만 나옴.
- 우리 파이프라인과의 관계: 우리 같은 위상 비교(t와 t-2, sRGB 1.5/255)의 원형. 이 슬라이드는 비교 위치가 N과 N-2라는 것과 motion 연속성을 함께 본다는 것까지만 알려 주고, 비교용 N-2 읽기의 비용이나 저장 방식은 적지 않았다. 카메라 정지 중 물체 잔상(a)을 막는다.
- 이미 시험했는지: 예(ERSP 규칙 5, `experiment/edge-t2xr-phase-check` 3066d58).
- 이전 조사: 없음

### T4-04 Drobot, "Hybrid Reconstruction Anti Aliasing", SIGGRAPH 2014 Advances (Ubisoft)
- 서지: Michal Drobot (Ubisoft Montreal) / Hybrid Reconstruction Anti-Aliasing / SIGGRAPH 2014 Advances in Real-Time Rendering in Games / https://advances.realtimerendering.com/s2014/drobot/HRAA_notes_final.pdf
- 종류: 발표
- 확인 범위: 슬라이드 전체(86쪽, 발표자 노트 본문 추출)
- 핵심: Killzone 방식의 확장으로, 실제 슈퍼샘플링에는 서로 다른 두 프레임만 쓴다. "Motion Flow 제약"이 가림 해제의 정확성을, "Color Flow 제약"이 색 신선도와 정지 시 jitter 없음을 보장한다고 설명한다(지수 history는 한 샘플을 제거할 수 없어 유한 길이 jitter 패턴에서 수렴하지 못하고 고대비 세부가 번갈아 나타났다 사라지는 fizzing이 생긴다는 점이 이유). 유사도 판정에는 SAD 같은 이웃 유사도를 쓰고, GCN의 msad4 하드웨어 명령을 활용할 수 있다고 적는다. 또 history 샘플이 이웃 평균에 가까우면 새 정보가 없고, 멀면 새 정보이거나 변동일 수 있다는 "주파수 기반 수용 기준"으로 국소 min/max를 지수 가중의 부드러운 경계로 쓴다.
- 비용 정보: 원문에 없음(이 부분에 ms 수치 없음).
- 우리 파이프라인과의 관계: 이웃 SAD 같은 이웃 단위 비교로 N과 N-2를 비교하는 것은 Killzone 방식의 연장이다. 정지 중 지수 history의 fizzing 지적은 우리 누적 history 계열(AC/AVR/AVL)의 정지 구간 문제와 관련 있을 수 있으나, 우리 실험 기록에서 같은 원인으로 확인한 것은 아니다.
- 이미 시험했는지: 부분적으로(같은 위상 검사 ERSP는 예, 이웃 SAD는 아니오).
- 이전 조사: 없음

### T4-05 Jimenez, "Dynamic Temporal Antialiasing and Upsampling in Call of Duty", SIGGRAPH 2017 Advances / Digital Dragons 2018
- 서지: Jorge Jimenez (Activision) / Dynamic Temporal Antialiasing and Upsampling in Call of Duty / SIGGRAPH 2017 Advances in Real-Time Rendering (Digital Dragons 2018 재발표) / https://www.activision.com/cdn/research/Dynamic_Temporal_Antialiasing_and_Upsampling_in_Call_of_Duty_v4.pdf
- 종류: 발표
- 확인 범위: 슬라이드 전체(텍스트 추출, 그림 설명 일부는 못 봄)
- 핵심: (1) history를 bicubic으로 다시 샘플하면 번지므로, 이미 neighborhood clamp 때문에 읽어 둔 현재 프레임 이웃색으로 history 이웃을 추정해 5탭 bicubic을 1탭(+이미 읽은 4개)으로 줄인다. 이웃 읽기를 재사용해 history 읽기 수를 줄인 예다. (2) jitter를 velocity에 맞춰 줄인다: 속도 약 0.5 px에서는 jitter를 끄고 약 1 px에서는 2배 jitter로 둔다(vertex shader에서 `scale = 0.5+0.5*cos(π·velocity/jitterDistance)`). 속도에 따라 최적 sampling이 달라서 Halton16이 1x/2x보다 낫다고 할 수 없다는 점이 요지다. (3) 1/2해상도 nearest velocity를 compute로 미리 만들고 depth 10비트+velocity 22비트를 uint 하나로 묶어 `min()` 한 번으로 가장 가까운 velocity를 고른다(gather 3→1, velocity 버퍼 7.91 MB→0.98 MB).
- 비용 정보: PlayStation 4, 1920×1080 입력 T2x 0.8~0.99 ms(범위 표기 원문 그대로, 전체 temporal 패스). GCN 셰이더 통계로 1탭 spatio-temporal bicubic 추정 372 사이클, 9탭 spatial bicubic 1868 사이클(5배 차이, 원문 "estimated cost").
- 우리 파이프라인과의 관계: "이미 읽은 이웃 재사용"(velocity/resolve 패스 모두)과 "velocity에 따라 jitter 크기 조절"(이동 구간에서 jitter 자체를 줄이면 resolve가 필요한 화소가 줄 수 있음)이 두 줄기다. 후자는 핵심 질문에 직접 닿는다. 정지 구간에서 jitter를 끄지 않는 SMAA T2x와 맞지 않아서 이동 구간 쪽 아이디어다.
- 이미 시험했는지: 아니오(우리 선택 경로에서 이동 중 jitter 끄기는 있었으나 속도 연동은 아님: 인계 문서 4절 SEL의 "이동 중 jitter 없음" 참조).
- 이전 조사: 없음

### T4-06 Ikkala 외, "k-DOP Clipping: Robust Ghosting Mitigation in Temporal Antialiasing", SIGGRAPH Asia 2024 Technical Communications
- 서지: Julius Ikkala, Tuomas Lauttia, Pekka Jääskeläinen, Markku Mäkitalo (Tampere Univ.) / k-DOP Clipping: Robust Ghosting Mitigation in Temporal Antialiasing / SA Technical Communications '24 (Tokyo, 2024-12) / DOI 10.1145/3681758.3697996 / https://webpages.tuni.fi/vga/publications/k_DOP_clipping_Ikkala2024.pdf
- 종류: 논문
- 확인 범위: 본문 전체(4쪽, 부록 셰이더 코드는 안 봄)
- 핵심: 현재 이웃 색의 AABB 대신 축을 임의로 고른 k-DOP(16~32축)로 볼록 껍질에 더 가깝게 clip한다. RGB/YCoCg AABB는 이웃에 없는 색(예: 자홍)을 통과시켜 잔상을 만든다. 축 수가 늘수록 잔상은 줄고 시간이 늘며, variance clipping(γ=1)은 잔상을 더 줄이지만 shimmer가 늘어 안정성과 잔상이 항상 맞바꿈이라고 측정으로 보였다. 한계: 이웃 색 범위 안에 들어가는 잔상색(어두운 배경 위 검은 물체 등)은 clip으로 못 잡으며, 현재 프레임 이웃에 의존하지 않는 방법이 필요하다고 썼다.
- 비용 정보: GTX 1080 Ti, TAA 패스 1000프레임 평균(해상도는 본문에 안 적혀 있음; 학회 프로그램 소개에는 1080p라고 되어 있으나 논문 본문에서는 확인 못 함). Grass 장면: RGB 0.449 ms, YCoCg 0.452, 32-DOP 0.662, 16-DOP(장면 최적 축) 0.538, RGB+Var 0.465, YCoCg+Var 0.451, 32-DOP+Var 0.665 ms. Asphalt: RGB 0.428, YCoCg 0.465, 32-DOP 0.635, 16-DOP 0.528 ms. RTX 3090에서는 AABB 약 160 µs, 32-DOP 210 µs. variance clip 자체는 시간에 영향 거의 없음.
- 우리 파이프라인과의 관계: clip 계열 비용을 AABB에 +60~200 µs(1080 Ti)로 보여 준다. 우리 resolve 전체가 31~41 µs이므로 clip 계열 도입은 비용 면에서 쓸 수 없고, 이 논문에서 쓸 수 있는 부분은 "현재 이웃 색에만 의존하는 거부는 이웃 색 범위 안의 잔상을 못 잡는다"는 한계 진술뿐이다(우리 같은 위상 비교가 이 한계를 보완).
- 이미 시험했는지: 아니오(SMAA T2x에는 clamp가 없고 같은 위상 비교와 band를 쓴다).
- 이전 조사: 있음(k-DOP, 본문은 이번에 읽음)

### T4-07 Yang, Liu, Salvi, "A Survey of Temporal Antialiasing Techniques", Eurographics 2020 STAR (CGF 39(2))
- 서지: Lei Yang, Shiqiu Liu, Marco Salvi (NVIDIA) / A Survey of Temporal Antialiasing Techniques / Computer Graphics Forum 39(2), Eurographics 2020 STAR, pp. 607-621 / DOI 10.1111/cgf.14018 / http://behindthepixels.io/assets/files/TemporalAA.pdf (저자 사이트 사본)
- 종류: 논문(STAR)
- 확인 범위: 4절(history 검증: rejection, rectification), 6.1.2, 6.2, 6.3, 7절, 8.3절 본문. 나머지는 훑기만.
- 핵심: history 검증을 거부(α를 1로 하거나 하한을 둠)와 보정(rectify)으로 나눈다. 거부 신호는 기하(깊이, 법선, object ID, motion vector)와 색으로 나뉜다. 기하 신호는 가림 해제는 잡지만 조명/음영 변화를 못 잡고 필터링이 안 되는 신호라 부드러운 가장자리에 불연속을 넣을 수 있다고 한다. 색 신호는 현재 샘플이 aliased이라 history와 직접 비교하면 편향되어서, Yang 2009는 오차를 반지름 3 상자 필터로 거른 뒤 α 하한으로 쓰고, Malan은 이웃 색 상자 안/근처면 history를 유지한다. **같은 표면 위치의 원시 샘플끼리 비교하는 방법**으로 Killzone과 HRAA의 홀짝 프레임 N과 N-2 비교를 들고, 움직임이 없을 때 직접 비교할 수 있다고 한다(Schied의 forward projection 샘플 재음영도 같은 부류). 잔상은 이웃 대비가 큰 곳에서 색 상자가 커져 잘못된 history가 통과하는 것이 원인(6.2). 대응으로 UE4의 responsive AA(stencil → α 증가), Uncharted 4의 stencil 마스크 팽창(가장자리 화소는 마스크가 없는 경우가 있어서), Filmic SMAA의 깊이 비교 실패 시 history 강제 갱신, INSIDE의 속도가 클수록 motion blur 화소로 전환을 든다. 정지 중 깜빡임(6.3)은 jitter가 만드는 색 변화를 거부 신호가 오인해서 생기며, 잔상 방지와 깜빡임 방지가 서로 맞바꿈이라고 서술한다. 오탐(유효한 history를 무효로 봄)은 흐림과 불안정, 미탐은 잔상과 lag.
- 비용 정보: UE4 TAA 패스 RTX 2080 Ti, 1920×1080에서 0.14 ms(TAAU 0.15), 2560×1440 0.24, 3840×2160 0.52 ms. history 검사 항목별 비용은 원문에 없음.
- 우리 파이프라인과의 관계: 우리 같은 위상 비교는 "같은 표면 위치 원시 샘플 비교" 항목에 해당하고, 정지 중 오가는 화소를 band로 막은 것은 "정지 중 jitter 때문에 거부가 오인" 항목에 해당한다. 이 STAR는 비용 분류를 하지 않아 µs 근거로는 못 쓴다. 거부 신호 후보 목록(기하 / 색 / 같은 위치 비교 / 이웃 상자)으로는 쓸 수 있다. 가림 해제(c)와 잔상(b) 구분의 근거 자료.
- 이미 시험했는지: 부분적(같은 위상 비교 ERSP 예, 깊이 비교는 DepthEarly 계열은 정지 직후용이었고 일반 가림 해제 검사는 아니오).
- 이전 조사: 있음(본문은 이번에 읽음)

### T4-08 Jimenez, "Filmic SMAA: Sharp Morphological and Temporal Antialiasing", SIGGRAPH 2016 Advances in Real-Time Rendering
- 서지: Jorge Jimenez (Activision) / Filmic SMAA: Sharp Morphological and Temporal Antialiasing / SIGGRAPH 2016 Advances in Real-Time Rendering in Games / https://advances.realtimerendering.com/s2016/Filmic%20SMAA%20v7.pptx
- 종류: 발표
- 확인 범위: 슬라이드 본문과 발표자 노트 전체(pptx 텍스트 추출, 그림은 못 봄)
- 핵심: T2x는 jitter 때문에 현재와 직전 프레임을 직접 비교하면 정지 영상에서도 자주 거부되므로 **N과 N-2를 비교**한다(Drobot 2014). 여기에 N-1과 N-3 비교를 더하면 잔상 화소를 더 자주 잡는다. 원래 3×3 SAD는 비싸서, 프레임마다 luma를 따로 저장하고 Gather로 2×2 블록을 읽어 읽기 수를 18개에서 2개로 줄이며, 정합은 "현재 2×2의 각 샘플에 대해 이전 2×2에서 가장 가까운 값의 차이를 합산"한다(회전과 원근 변환에는 SAD가 부적합하다는 이유). 가림 해제는 velocity 가중(velocity가 너무 다르면 blend하지 않음)과 색 가중(N vs N-2, velocity가 없는 알파 혼합 물체에도 작동)을 함께 쓴다. neighborhood clamp는 변동이 큰 이웃 창에서 잔상을 다 못 막아서, **이웃 중 카메라에 가까운 깊이를 현재와 이전 프레임에서 비교**하는 깊이 검사(1/2 해상도 nearest depth)를 더하고, 알파 혼합은 UE4의 Responsive AA로 처리한다. temporal 필터는 시간 대비가 임계 이하인 화소를 건너뛰고, 필터가 필요한 화소를 "temporal edges"라는 deferred queue에 넣어 처리한다. 깜빡임은 공간 대비의 시간 변화를 추적해 수렴 시간을 늘려서 막는다(Karis의 distance to clamp는 SMAA 출력의 가장자리 그라디언트에서 "들러붙는" 문제가 있어 대체).
- 비용 정보: PlayStation 4, 1080p에서 전체 기법 0.75~1.05 ms(발표자 노트 원문), 최종판이 초기 구현의 2배 빠름. 대비 인식 Quincunx 0.02 ms (PS4 1080p). compute 최적화가 SMAA에서 0.3 ms 절감(PS4 1080p). velocity 버퍼 16비트 7.91 MB → 1/2 해상도 8비트 약 1 MB. 이 발표는 SMAA T2x 결과를 직접 다루므로 아래 관계가 가장 가깝다. 개별 검사(N vs N-2, 깊이)의 ms는 원문에 없음.
- 우리 파이프라인과의 관계: (1) N vs N-2는 우리 같은 위상 비교의 직접 출처이고, 이쪽은 luma 저장+Gather로 읽기 수를 줄이는 방식이다. 우리가 이미 texel 읽기를 하는 resolve/neighborhood에서 luma를 R8 같은 작은 포맷으로 따로 저장하면 같은 위상 비교의 읽기 대역폭이 줄 수 있다(정지·이동 모두). (2) "temporal edges deferred queue"는 우리 경계 선택(ERSP)과 같은 계열이며 "시간 대비 임계 이하 화소는 건너뛰기"는 정지 구간에서 history 읽기 없이 건너뛸 후보 판정(현재 프레임 두 위상 비교)에 쓸 수 있는 발상이다. (3) 깊이 검사는 우리가 이미 읽는 depth를 재사용하는 가림 해제 검사(이동 구간, 잔상 c).
- 이미 시험했는지: 부분적(N vs N-2는 ERSP 규칙 5, 깊이 검사/N-1 vs N-3/luma Gather 저장/deferred queue는 아니오. 인계 문서 6절의 Gather G는 neighborhood의 raw edge texel 읽기이고 luma 저장 방식이 아님).
- 이전 조사: 없음

### T4-09 Xu, "Temporal Antialiasing in Uncharted 4", SIGGRAPH 2016 Advances in Real-Time Rendering
- 서지: Ke Xu (Naughty Dog) / Temporal Antialiasing in Uncharted 4 / SIGGRAPH 2016 Advances in Real-Time Rendering in Games / https://advances.realtimerendering.com/s2016/s16_Ke.pptx
- 종류: 발표
- 확인 범위: 슬라이드 전체(pptx 텍스트 추출, 91장, 그림은 못 봄; 발표자 노트는 없음)
- 핵심: 3×3 RGB min/max clamp(Dust 514 방식)가 풀, 어두운 곳의 밝은 조명 같은 고주파·고대비 영역에서 상자가 커져 잔상을 못 막는다는 것을 확인하고, 잔상을 일으키는 물체에만 수작업으로 stencil 2비트를 붙여 처리한다. TAA 셰이더가 현재와 이전 프레임의 stencil을 비교해 다르면 blend 계수를 1로 하여 history를 버리고, 그때는 현재색을 3×3 가우시안으로 흐린 값을 쓴다(새로 드러난 화소가 유난히 날카롭고 aliased 되기 때문). 가장자리는 AA를 위해 서로 다른 물체를 섞어야 하므로 3×3 이웃 stencil 중 하나라도 다르면 이 검사를 건너뛴다. 색 history는 선형 샘플, stencil history는 point 샘플이라 경계에서 1화소 두께 잔상이 남아 stencil 윤곽을 1화소 팽창시킨 버퍼를 따로 만들어 이전 프레임용으로 보관한다. blend 계수는 UE4 방식에 history가 clamp 근처일 때 감소 규칙을 더한다. 화면 밖 history는 감지해 계수를 1로 둔다.
- 비용 정보: PlayStation 4, 1080p. 메인 TAA 셰이더 0.8 ms 이하, sharpen 0.15 ms, stencil 팽창 셰이더 0.4 ms(별도 패스). motion vector 계산은 별도라고만 적음.
- 우리 파이프라인과의 관계: 비용 구조가 우리에게 중요하다. 검사에 필요한 것은 (현재 stencil 1회 + 3×3 이웃 stencil + history 쪽 stencil 1회)인데, 이웃 stencil 읽기와 "팽창 패스 0.4 ms"는 메인 셰이더의 절반이다. 우리 환경은 ④ resolve 전체가 31~41 µs이므로 별도 팽창 패스는 맞지 않다. stencil 마스크로 가림 해제 거부를 하는 방식은 (b) 카메라+물체 이동 잔상용이며, 우리 강체 object velocity(ERSP-OV)가 같은 목적을 velocity로 달성했다.
- 이미 시험했는지: 부분적(object velocity로 같은 잔상은 처리, stencil 마스크 방식 자체는 아니오).
- 이전 조사: 없음

### T4-10 Pedersen / Playdead, INSIDE temporal reprojection 공개 소스 (MIT)
- 서지: Lasse Jon Fuglsang Pedersen (Playdead) / Temporal Reprojection Anti-Aliasing (INSIDE 소스 공개) / https://github.com/playdeadgames/temporal (Assets/Shaders/TemporalReprojection.shader, README.md). GDC 2016 발표 "Temporal Reprojection Anti-Aliasing in INSIDE"의 슬라이드 PDF는 열지 못했다(아래 "확인 못 한 출처").
- 종류: 소스
- 확인 범위: 소스 파일 TemporalReprojection.shader 전체, README
- 핵심: 한 패스에서 현재 색 1회, history 1회(velocity로 이동한 위치)와 3×3 이웃 9회(MINMAX_3X3), 또는 v2의 4탭 가변 이웃(속도가 작을수록 이웃 반경 0.5~0.667 texel 안에서 가변)을 읽고 YCoCg AABB로 clamp/clip한다. 색차(chroma) 범위는 휘도 범위의 1/4로 줄여 현재 중심 화소의 색에 가깝게 한다. feedback 가중은 history와 현재의 휘도 차로 만들며 `1 - |lum0-lum1| / max(lum0, lum1, 0.2)`의 제곱을 `_FeedbackMin.._FeedbackMax` 사이에 보간한다(Lottes의 비편향 휘도 차). 이 가중은 **이미 읽은 현재 색과 clamp된 history 색만 쓰므로 읽기가 추가되지 않는다.** 움직임이 빠를수록(velocity 2 px 이하는 temporal 결과, 15 px 이상은 motion blur 결과) 모션 블러 색으로 전환해 잔상 자체를 가린다. 출력은 렌더 타깃 2개(history용 `buffer`와 화면용 `screen`)에 동시에 쓴다. velocity는 3×3에서 가장 가까운 깊이의 것을 쓰는 dilation 옵션이 있다.
- 비용 정보: 원문(소스)에 없음. 읽기 횟수는 코드에서 센 값(색 1+history 1+이웃 9 또는 4+velocity 1+깊이/velocity dilation 시 9+1).
- 우리 파이프라인과의 관계: (1) history clamp 대신 "휘도 차이 가중"은 history 읽기만으로 거부 신호를 얻는 가장 싼 형태. 우리 FR의 render target 2개 쓰기 구조와 같다. (2) 속도가 클 때 화면 출력만 motion blur 쪽으로 돌려 잔상을 가리는 방식은 이동 구간에서 history 거부 대신 쓸 수 있으나 화질이 달라져 ④와 비슷한 품질이라는 목표에 맞는지 검토가 필요하다. (3) 4탭 이웃은 읽기 수를 줄이는 변형(단 이웃이 줄면 상자가 좁아져 깜빡임 증가).
- 이미 시험했는지: 부분적(render target 2개 합치기는 FR). 휘도 가중과 velocity 연동 motion blur 전환은 아니오.
- 이전 조사: 없음

### T4-11 Herveau, Piochowiak, Dachsbacher, "Minimal Convolutional Neural Networks for Temporal Anti Aliasing", HPG 2023
- 서지: Killian Herveau, Max Piochowiak, Carsten Dachsbacher / Minimal Convolutional Neural Networks for Temporal Anti Aliasing / High-Performance Graphics 2023 (Delft), pp. 33-41 / DOI 10.2312/hpg.20231134 / https://cg.ivd.kit.edu/publications/2023/neuraltaa/2023_neuraltaa.pdf
- 종류: 논문
- 확인 범위: 3~6절 본문(구조, 입력, 비용, jitter 처리), 결과 절 일부
- 핵심: 4층 합성곱 신경망이 화소마다 5×5 필터 커널 둘을 예측해 현재 프레임 색과 재투영된 이전 출력의 가중합을 만든다. 입력은 현재 RGB, motion vector, depth, 이전 출력 RGB와 학습되는 상태 채널 5개(RNN의 hidden state)이고 history 거부와 보정을 명시적 clamp 없이 네트워크가 학습으로 대신한다. 재투영은 Catmull-Rom. jitter 순서(Halton 2,3)마다 서로 다른 가중치 집합을 쓰는 것이 성능을 올렸다. 저자 평가에서 variance clipping TAA보다 얇은 선 깜빡임과 잔상이 적었다.
- 비용 정보: RTX 3060, TensorFlow(Python, 32비트) 비최적화 구현, 640×480에서 프레임당 거의 200 ms(대부분 Catmull-Rom 구현), 순수 네트워크 추론은 3 ms 이하. 연산량은 작은 네트워크 기준 화소당 약 18,740 FLOP(곱셈-덧셈 정의는 원문 식), 전체 50,000 FLOP/화소 미만. 저자 서술로 TensorRT 등 최적화 전 수치.
- 우리 파이프라인과의 관계: resolve 하나가 31~41 µs인 우리에게 화소당 수만 FLOP는 맞지 않는다. 실시간 µs 수준에 쓸 수 없다. 얻을 것은 "jitter 위상별로 다른 가중치/규칙을 쓰면 위상 차이가 만드는 오거부를 줄인다"는 관찰 정도이며, 우리 T2x는 이미 위상이 2개뿐이라 같은 위상끼리 비교하는 구조와 일치한다.
- 이미 시험했는지: 아니오.
- 이전 조사: 있음(brief 목록, 본문은 이번에 읽음)

### T4-12 Zeng 외, "Temporally Reliable Motion Vectors for Real-time Ray Tracing", CGF (Eurographics) 2021
- 서지: Zheng Zeng, Shiqiu Liu, Jinglei Yang, Lu Wang, Ling-Qi Yan / Temporally Reliable Motion Vectors for Real-time Ray Tracing / Computer Graphics Forum 40(2), pp. 79-90 / DOI 10.1111/cgf.142616 / https://sites.cs.ucsb.edu/~lingqi/publications/paper_trmv.pdf
- 종류: 논문
- 확인 범위: 3~4절 occlusion 부분, 성능 절, 결론. 그림과 그림자·글로시 반사 절은 훑기만.
- 핵심: 가림 해제로 새로 드러난 화소는 일반 motion vector가 가림 물체 위에 떨어져 history를 못 쓰거나(SVGF는 거부해서 과도하게 흐려짐), 쓰면 잔상이 생긴다. 이 논문은 가림 물체의 움직임을 한 번 더 따라가는 "dual motion vector"(역투영 다음 순투영)로 이전 프레임에서 색이 비슷한 위치를 찾는다. 단 색을 그대로 복사하면 반복 무늬가 생겨서 입사 radiance를 저장하는 방법을 쓴다. clamp(Salvi 방식)는 가림 물체 색이 배경과 전혀 달라서 이 경우 잔상을 못 막는다고 보인다.
- 비용 정보: NVIDIA TITAN RTX, 1920×1080, 500프레임 평균. 새 motion vector로 바꾼 비용은 0.23 ms 이하(원문: "always less than 0.23 ms"). 노이즈 제거 전체는 SVGF와 비슷한 약 3.11 ms/프레임(효과별), 간접광 radiance 저장은 색 재사용 대비 약 1.5 ms 증가. 래스터 TAA에 그대로 대응하는 수치는 아님.
- 우리 파이프라인과의 관계: 레이트레이싱 노이즈 제거용이고 rasterized SMAA에는 직접 못 쓴다. 가림 해제(c)에서 일반 clamp가 약하다는 정량 근거와 "가림 물체의 이동량으로 올바른 history 위치를 예측"하는 발상 정도만 의미가 있다. 우리 rigid object velocity가 비슷한 방향(가림 물체의 이동 보정)이다.
- 이미 시험했는지: 아니오(강체 object velocity는 다른 접근).
- 이전 조사: 있음(brief 목록, 본문 일부는 이번에 읽음)

### T4-13 AMD FidelityFX Super Resolution 2 (FSR2) 공개 소스와 매뉴얼의 history 거부 부분
- 서지: AMD GPUOpen / FidelityFX Super Resolution 2 / 소스 https://github.com/GPUOpen-Effects/FidelityFX-FSR2 (src/ffx-fsr2-api/shaders/ffx_fsr2_depth_clip.h, ffx_fsr2_accumulate.h, ffx_fsr2_lock.h), 매뉴얼 https://gpuopen.com/manuals/fsr_sdk/techniques/super-resolution-temporal/ (v2.3.4)
- 종류: 소스 + 문서
- 확인 범위: depth_clip.h, lock.h 전체, accumulate.h 상당 부분(거부 관련 함수), 매뉴얼의 reactive/T&C mask와 성능표
- 핵심: 거부 신호를 **별도 전처리 패스에서 한 번 만들어 입력 색 텍스처의 alpha에 저장**한다. depth_clip 패스가 현재 화소마다 (1) 이전 프레임 깊이를 재구성한 버퍼와 깊이 차 + 시야 의존 임계로 가림 해제 정도 `fDepthClip`(0~1)을 구해 준비된 YCoCg 입력 색의 알파에 쓰고, (2) 3×3 motion vector 방향 불일치(motion divergence), 이전 프레임 motion vector와의 길이 비(temporal motion divergence), 3×3 깊이 비(depth divergence)를 합쳐 reactive 값을 만든다. 누적 패스는 그 한 번의 읽기로 `fDepthClip`을 얻어 누적 가중을 `(1-depthClip)(1-reactive)`로 줄이고 clipping 상자 크기를 depthClip에 따라 키운다. 추가로 최근 4프레임의 luma를 한 텍셀(4채널)에 저장해 N-1부터 N-4와 비교하는 "luma instability" 거부가 있고, 1화소 두께 선(ridge)을 3×3 이웃 휘도 비로 찾아 그 위치의 history에 "lock"을 건다(lock 수명 있음, 화면 밖으로 가면 해제). reactive mask는 R8, 렌더 해상도이며 값이 크면 history 영향을 줄이고, T&C mask는 lock과 색 clamp에만 영향을 준다.
- 비용 정보: 소스에 ms 없음. 매뉴얼 성능표(DX12, 3840×2160, 업스케일 포함 전체): Quality 0.7 ms (RX 7900 XTX), 5.4 ms (RX 590). 거부 단계만 따로 분리한 수치는 원문에 없음. 구조상 depth_clip 패스는 화면 전체 compute 한 번 + 재구성 깊이 버퍼 + 준비 색 버퍼 쓰기가 추가된다.
- 우리 파이프라인과의 관계: (1) "이미 읽는 입력 색 텍스처의 alpha에 거부 신호를 실어 두면 resolve에서 history 텍스처를 읽기 전에 판정에 쓸 수 있다"는 점이 핵심 질문과 맞닿는다. 우리에서 neighborhood 패스가 읽는 SMAA 입력 색(sRGB 8비트)의 alpha 또는 edge 텍스처의 남는 채널에 현재 프레임이 만드는 신호를 쓸 수 있는지는 확인이 필요하다(알파가 쓰이는지 여부). (2) 별도 compute 패스는 우리 측정으로 빈 패스 약 51 µs라 못 쓰고, 이미 도는 edge 패스나 neighborhood 패스 안에서 만들어야 한다. (3) 얇은 선 lock은 우리 Minecraft 이음매, Bistro 의자 다리의 1화소 선 조각남(④, FR, ERSP 공통)의 문헌 선례이다. 단 lock은 jitter 위상이 많은 업스케일 전제이고 우리는 위상 2개이다.
- 이미 시험했는지: 부분적(얇은 선 누적 사슬 T4, T8 등은 인계 문서 6절에서 탈락, lock 방식 그대로는 아니오. edge 패스에서 마스크 작성 N은 탈락(UAV 쓰기 +23~29 µs)).
- 이전 조사: 없음

### T4-14 Schied, Peters, Dachsbacher, "Gradient Estimation for Real-Time Adaptive Temporal Filtering" (A-SVGF), HPG 2018 / PACMCGIT
- 서지: Christoph Schied, Christoph Peters, Carsten Dachsbacher / Gradient Estimation for Real-Time Adaptive Temporal Filtering / Proc. ACM Comput. Graph. Interact. Tech. 1(2), Article 24, 2018 (HPG 2018) / DOI 10.1145/3233301 / https://cg.ivd.kit.edu/publications/2018/adaptive_temporal_filtering/adaptive_temporal_filtering.pdf
- 종류: 논문
- 확인 범위: 서론, 3절(temporal gradient 정의, gradient 샘플 구성), 5.3절 성능, 5.4 한계. 4절 응용(그림자, RAE)은 훑기만.
- 핵심: history를 쓸지 판단하는 신호(temporal gradient)를 얻으려면 "같은 표면 위치"의 이전과 현재 음영을 비교해야 하는데, 현재 프레임 샘플은 매 프레임 위치와 난수가 달라 직접 비교가 안 된다. 그래서 3×3 화소마다 이전 프레임의 표면 샘플 1개를 현재로 순투영(forward projection)하고 같은 난수로 현재 프레임에서 다시 음영해(예산 일부를 gradient에 전용) 양쪽을 비교하며, 이 희소한 gradient를 à-trous 필터로 조밀화해 누적 계수 α를 정한다. 현재 깊이로 가려진 순투영 샘플은 버린다. Salvi 계열의 clamp와 달리 "같은 위치 비교" 방식이라 조명/그림자 변화도 잡는다.
- 비용 정보: NVIDIA Titan Xp, 1920×1080, 60 Hz Dungeon 장면에서 temporal filter 전체가 항상 2 ms 미만이고, gradient 샘플링과 재구성 전체 파이프라인이 1 ms 미만. 서문에서 "1080p에서 2 ms". 구현은 비주얼리티 버퍼와 GPU atomic을 요구한다.
- 우리 파이프라인과의 관계: 이 논문이 보이는 구조는 "거부 판정을 화소 전체가 아닌 3×3 층당 1표본의 희소 샘플로 하고 이웃 화소로 번지게 한다"는 것이다. 우리 같은 위상 비교(N vs N-2)는 이미 같은 위치 비교이고, 이를 3×3 층당 1화소에서만 하고 나머지는 필터로 채우는 것은 가능한 방향이나, 필터 패스가 추가되면 우리 구조에서 비싸다(빈 패스 약 51 µs). 그러므로 이 논문의 직접 적용 가능성은 낮고 "희소 판정"이라는 발상만 참고.
- 이미 시험했는지: 아니오.
- 이전 조사: 있음(brief 목록의 A-SVGF, 본문은 이번에 읽음)

### T4-15 Nehab 외, "Accelerating Real-Time Shading with Reverse Reprojection Caching", Graphics Hardware 2007
- 서지: Diego Nehab, Pedro V. Sander, Jason Lawrence, Natalya Tatarchuk, John R. Isidoro / Accelerating Real-Time Shading with Reverse Reprojection Caching / Graphics Hardware 2007 (EGGH07), pp. 25-36 / DOI 10.2312/EGGH/EGGH07/025-036 / https://gfx.cs.princeton.edu/pubs/Nehab_2007_ARS/NehEtAl07.pdf
- 종류: 논문
- 확인 범위: 3절(역재투영, cache miss 검출, 오버헤드), 5절 일부, 한계. 응용 절은 훑기만.
- 핵심: 현재 프레임의 화소를 이전 프레임으로 역재투영해 그 위치의 깊이를 이전 깊이 버퍼에서 읽고(쌍선형 보간), 재투영한 깊이와 허용 오차 ε 안이면 hit, 아니면 miss(가림 해제)로 보고 해당 값을 버린다. ε은 가장 작은 Z-버퍼 증분. 쌍선형 보간 깊이를 쓰면 깊이 불연속에서는 값이 맞지 않아 자동으로 miss가 되어 거짓 hit이 줄어든다. TAA의 깊이 기반 가림 해제 검사의 원형이다.
- 비용 정보: 원문 서술: 화소당 나눗셈 1회와 텍스처 읽기 2회(캐시 깊이와 payload). 캐시 하나당 뷰포트 크기의 깊이+색 버퍼 한 쌍 추가. 여러 값을 저장할 때는 "쓰이지 않는 alpha 채널 하나로 충분할 수 있다"고 서술. 프레임 수치는 응용별이라 TAA용 µs는 원문에 없음.
- 우리 파이프라인과의 관계: 가림 해제(c) 검출의 기원. 비용 구조("history 읽기와 같은 위치에 이전 깊이 읽기 1회 추가")를 문헌 표준으로 보여 주며, 우리는 이미 읽는 현재 깊이와 이전 깊이를 비교하는 변형이 가능한지가 쟁점이다. 우리 DepthEarly 계열은 멈춘 직후용이었다.
- 이미 시험했는지: 부분적(DepthEarly/depth ping-pong, 인계 문서 6절 "멈춘 직후 비용 줄이기"). 이동 중 일반 가림 해제 검사는 아니오.
- 이전 조사: 없음

### T4-16 Intel XeSS-SR Developer Guide 2.0 (공개 문서): responsive pixel mask와 history 거부
- 서지: Intel / Intel XeSS Super Resolution (XeSS-SR) Developer Guide 2.0 / https://github.com/intel/xess (doc/xess_sr_developer_guide_english.md)
- 종류: 문서
- 확인 범위: 서론의 TAA 휴리스틱 서술, Responsive Pixel Mask 절, 기본 요구사항 일부
- 핵심: 이전 프레임 history를 motion vector로 맞춰도 가시성, 음영, motion vector 오차 때문에 현재 화소와 어긋나 잔상이 생기며, neighborhood clamp 같은 휴리스틱은 자주 실패한다는 설명. 따로 motion vector가 없는 물체(입자 등)는 [0,1] 값의 responsive pixel mask(R 채널 읽기 가능 텍스처, 입력 해상도, jitter 없음)로 history 영향을 직접 지정한다. 1.0은 history 완전 무시이고 내부에서 기본 0.8로 제한한다(완전히 무시하면 aliasing과 깜빡임이 늘어서). 장면이 갑자기 바뀌면 resetHistory로 history를 버린다.
- 비용 정보: 원문에 없음(마스크 비용 서술 없음).
- 우리 파이프라인과의 관계: 값이 1.0이어도 history를 완전히 버리지 않는 상한 0.8은 UE4(Karis)의 "feedback > 0 필요"와 같은 경험으로, 우리 같은 위상 거부가 history를 100% 버리는지 일부 남기는지 설계할 때 참고. 마스크는 외부 입력이라 우리 SMAA 파이프라인에는 해당 없음.
- 이미 시험했는지: 아니오.
- 이전 조사: 없음

### T4-17 SMAA 공개 소스 SMAA.hlsl (iryoku/smaa): T2x의 velocity 가중 history 거부
- 서지: Jorge Jimenez, Jose I. Echevarria, Tiago Sousa, Diego Gutierrez / SMAA: Enhanced Subpixel Morphological Antialiasing (CGF 2012) 참조 구현 / https://github.com/iryoku/smaa/blob/master/SMAA.hlsl (SMAANeighborhoodBlendingPS, SMAAResolvePS, SMAA_REPROJECTION)
- 종류: 소스
- 확인 범위: SMAA.hlsl의 SMAA_REPROJECTION 관련 전체(neighborhood blending의 alpha 기록, resolve 가중)
- 핵심: neighborhood blending 패스가 AA 결과 색의 alpha에 `sqrt(5 * length(velocity))`를 써 둔다(가장자리 화소는 혼합 가중으로 보간한 velocity). resolve 패스는 현재 색과 재투영한 이전 색을 읽고, 두 색의 **alpha 차이** `delta = |a_cur² - a_prev²| / 5`로 이전 화소의 가중을 `0.5 * saturate(1 - sqrt(delta) * 30)`(SMAA_REPROJECTION_WEIGHT_SCALE 기본값 30)으로 줄인다. 즉 두 프레임의 velocity 크기가 다르면 다른 물체로 보고 temporal supersampling을 끈다. 소스 주석도 이를 "velocity 가중이 부분 샘플의 velocity가 다르면 temporal supersampling을 제거"한다고 설명.
- 비용 정보: 원문에 없음. 구조상 거부 신호가 **같은 색 텍스처 읽기(현재와 이전)의 alpha에 실려 있어서 추가 읽기가 없다.** 대가는 velocity 버퍼를 neighborhood 패스에서 읽는 것(현재 화소 1회 또는 가장자리면 2회)과 resolve에서 velocity 1회.
- 우리 파이프라인과의 관계: ④가 이미 쓰는 거부 신호의 정의. 크기(length)만 비교하고 방향은 안 보며 camera velocity만 있으면 물체 이동(a)(b) 잔상을 못 잡는다는 한계가 우리 ERSP/ERSP-OV 도입 이유다. 이 방식의 핵심 아이디어("신호를 alpha에 실어 같은 fetch로 읽는다")는 우리가 새 신호(예: 같은 위상 비교용 luma 또는 물체 velocity)를 alpha에 실어 history 읽기에서 함께 얻는 설계의 문헌/원본 근거다. 단 alpha는 이미 velocity용이라 8비트에서 용도 충돌이 있다.
- 이미 시험했는지: 예(④ 자체, velocity alpha 인계 문서 4절 "velocity alpha 계산 제거").
- 이전 조사: 있음(brief 목록의 SMAA CGF 2012, 소스는 이번에 읽음)

### T4-18 Malan, "Real-Time Global Illumination and Reflections in Dust 514", SIGGRAPH 2012 Advances (임시 업스케일 부분)
- 서지: Hugh Malan (CCP) / Real-Time Global Illumination and Reflections in Dust 514 / SIGGRAPH 2012 Advances in Real-Time Rendering in Games / https://advances.realtimerendering.com/s2012/CCP/Malan-Dust_514_GI_reflections(Siggraph2012).pptx
- 종류: 발표
- 확인 범위: 발표자 노트 전체(pptx 텍스트 추출). GI/반사 부분은 읽지 않고, "720p→1080p 시간 누적 업스케일"과 정적/변화 판정 부분(노트 26~42)을 읽음.
- 핵심: neighborhood clamp 계열의 원형. 화소가 "정적인지 변하는지"를 속도 버퍼 없이 **색**으로 판정한다. 해당 화소의 누적 색이 현재 저해상도 프레임 이웃 색의 범위(bounding box) 안이거나 매우 가까우면 정적으로 보고 누적하고, 아니면 누적을 버리고 현재 프레임만 쓴다. 색 분산, 휘도 분산, 휘도 범위 등과 비교했을 때 "색 범위(extent)"가 고대비 가장자리 근처에서 판정이 안정적이어서 가장 좋았다고 한다. 변화 판정이 난 화소에서도 색 범위가 작으면(평탄한 색) 이전 프레임 기여를 작게, 범위가 크면 크게 해서 평탄 영역 잔상을 막는다. 누적 가중 `1/(k+1)`는 history 색의 **alpha 채널에 저장**했다고 설명(상태를 같은 텍스처의 alpha에 둠). 1화소 폭 선이 jitter 때문에 프레임마다 위치가 바뀌어 "급변"으로 판정되는 문제를 지적하고, 이웃을 더 읽거나 이전 프레임을 더 읽는 것은 PS3에서 감당할 수 없다고 한다(5개 쌍선형 읽기가 한계).
- 비용 정보: PlayStation 3, 1280×720 → 1920×1080. 업스케일(누적 포함) 패스 3 ms, 대체한 FXAA 1.4 ms를 빼면 순증 1.6 ms. 삼중 버퍼를 2개로 줄여 RSX 메모리 9.2 MB 추가. 판정 항목별 비용은 원문에 없음.
- 우리 파이프라인과의 관계: (1) 판정이 "현재 프레임 이웃과 history 색 비교" 한 번뿐이라 history 읽기가 필수라는 구조를 확인해 준다(핵심 질문의 반대 사례). (2) 누적 상태를 alpha에 두는 방식은 별도 읽기 없이 history 읽기와 함께 얻는 상태 저장의 사례. (3) 1화소 선이 jitter 때문에 변화로 오판되는 현상은 우리 1화소 선 조각남 문제와 같은 원인이다(정지·이동 모두).
- 이미 시험했는지: 아니오(색 범위 판정은 ERD, ERD5가 비슷, 인계 문서 6절 "이웃 색 범위 검사(ERD, ERD5) 탈락").
- 이전 조사: 없음

### T4-19 Sousa 외, "Filtering Approaches for Real-Time Anti-Aliasing" (SIGGRAPH 2011 코스 노트) 중 14장 CryENGINE 3 temporal AA
- 서지: Jorge Jimenez 외 코스 저자들 / Filtering Approaches for Real-Time Anti-Aliasing (SIGGRAPH 2011 course notes), 14장 "Anti-Aliasing Methods in CryENGINE 3.0", Tiago Sousa (Crytek) / https://www.iryoku.com/aacourse/downloads/Filtering-Approaches-for-Real-Time-Anti-Aliasing.pdf
- 종류: 발표(코스 노트의 요약)
- 확인 범위: 14장 요약 부분만(약 1쪽). Sousa의 슬라이드 본문은 열지 못함.
- 핵심: 2x 이상 SSAA 효과를 위해 프레임마다 서브픽셀 jitter를 바꿔 이전 프레임들을 보관하고, 톤매핑 후 velocity로 이전 서브샘플을 가져와 **깊이, velocity, 색**에 따라 선택적으로 섞는다고 한 줄로 서술한다. 2x 버전은 Quincunx 패턴을 사용. 조건별 구체 식은 이 요약에 없다.
- 비용 정보: PS3/Xbox 360 720p에서 1 ms, PC 1080p에서 0.2 ms(원문 서술, GPU 기종 없음).
- 우리 파이프라인과의 관계: SMAA T2x의 velocity 가중(T4-17)과 같은 계열의 시초 설명이다. STAR(T4-07)가 Sousa의 "움직임이 클수록 α를 올림 + 깊이 일관성 검사"를 인용하는 것을 확인했을 뿐이라 이 항목은 보조 근거.
- 이미 시험했는지: 부분적(④가 velocity 가중 사용).
- 이전 조사: 없음

### T4-20 Marrs 외, "Adaptive Temporal Antialiasing", HPG 2018
- 서지: Adam Marrs, Josef Spjut, Holger Gruen, Rahul Sathe, Morgan McGuire / Adaptive Temporal Antialiasing / High-Performance Graphics 2018 (HPG '18) / https://research.nvidia.com/sites/default/files/pubs/2018-08_Adaptive-Temporal-Antialiasing/adaptive-temporal-antialiasing-preprint.pdf
- 종류: 논문
- 확인 범위: 2~5절 본문(TAA 실패 분류, 분할 마스크 구성, 비용)
- 핵심: TAA 실패를 clamp/clip 휴리스틱으로 덮는 대신, **TAA 패스 안에서** 실패 위치를 보수적으로 분류한 마스크(FXAA 화소 / TAA 화소 / 레이트레이싱 화소)를 만들고 실패 화소만 대체 방법으로 처리한다. 분류는 순서가 있는 검사의 조기 종료 구조다: (1) motion vector로 이전 프레임에 가려져 있었는지(가림 해제)를 보고 맞으면 즉시 종료, (2) 이전 프레임 분류 이력이 최근에 레이트레이싱을 받았으면 계속 받도록(깜빡임 방지) 종료, (3) 현재와 이전 프레임 작은 이웃의 휘도 시간 변화, (4) 3×3 깊이 Sobel 기울기. (3)과 (4)는 같은 비중. 분류 결과는 16비트 정수 두 개(방법, 분류 이력)를 32비트로 묶어 저장한다. 가림 해제 화소는 history가 없으므로 FXAA로 처리한다.
- 비용 정보: NVIDIA Titan V, 1920×1080, 그림 1 장면에서 ATAA 전체(표준 TAA 결과 + 분할 마스크 + 적응 레이트레이싱, 그림자 광선 포함) 8× 18.4 ms, 4× 9.3 ms, 2× 4.6 ms(레이트레이싱 지배). FXAA 패스는 전체가 새 프레임일 때 최대 0.75 ms이고 일반 카메라 이동에서는 화소 5% 미만. 분할 마스크 생성 자체의 ms는 원문에 없음.
- 우리 파이프라인과의 관계: (1) 마스크를 별도 패스가 아니라 기존 TAA 패스의 부산물로 만들고 (2) "이전 프레임의 판정을 이력으로 저장해 다음 프레임 판정에 쓰는" 구조는 핵심 질문의 선택지(이전 프레임 판정 저장)에 해당한다. (3) 가림 해제 검사를 가장 앞에 두고 조기 종료하는 순서는 읽기 수를 줄이는 구현 선례. (4) 이전 판정 저장은 저장 텍스처와 읽기 1회가 추가되고 이동/정지 모두에서 쓰인다. 우리 경우에는 neighborhood 패스가 결과를 R8 같은 작은 타깃에 쓰는 것이 UAV 쓰기(+23~29 µs)보다 비싼지 확인이 필요하다.
- 이미 시험했는지: 부분적(경계 마스크 N 시험은 edge 패스에 UAV로 써서 탈락, 이전 프레임 판정 저장 자체는 아니오).
- 이전 조사: 있음(brief 목록, 일부만 읽었음, 이번에 2~5절 본문을 읽음)

## 이 주제의 후보 아이디어

공통 전제: 우리 측정에서 화면 전체 texel 읽기 하나가 약 2.5 µs이고 읽는 포맷(R8이든 RGBA8이든)이 달라도 읽기 횟수가 비용을 정한다고 보고 µs를 추정했다. 아래 µs는 모두 추정이고 우리 구현의 현재 읽기 횟수(같은 위상 비교와 ERSP-OV가 실제로 몇 번 읽는지)를 코드에서 확인하기 전에는 확정할 수 없다.

문헌 전체에서 확인한 사실 하나: **jitter를 켠 채 supersampling resolve를 화소 일부에서 건너뛰는 사례는 이번 출처에서 찾지 못했다.** Filmic SMAA(T4-08)는 T2x resolve를 모든 화소에서 하고, 건너뛰는 것은 그 뒤의 지수 history 필터(temporal edges queue)다. Malan(T4-18)과 INSIDE(T4-10)도 화소마다 history를 읽어 판정한다. history 읽기 없이 거부 신호를 얻는 방법은 아래 1~4처럼 "신호를 이미 하는 읽기에 실어 두는" 형태만 있었다.

1. **같은 위상 비교의 읽기 수를 luma 1채널 저장으로 줄이기** (바뀌는 요소: 추가 neighborhood 작업, 정지 구간 중심)
   - 방향/근거: Filmic SMAA는 프레임마다 luma를 따로 저장하고 Gather로 2×2 블록을 읽어 비교 읽기를 18개에서 2개로 줄였다(T4-08). 근거 출처 T4-03, T4-04(N vs N-2). 정지 구간에서 ERSP가 ERDB보다 +2.9~5.2 µs인 몫(같은 위상 검사)이 읽기 1~2개에 해당한다면 그중 일부를 줄일 수 있다. 추정: 읽기 1개 감소 시 약 2.5 µs, 그러나 luma를 쓸 render target 하나가 추가되면 쓰기 비용이 상쇄할 수 있다(우리 FR은 이미 RT 2개).
   - ④ 품질 위험: 규칙이 색 비교에서 luma 비교로 바뀌면 색차만 다른 잔상을 놓친다. 1.5/255 임계가 luma에서 같은 의미인지 확인 필요.
   - 시험 방법: 코드에서 같은 위상 비교의 현재 읽기 횟수 확인 → luma R8 MRT 추가 변형을 만들어 정지 구간 ERSP−ERDB 차이만 비교, 출력은 ERSP와 바이트 비교.
   - 6절과 같은가: 6절 Gather(G)는 raw edge 읽기 변형이라 대상이 다르다.

2. **거부 신호를 이미 읽는 history fetch의 alpha에 싣기** (바뀌는 요소: 물체 velocity 읽기, 이동 구간)
   - 방향/근거: SMAA 원본이 velocity를 AA 결과 색의 alpha에 써서 이전 색 읽기 하나로 속도 차이를 얻는다(T4-17). FSR2는 depth clip을 준비된 입력 색의 alpha에 써서 누적 패스가 한 번의 읽기로 얻는다(T4-13). Malan은 누적 가중을 history alpha에 저장(T4-18). 우리 ERSP-OV의 물체 velocity가 별도 읽기로 +3.2~3.5 µs(물체 이동 시)를 쓰고 있다면, 이를 camera velocity와 같은 타깃의 다른 채널이나 기존 velocity alpha 인코딩에 합쳐 읽기 하나를 줄일 가능성. 추정 최대 −2.5 µs(읽기 1개). 물체가 없으면 +0.2 µs 이내라 이득이 없다.
   - 위험: SMAA 8비트 alpha는 이미 velocity 크기(sqrt(5·length))용이라 비트가 부족할 수 있다. 인계 문서 4절에 velocity alpha 계산을 없애면 −6.6~−7.9 µs라는 항목이 있으므로, alpha를 다른 신호로 바꾸는 설계는 그 항목과 충돌한다(ERSP 계열은 velocity alpha를 비중에 쓴다).
   - 시험 방법: ERSP-OV 구현에서 물체 velocity 읽기를 확인하고 packing 변형을 따로 브랜치로 시험.

3. **이전 프레임의 판정 결과를 작은 타깃(R8)에 저장해 이전 raw edge 읽기를 대체** (바뀌는 요소: 경계 선택 비용, 정지 구간 중심)
   - 방향/근거: Marrs의 분류 이력(이전 프레임 판정을 32비트에 저장하고 다음 프레임 판정에 사용, T4-20), Filmic SMAA의 temporal edges 큐(T4-08), Karis의 history가 clamp 근처일 때 blend 감소(history 쪽 상태 이용, T4-01). 인계 문서 5절의 ERSP 경계 선택은 현재와 이전 raw edge를 3곳씩 읽는다고 한다. 판정 결과 1비트를 neighborhood 패스의 추가 render target(MRT)으로 쓰고 다음 프레임에 1회 읽으면 이전 raw edge 3곳 읽기가 1곳으로 줄어, 추정 약 −5 µs(읽기 2개 감소) − 추가 RT 쓰기 비용(불명)이다.
   - 6절 N(edge 패스에 UAV로 마스크 쓰기, +23~29 µs 탈락)과의 차이: 쓰는 패스(neighborhood)와 방법(MRT, UAV 아님)이 다르다. 그러나 FR이 이미 RT 2개를 쓰는 패스에 3번째를 더할 때의 비용은 측정된 적이 없다.
   - 위험: 이동 중에는 이전 화소 위치와 맞지 않아 판정이 틀린다 → 정지 구간 전용. 이전 프레임 판정이 jitter 위상 때문에 번갈아 바뀔 수 있다(같은 위상끼리만 사용하도록 2프레임 전 판정을 쓰면 저장 타깃이 2개 필요).
   - 시험 방법: 정지 구간 ERSP 38.8 µs 중 경계 선택 몫을 stage 타이머로 분해한 뒤 읽기 수 기준으로 변형 시험.

4. **가림 해제 검사를 깊이를 이미 읽는 velocity 패스에서 하고 결과를 velocity 타깃의 남는 채널에 기록** (바뀌는 요소: velocity, 품질 위주)
   - 방향/근거: Nehab(T4-15), Filmic SMAA의 깊이 검사(T4-08), FSR2 depth clip(T4-13, 앞 프레임 깊이 재구성 버퍼가 필요). 이동 구간 가림 해제 잔상(c)을 막지만 읽기를 늘리는 쪽(이전 깊이 1회, 추정 +2.5 µs)이라 **시간 감소 아이디어가 아니다.** ④보다 품질이 좋아지는 방향이므로 목표(④ 품질에서 시간 감소)와 맞지 않는다. 참고로만 둔다.

5. **속도에 맞춘 jitter 크기 조절** (바뀌는 요소: resolve 필요 화소 수, 이동 구간)
   - 방향/근거: CoD(T4-05)는 vertex shader에서 화소 velocity에 따라 jitter 크기를 0.5+0.5cos(π·v/거리)로 줄여 약 0.5 px 속도에서 jitter를 없앴다. 화소 velocity가 vertex 단위로 결정되면 jitter가 0인 화소는 history 읽기 없이 resolve를 건너뛸 수 있다는 판정이 가능하다. 이것이 핵심 질문(현재 프레임 정보로 resolve 불필요 판정)에 가장 가깝지만, 해당하는 화소는 그 속도 구간에 든 일부이고 출력이 ④와 달라진다.
   - 위험: 선택 경로(SEL)가 이동 중 jitter를 없애서 마우스를 조금씩 움직이면 번쩍이는 문제(인계 문서 3절)와 같은 계열 위험. A-SEL은 Minecraft 이동에서 ④보다 느렸다(+14.8 µs). 6절 22번과 SEL의 연장선이므로 우선순위 낮음.

6. **희소 판정 후 quad 단위 전파** (바뀌는 요소: 정지 구간 판정 읽기)
   - 방향/근거: A-SVGF(T4-14)는 3×3 화소 층마다 1표본으로 gradient를 구하고 번지게 한다. pixel shader에서는 2×2 quad 안에서 한 화소가 비교하고 나머지가 quad 통신(ddx/ddy)으로 받는 형태가 가능하다. 근거가 A-SVGF의 발상뿐이고 우리 같은 위상 비교는 이미 화소 단위라 추정 효과는 불확실하다(읽기 수를 1/4로 줄이는 대신 얇은 선 판정이 흐려져 우리가 겪는 1화소 선 문제가 악화될 가능성).
   - 시험 방법: 시험 전 1번의 읽기 수 확인 결과에 따라 결정.

6절과 같아서 쓰지 않은 것: 검사 순서만 바꾸는 방법(Marrs의 조기 종료 순서, 6절 "검사 순서(O)"), 이웃 색 범위 검사(Malan, Karis clamp와 같은 계열, 6절 ERD/ERD5), 누적 history를 이용한 거부(INSIDE/Karis 지수 history, 6절 AC/AVR/AVL).
품질 방어 규칙으로만 참고: history를 100% 버리지 않고 일부 남기는 상한(UE4, XeSS 0.8), history 근처 clamp 시 blend 감소(Karis), 시간 대비 임계 이하는 필터 생략(Filmic SMAA)은 시간 감소가 아니라 깜빡임 대책이다.

## 확인 못 한 출처

열어 보려 했으나 본문을 못 읽은 것:
- Pedersen, "Temporal Reprojection Anti-Aliasing in INSIDE", GDC 2016 슬라이드 PDF: gdcvault.com 페이지는 열렸으나(설명문만) PDF 링크는 HTTP 403(twvideo01.ubm-us.net 및 S3 미러). 같은 구현의 공개 소스는 읽었다(T4-10).
- Sousa, "Anti-Aliasing Methods in CryENGINE 3" 슬라이드: 코스 노트의 요약만 읽었다(T4-19). SlideShare 사본은 열지 않았다.

열지 않은 것(검색 결과에서 존재만 확인):
- Wihlidal, "4K Checkerboard in Battlefield 1 and Mass Effect Andromeda", GDC 2017 (Frostbite): 검색 결과에 SlideShare/PDF 위치가 있었으나 열지 않았다.
- Schied 외, SVGF, HPG 2017: 열지 않았다. A-SVGF(T4-14)에서 인용 관계만 확인.
- Unreal Engine의 TemporalAA 셰이더 소스(TemporalAA.usf)와 UE 문서: UE 소스는 라이선스가 필요한 저장소라 열지 않았다. Karis의 슬라이드(T4-01)로 대신했다.
- Lottes, TSSAA 블로그 글(2011): 원본 링크가 사라졌다고 CoD 발표(T4-05)가 적고 있어 열지 않았다.
- NVIDIA DLSS 프로그래밍 가이드의 reactive mask 절: 시도하지 않았다.
- Yang 외, "Amortized Supersampling" (SIGGRAPH Asia 2009), Salvi 2017 "Deep learning: the future of real-time rendering": STAR(T4-07)에서 인용된 것만 확인했고 열지 않았다.
- Cech 2023 TU Wien TAA 보고서: 검색 결과에서만 확인, 열지 않았다.
