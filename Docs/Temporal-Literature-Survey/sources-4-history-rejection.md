# 주제 4: history 거부와 잔상

범위: temporal history를 언제 버리거나 줄이는지(neighborhood clamp/clip, 같은 위상·깊이·object ID·velocity 검사, reactive mask, 신경망 보정, 레이트레이싱 재투영 검증)와 각 검사의 비용 및 막는 잔상 종류.

비고: 비용은 "history 검사 자체에 드는 추가 texture 읽기, 추가 패스, 메모리"를 중심으로 적는다. 잔상 종류는 (a) 카메라 정지 + 물체 이동, (b) 카메라 + 물체 이동, (c) 가림 해제(disocclusion)로 구분한다.

### T4-01 Karis, "High Quality Temporal Supersampling", SIGGRAPH 2014 Advances in Real-Time Rendering
- 서지: Brian Karis (Epic Games) / High Quality Temporal Supersampling / SIGGRAPH 2014 Advances in Real-Time Rendering in Games / https://de45xmedrsdbp.cloudfront.net/Resources/files/TemporalAA_small-59732822.pdf (advances.realtimerendering.com/s2014 에 pptx로 올라와 있음, 이번에는 위 PDF 사용)
- 종류: 발표
- 확인 범위: 슬라이드 전체(PDF 55쪽, pdftotext로 본문 추출)
- 핵심: 현재 프레임 3×3 이웃의 min/max(두 가지 이웃 범위를 평균해 둥글게 만든 모양)를 YCoCg 상자로 잡고, history를 clamp하지 않고 상자에 선분으로 clip한다(clamp는 색이 상자 모서리에 몰림). 속도 가중이나 깊이 비교는 "샘플마다 깊이가 다르고 음영이 바뀌어서" 신뢰하기 어렵다고 보고 neighborhood clamp를 주된 거부 수단으로 쓴다. 반투명 물체는 "Responsive AA" 재질 플래그로 stencil을 쓰고 TAA 패스가 stencil을 읽어 feedback을 최소로 한다. 깜빡임 방지로는 history가 clamp 경계 근처일 때 blend factor를 낮춘다(별도 저장 없음, 이전 시도는 alpha에 clamp 이력을 저장했으나 반응성 문제로 폐기).
- 비용 정보: 원문에 없음(ms 수치 없음). 구조상 clamp는 현재 프레임 이웃 8~9개 읽기(3×3)이고 history 읽기 1회가 따로 든다. 이웃 읽기는 이미 하는 읽기라서 추가 비용이 작다고만 서술. Responsive AA는 stencil 테스트 1회.
- 우리 파이프라인과의 관계: resolve 비용 중 이웃 min/max 계산이 history 읽기와 함께 한 패스에 들어 있다. "history를 clamp 범위 근처에서 blend 낮춤"과 "alpha에 clamp 이력 저장"은 history 읽기 한 번으로 거부 신호를 얻는 선례다(이동/정지 모두). 단 SMAA T2x는 clamp 없이 같은 위상 비교로 가므로 직접 대체는 아니다.
- 이미 시험했는지: 아니오(우리 ERSP 계열은 clamp를 쓰지 않음).
- 이전 조사: 없음(brief의 이전 조사 목록에 없음)

### T4-02 Salvi, "An Excursion in Temporal Supersampling", GDC 2016 (NVIDIA)
- 서지: Marco Salvi (NVIDIA) / An Excursion in Temporal Supersampling / GDC 2016 Developer Tools & Techniques / https://developer.download.nvidia.com/gameworks/events/GDC2016/msalvi_temporal_supersampling.pdf
- 종류: 발표
- 확인 범위: 슬라이드 전체(56쪽, 발표자 노트 본문 추출)
- 핵심: 지난 프레임 resolve 색은 현재 프레임 샘플의 볼록 껍질 안에 있어야 일관적이라고 보고, 밖이면 segment를 껍질(실제로는 AABB)에 clip한다. AABB가 너무 느슨해 잔상이 생기는 경우를 줄이려고 현재 이웃 색의 평균 μ와 표준편차 σ로 상자를 만든다(variance clipping, γ=1 권장, 큰 γ는 안정성↑ 잔상↑). 원래 min/max 상자와 교차시켜 더 커지지 않게 한다. 1차·2차 moment를 blur 패스로 미리 필터링하면 큰 창(7×7)에서도 싸게 할 수 있다고 제안한다. variance가 줄면 history가 매번 현재색으로 리셋되어 정지 중에도 깜빡임이 생긴다고 경고한다(얇은 선이 jitter 때문에 샘플에서 빠질 때).
- 비용 정보: 원문에 없음(ms 수치 없음). 추가 비용은 3×3 이웃 읽기에서 첫 두 moment를 구하는 ALU뿐이고 history 읽기 1회는 기존과 같다고 서술.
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
- 핵심: Killzone 방식의 확장으로, 실제 슈퍼샘플링에는 서로 다른 두 프레임만 쓴다. "Motion Flow 제약"이 가림 해제의 정확성을, "Color Flow 제약"이 색 신선도와 정지 시 jitter 없음을 보장한다고 설명한다(지수 history는 누적 가중 때문에 유한 길이 패턴에서 수렴하지 못해 고대비 세부가 번갈아 나타났다 사라지는 fizzing이 생긴다는 점이 이유). 유사도 판정에는 SAD 같은 이웃 유사도를 쓰고, GCN의 msad4 하드웨어 명령을 활용할 수 있다고 적는다. 또 history 샘플이 이웃 평균에 가까우면 새 정보가 없고, 멀면 새 정보이거나 변동일 수 있다는 "주파수 기반 수용 기준"으로 국소 min/max를 지수 가중의 부드러운 경계로 쓴다.
- 비용 정보: 원문에 없음(이 부분에 ms 수치 없음).
- 우리 파이프라인과의 관계: 이웃 SAD 같은 이웃 단위 비교로 N과 N-2를 비교하는 것은 Killzone 방식의 연장이다. 정지 중 지수 history의 fizzing 지적은 우리 AC/AVR 누적 history가 정지 중 세부를 오가게 하는 문제와 같은 현상을 설명한다(정지 구간).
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
