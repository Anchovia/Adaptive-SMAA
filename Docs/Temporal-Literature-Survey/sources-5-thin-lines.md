# 주제 5: 얇은 선과 subpixel 구조 보존

범위: TAA와 관련 AA가 1화소 이하 얇은 형상(전선, 울타리, 머리카락, 풀, 돌 이음매)을 이동 중에 어떻게 다루는가. neighborhood clamp가 얇은 선의 history를 지우는 문제, 공간 단계에서 선을 검출해 다음 단계에 넘기는 방식(coverage·weight 저장), 선 보존 비용.

## 출처

### T5-01 Wu 외, "Real-Time Neural Hair G-Buffer Anti-Aliasing", SIGGRAPH Asia 2026 (arXiv 2605.17557)
- 서지: Chenghao Wu, Yuefan Shen, Tao Huang, Kai Yan, Zahra Montazeri, Kui Wu / Real-Time Neural Hair G-Buffer Anti-Aliasing / SIGGRAPH Asia 2026 conference paper, arXiv v1 2026-05-17, v3 2026-08-31 / https://arxiv.org/abs/2605.17557 (HTML 판 https://arxiv.org/html/2605.17557v3)
- 종류: 논문
- 확인 범위: 초록 전체, HTML 본문의 요약본(4.1, 4.2, 6, 7절 내용). 원문 PDF는 크기 제한(10 MB 초과)으로 직접 못 읽음. 수식, 그림은 못 봄.
- 핵심: 이전 조사에서 인용된 논문이며 존재함을 열어서 확인했다. strand 기반 머리카락 G-buffer를 1 spp 입력에서 복원한다. 색이 아니라 화소당 coverage("fractional hair visibility")와 tangent를 신경망으로 공간 복원한 뒤, 이전 출력을 motion vector로 재투영하고 motion vector 차이 항을 넣은 순환 모듈로 residual을 더한다. support mask logit으로 머리카락 밖 예측을 억제하며, neighborhood clamp 같은 명시적 history 거부 규칙은 신경망 경로에 없다고 한다.
- 비용 정보: 1920×1080에서 공간 모듈 0.6 ms, temporal 누적 0.3 ms, analytic 필터 0.1 ms, 합 1.0 ms(동적 장면, 표 2). 표 1(정지 장면)은 0.8 ms. 비교 TAA 0.1/0.2 ms, DLSS·FSR 0.5~0.8 ms. GPU 이름은 원문에 없고 14,592 코어, 96 GB VRAM으로만 적혀 있다.
- 우리 파이프라인과의 관계: 머리카락 전용이며 신경망이라 ④ 대비 비용이 100배 이상이다. 직접 쓸 수는 없고, "얇은 구조는 색이 아니라 coverage를 별도 채널로 복원해 temporal 단계에 넘긴다"는 구조만 참고된다.
- 이미 시험했는지: 아니오
- 이전 조사: 있음(서지 인용만, 본문은 이번에 처음 읽음)

### T5-02 Karis, "High Quality Temporal Supersampling", SIGGRAPH 2014 Advances in Real-Time Rendering
- 서지: Brian Karis / High Quality Temporal Supersampling / SIGGRAPH 2014 Advances in Real-Time Rendering in Games course (Epic Games) / https://de45xmedrsdbp.cloudfront.net/Resources/files/TemporalAA_small-59732822.pdf
- 종류: 발표
- 확인 범위: 슬라이드 전체(PDF 텍스트 추출)
- 핵심: UE4 TAA의 원전. 입력의 aliasing 대부분이 subpixel 형상에서 오므로 MLAA/FXAA 같은 공간 필터는 subpixel 형상을 모른다고 주장한다. neighborhood clamp(3x3 min/max, YCoCg box, clip)를 쓰면 현재 프레임에서 빠진 subpixel 형상의 history가 clamp되어 사라진다고 하고, 이것이 지터와 결합하면 가로·세로 선이 톱니파처럼 깜빡인다고 설명한다. 대응은 clamp 직후 blend 비율을 낮추는 것(clamp 근처에서 feedback 감소)이며, 한때 clamp 이력을 alpha에 저장했으나 반응성 문제로 접었다. 완전히 풀리지 않았고 "극도로 어렵다"고 적었다.
- 비용 정보: 원문에 없음
- 우리 파이프라인과의 관계: ④·FR·ERSP 이동 중 1화소 선이 끊기는 현상의 원인 설명(이웃 3x3에 선이 없는 프레임에서 history가 버려짐)이다. 우리 resolve는 SMAA T2x 방식이라 clamp 대신 velocity 가중이지만, "선이 한 프레임 빠지면 신호가 충격으로 남는다"는 구조는 같다. 해결책은 history 읽기를 요구해 이동 구간 비용이 늘어난다.
- 이미 시험했는지: 아니오(누적 history 계열 AC/AVR/AVLG/T4~TF는 같은 문제를 history 누적으로 풀었고 6절에서 탈락)
- 이전 조사: 있음(서지만)

### T5-03 Salvi, "An Excursion in Temporal Supersampling", GDC 2016 (NVIDIA)
- 서지: Marco Salvi / An Excursion in Temporal Supersampling / Game Developers Conference 2016, NVIDIA GameWorks 게시본(파일명 msalvi_temporal_supersampling.pdf). 제목 슬라이드는 이미지라 이 PDF의 추출 텍스트에는 제목이 없고, 제목과 연도는 Filmic SMAA 슬라이드의 참고문헌([Salvi2016])과 Currius 외 2022의 참고문헌 항목(Marco Salvi. 2016. An Excursion In Temporal Supersampling. GDC)으로 확인함 / https://developer.download.nvidia.com/gameworks/events/GDC2016/msalvi_temporal_supersampling.pdf
- 종류: 발표
- 확인 범위: 슬라이드 전체(발표자 노트 텍스트 포함, 도식은 못 봄)
- 핵심: variance clipping을 제안한다. 현재 3x3 색의 평균·표준편차로 AABB를 만들고(gamma=1) history를 그 안으로 clip한다. 얇은 선 관련 핵심 서술: 지터 때문에 "극히 얇은" 기하나 조명 형상이 샘플 사이로 빠지면 현재 색 분포에서 그 기여가 사라지고 분산이 줄어, 모든 과거 색이 현재 색으로 clip되어 EMA가 리셋된다. 이것이 반복되면 정지 화면에서도 깜빡인다. 해법으로 이 flicker는 공간 aliasing 과잉의 결과이므로 샘플을 늘리거나 선필터링 AA를 쓰라고 한다.
- 비용 정보: 원문에 없음. (분산 clip을 큰 창으로 확장할 때 첫 두 moment를 blur 패스로 선필터링해 싸게 하자는 제안이 있음)
- 우리 파이프라인과의 관계: 얇은 선 소실은 TAA 수준에서 풀지 않고 공간 단계로 넘기라는 방향이다. 우리 목표(공간 단계에서 선을 검출해 보존)와 같은 방향의 근거. moment 선필터링은 neighborhood 읽기를 줄이는 방법이다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T5-04 Marrs 외, "Adaptive Temporal Antialiasing", HPG 2018
- 서지: Adam Marrs, Josef Spjut, Holger Gruen, Rahul Sathe, Morgan McGuire / Adaptive Temporal Antialiasing / High-Performance Graphics 2018, Vancouver / https://research.nvidia.com/sites/default/files/pubs/2018-08_Adaptive-Temporal-Antialiasing/adaptive-temporal-antialiasing-preprint.pdf
- 종류: 논문
- 확인 범위: 본문 전체(프리프린트 텍스트 추출, 그림은 못 봄)
- 핵심: 전선·미세 재질 세부는 연속 지터 샘플 사이로 빠져 다음 프레임 motion vector에도 나타나지 않는다고 명시한다. 해결로 TAA 패스에서 화소별 분할 마스크(FXAA/TAA/ray tracing)를 만들고, 마스크 판정에 motion vector 불일치, 최근 ray trace 이력(깜빡임 방지용 화소 분류 이력), 이웃의 시간 휘도 변화, 3x3 Sobel depth 기울기를 쓴다. "Plant", "Boat" 확대에서 TAA가 얇은 지오메트리를 놓치거나 뭉개며 ATAA가 복원한다. 화소 분류 이력을 마스크에 저장해 다음 프레임에 넘기는 구조다.
- 비용 정보: Titan V, 1920×1080, UE4에서 ATAA 전체가 8x 18.4 ms, 4x 9.3 ms, 2x 4.6 ms(ray tracing 포함). 화면의 5.2%(107,881 화소)에 ray를 쏘고 FXAA는 이동 시 5% 미만, 최대 0.75 ms.
- 우리 파이프라인과의 관계: "이전 프레임의 화소 분류를 저장해 다음 프레임의 선택에 쓴다"는 구조는 판정에 history 색을 읽지 않는 방법으로 응용될 수 있다. 다만 얇은 선 복원에는 추가 샘플(ray)이 필요하고 이는 우리 비용 범위 밖이다. 마스크는 half 정수 두 개(방식, 분류 이력)를 32비트 하나에 묶어 저장한다. 마스크 쓰기 비용은 원문에 없음.
- 이미 시험했는지: 아니오(edge 패스 UAV 마스크 N은 6절에서 탈락했으나 목적이 다름)
- 이전 조사: 있음(일부만 읽음 → 이번에 본문 전체 읽음)

### T5-05 Jimenez 외, "SMAA: Enhanced Subpixel Morphological Antialiasing", Eurographics/CGF 2012
- 서지: Jorge Jimenez, Jose I. Echevarria, Tiago Sousa, Diego Gutierrez / SMAA: Enhanced Subpixel Morphological Antialiasing / Computer Graphics Forum 31(2), Eurographics 2012 / https://www.iryoku.com/smaa/downloads/SMAA-Enhanced-Subpixel-Morphological-Antialiasing.pdf
- 종류: 논문
- 확인 범위: 본문 전체(텍스트 추출)
- 핵심: 1x 후처리 AA는 실제 subpixel 형상을 복원할 수 없고 "MLAA는 얇은 선과 형상이 아니라 실루엣을 위해 설계되었다"고 한다(4.3절). 얇은 선(멀리 있는 격자)은 1x로는 연결이 끊긴 채 남으며(그림 10), 지터 T2x/4x로 샘플을 늘리고 샘플 위치에 맞는 coverage area 표를 써야 수렴한다고 한다. 날카로운 모서리 검출(2화소 길이 교차 edge)과 대각 패턴이 얇은 형상을 덜 뭉개게 하는 공간 쪽 장치다. FXAA는 subpixel 문제를 그 형상을 흐리게 해서 푼다고 평한다. T2x의 이동 처리는 velocity 차이 가중 w=0.5·max(0,1−K|vc−vp|)이며 clamp 없다.
- 비용 정보: GTX 470, 1080p에서 SMAA T2x 평균 1.3 ms, 4x 2.6 ms.
- 우리 파이프라인과의 관계: 우리 ④의 원형. SMAA T2x는 velocity 가중이고 neighborhood 색 범위 검사가 없어, Karis식 clamp 소거는 직접 일어나지 않는다. 대신 이동 중 지터가 선 위상을 매 프레임 바꾸고 history 비중이 velocity에만 의존해서 선이 조각난다. 논문은 1X 상태의 얇은 선 끊김을 한계로 인정한다.
- 이미 시험했는지: 아니오
- 이전 조사: 있음(서지, 본문은 이번에 읽음)

### T5-06 Yang, Liu, Salvi, "A Survey of Temporal Antialiasing Techniques", Eurographics 2020 STAR (CGF 39(2))
- 서지: Lei Yang, Shiqiu Liu, Marco Salvi / A Survey of Temporal Antialiasing Techniques / Computer Graphics Forum 39(2), Eurographics 2020 State of the Art Report / https://doi.org/10.1111/cgf.14018 (PDF http://behindthepixels.io/assets/files/TemporalAA.pdf)
- 종류: 논문(STAR)
- 확인 범위: 본문 중 6.1.2, 6.3, 6.4, 7절과 4.2절 주변을 읽음(PDF 텍스트 추출). 나머지 절은 훑지 않음.
- 핵심: 6.1.2절이 이 주제의 핵심이다. history rectification(clip/clamp)은 현재 프레임의 3x3 이웃이 화소가 덮는 색 범위를 모두 담는다는 가정에 서 있는데, 1샘플/화소 입력에서 얇은 형상이 이웃에 한 번도 안 잡히면 그 가정이 깨져 얇은 선의 색이 history에서 지워진다고 쓴다(그림 9: 프레임 0, 2에 잡히고 1, 3에 놓친 얇은 물체의 색이 1, 3에서 history에서 제거되어 결과가 편향됨, 숲 장면에서 나뭇가지 소실). 이 때문에 rectification을 느슨하게 하면 ghosting이 늘어, 세부 보존을 희생하고 sharpening 필터(Laplacian)를 덧씌우는 구현이 있다고 한다. 6.3절은 jitter와 clamp가 결합해 깜빡임이 생기고 rectification을 끄면 깜빡임은 사라지나 ghosting이 생긴다고 정리하고, 대응으로 Karis의 clamp 근처 blend 감소, Jimenez의 공간 대비 변화 추적(깜빡임 검출 시 수렴 시간 증가), 이전·현재 프레임 motion 일관성 검사를 든다. 6.4절은 새로 드러난 영역에 공간 필터나 morphological AA를 현재 샘플에 쓰는 방법을 소개한다.
- 비용 정보: UE4 TAA와 TAAU 패스가 RTX 2080 Ti에서 1920×1080 약 0.14~0.15 ms(표 1, 표의 열 배치가 추출 텍스트에서 애매해 두 값만 읽음).
- 우리 파이프라인과의 관계: ④·FR·ERSP 이동 중 1화소 선 조각남의 일반 원인 설명으로 쓴다. SMAA T2x의 resolve는 clamp가 없고 velocity 가중이므로 STAR의 clamp 소거와 우리 현상은 원인이 부분적으로 다르다(우리 쪽은 지터가 선을 번갈아 놓치는 샘플링 문제와 이동 중 history 비중 감소). 문헌이 주는 일반 해법은 모두 history 읽기 또는 추가 샘플을 요구한다.
- 이미 시험했는지: 아니오
- 이전 조사: 있음(본문 미확인 → 이번에 읽음)

### T5-07 Jimenez, "Filmic SMAA: Sharp Morphological and Temporal Antialiasing", SIGGRAPH 2016 Advances in Real-Time Rendering
- 서지: Jorge Jimenez (Activision Blizzard) / Filmic SMAA: Sharp Morphological and Temporal Antialiasing / SIGGRAPH 2016 Advances in Real-Time Rendering in Games course / https://research.activision.com/publications/archives/filmic-smaasharp-morphological-and-temporal-antialiasing (PPTX)
- 종류: 발표
- 확인 범위: 슬라이드 본문 텍스트 전체(pptx XML 추출). 발표자 노트와 그림, 동영상은 못 봄.
- 핵심: SMAA에 얇은 형상 처리 장치를 더했다. (1) 공간 쪽: 질감 세부가 morphological 패턴으로 오인되는 것을 막는 silhouette line 검출, 시간적으로 불안정한 작은 U 패턴을 LUT로 약화하거나 없애는 U-pattern smoothing, local contrast edge suppression. 즉 1화소 규모 구조는 공간 단계에서 "덜 만지거나 흐리는" 쪽이다. (2) 시간 쪽: SMAA 1TX/UE4/HRAA를 비교하고, neighborhood clamp는 지터가 있을 때 프레임마다 min/max가 달라 깜빡임을 만든다고 도식화한다. 대응으로 temporal spatial contrast tracking을 쓴다: 화소의 공간 대비 가중이 현재와 history에서 달라지면 깜빡임이 일어나는 것으로 보고 수렴 시간을 늘린다. 슬라이드는 이 방법과 Karis의 distance to clamp가 모두 깜빡임 방지에 강력하나, 자기 방식에서는 distance to clamp가 edge gradient에서 결함을 만들었다고 한다(이미 morphological로 AA된 새 이미지 때문일 수 있다고 추정). 대비가 낮은 시간 edge에서는 temporal filter를 생략하는 deferred queue를 쓴다.
- 비용 정보: PS4 1080p에서 SMAA 전체 0.75~1.05 ms, 최적화 후 0.774 → 0.475 ms(deferred queue + dual edge blending 0.16 ms, LDS 0.14 ms 절감). contrast-aware quincunx 0.02 ms(PS4 1080p).
- 우리 파이프라인과의 관계: temporal spatial contrast tracking은 현재 프레임 neighborhood에서 이미 계산하는 min/max 휘도로 구한 대비 가중을 history와 비교하는 것이라, 별도 history 읽기 없이 알파 채널에 가중을 얹어 저장하는 형태로 구현 가능하다고 읽힌다(슬라이드는 저장 방식을 명시하지 않아 추정). 얇은 선 지속에는 직접 닿지 않는다. 이 방식은 선택 화소 resolve 판정의 history 읽기를 줄이는 데는 닿지 않는다.
- 이미 시험했는지: 아니오(우리 "같은 위상 색 비교(t, t−2)"는 이 슬라이드가 Drobot2014를 따라 쓰는 N−2 비교와 같은 계열)
- 이전 조사: 없음

### T5-08 Drobot, "Hybrid Reconstruction Antialiasing" (HRAA), SIGGRAPH 2014 Advances in Real-Time Rendering (슬라이드 노트판)
- 서지: Drobot(이름 전체와 소속은 이 PDF와 참고문헌 표기에서 확인하지 못함) / Hybrid Reconstruction Antialiasing / SIGGRAPH 2014 Advances in Real-Time Rendering in Games course, 노트 포함 PDF(HRAA_notes_final.pdf) / https://www.advances.realtimerendering.com/s2014/drobot/HRAA_notes_final.pdf. 제목은 PDF 추출 텍스트에 없고 같은 과정 Filmic SMAA 슬라이드의 참고문헌 항목([Drobot2014] Hybrid Reconstruction Antialiasing)으로 확인함.
- 종류: 발표
- 확인 범위: 슬라이드 노트 텍스트 전체(PDF 추출). 슬라이드 그림과 수식 도식은 못 봄.
- 핵심: 형태학적 방법(SMAA, FXAA)은 래스터화된 화소 변화에만 반응하므로 움직이는 긴 edge가 "wobble"하고, 중간 위치는 AA에 반영되지 않는다고 설명한다. 그에 비해 coverage 기반(CRAA: 1샘플 shading + 하드웨어 coverage 마스크) 복원은 샘플 0을 화소 중앙에 두면 sub-pixel 세부 복원에 유리하다고 노트에 적었고, 이웃 화소가 같은 삼각형을 래스터화했다면 그 색을 가져와 CLUT로 sub-pixel 세부를 올바르게 섞는다. 시간 쪽은 SMAA T2x를 확장해 두 프레임만 supersampling에 쓰고 motion flow(velocity)와 color flow(N−2와 SAD 비교) 제약으로 정지 중 지터 없음을 보장한다. 지수 history는 단일 샘플을 뺄 수 없어 유한 길이 패턴이 수렴하지 못하고 고대비 세부가 "fizzing"(페이드 인/아웃)한다고 지적하고, 이를 피하려고 지수 history를 resolve 뒤에 둔다.
- 비용 정보: 원문에 없음(노트에 µs/ms 수치 없음).
- 우리 파이프라인과의 관계: 우리 "같은 위상 색 비교(N−2)"의 직접 원전이다. 얇은 선 관련으로는 coverage 마스크를 래스터 단계에서 받아 resolve에 쓰는 CRAA 구조가 "선 위치 정보를 이후 단계에 저장해 넘긴다"는 선례이나 AMD GCN 하드웨어 전용 접근(FMask)이 필요해 DX11 파이프라인에는 맞지 않는다.
- 이미 시험했는지: N−2 같은 위상 색 비교 부분은 예(ERSP 규칙 5, `experiment/edge-t2xr-phase-check` 3066d58). coverage 쪽은 아니오.
- 이전 조사: 없음

### T5-09 Chajdas, McGuire, Luebke, "Subpixel Reconstruction Antialiasing for Deferred Shading", I3D 2011
- 서지: Matthäus G. Chajdas, Morgan McGuire, David Luebke / Subpixel Reconstruction Antialiasing for Deferred Shading / ACM SIGGRAPH Symposium on Interactive 3D Graphics and Games (I3D) 2011 / https://research.nvidia.com/sites/default/files/pubs/2011-02_Subpixel-Reconstruction-Antialiasing/I3D11.pdf
- 종류: 논문
- 확인 범위: 본문 전체(PDF 텍스트 추출, 그림은 못 봄)
- 핵심: 1x shading 격자는 유지하고 depth·normal 기하 샘플만 4~16개/화소로 늘려, 화소 안 기하 샘플 위치별로 joint bilateral 필터로 shading을 복원한다. 1x 입력에서 얇은 형상은 연속 edge가 없어 MLAA가 그 edge를 지워 버리지만, 기하 샘플이 그 정보를 듬성듬성 잡고 있어 SRAA는 edge를 복원한다고 한다(그림 10, 자전거 살과 고리). 한계도 적었다: 1x shading Nyquist 아래의 아주 얇은 형상(상자의 얇은 홈)에서는 품질이 가장 낮고, 균일 영역에서는 흐려진다.
- 비용 정보: GTX 480. 1280×720에서 SRAA 1.8 ms(4x 기하 샘플, depth+normal), 1920×1080에서 4.15 ms(표 1, depth+normal), depth만 쓰면 1920×1080에서 2.11 ms. 4x 복원은 화소당 G-buffer 58번 읽음. 추가 G-buffer 생성이 1280×720에서 1.4 ms.
- 우리 파이프라인과의 관계: "얇은 형상의 존재는 depth/normal 같은 기하 정보가 이미 갖고 있다"는 점을 이용하는 공간 방식의 대표 사례. 우리 쪽에는 깊이 버퍼가 이미 있어(DX11 + camera/depth reprojection) 깊이로 선 위치를 검출해 weight 패스에서 쓰는 구조의 근거가 된다. 그러나 SRAA는 서브샘플 G-buffer 추가 렌더가 필수라 우리 화면 한 번 읽기 2.5 µs 기준으로는 수백 µs 규모다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T5-10 Jimenez, Masia, Echevarria, Navarro, Gutierrez, "Practical Morphological Anti-Aliasing", GPU Pro 2 (2011)
- 서지: Jorge Jimenez, Belen Masia, Jose I. Echevarria, Fernando Navarro, Diego Gutierrez / Practical Morphological Anti-Aliasing / GPU Pro 2 (ed. W. Engel), A K Peters 2011, pp. 95–113 / https://graphics.unizar.es/papers/JimenezMLAA.pdf (저자 사본)
- 종류: 논문(책 장)
- 확인 범위: 결과·논의 절(1.5, 1.6)과 초록. 알고리즘 본문의 패턴 처리는 얇은 선과 직접 관계가 없어 읽지 않음.
- 핵심: MLAA는 edge로 검출된 실루엣의 패턴 유형(L/Z/U)으로 coverage를 추정하는 방식이라, 한계로 "MSAA와 달리 subpixel 형상을 복원할 수 없다"고 직접 적었다. 얇은 선은 1x 입력에 연속 edge가 없어서 AA 대상이 되지 않거나 패턴 오분류로 흐려진다.
- 비용 정보: 720p에서 Xbox 360 3.79 ms, GeForce 9800 GTX+ 0.44 ms. 8x MSAA 평균 5 ms 대비 11.80배 빠르다고 보고(여러 게임 평균).
- 우리 파이프라인과의 관계: 우리 SMAA 공간 단계의 전신. 1x 공간 패스는 1화소 선을 정의상 복원하지 못한다는 근거(1X 기준선에서도 선이 끊기는 이유). 이 방향에서 얻을 개선은 없고, 한계를 확인하는 용도.
- 이미 시험했는지: 아니오
- 이전 조사: 없음(MLAA 원전 Reshetov는 이전 조사, 이 장은 별개)

### T5-11 Riley, Arcila, "FidelityFX Super Resolution 2.0" (GDC 2022) 및 FSR2 공개 소스의 thin feature lock
- 서지: Colin Riley, Thomas Arcila (AMD) / FidelityFX Super Resolution 2.0 / GDC 2022 (2022-03) / https://gpuopen.com/gdc-presentations/2022/GDC_FidelityFX_Super_Resolution_2_0.pdf ; 소스 https://raw.githubusercontent.com/GPUOpen-Effects/FidelityFX-FSR2/master/src/ffx-fsr2-api/shaders/ffx_fsr2_lock.h 와 같은 폴더의 ffx_fsr2_accumulate.h
- 종류: 발표 + 소스
- 확인 범위: 슬라이드 전체(PDF 텍스트 추출, 그림 못 봄). 소스는 두 파일을 웹 요약기로 읽었고(원문 코드 직접 열람 아님), lock 상태 저장 텍스처 형식과 StoreNewLocks, UpdateLockStatus 본문은 해당 파일에 없어 못 읽음.
- 핵심: 이 주제에서 가장 직접적인 문헌. 슬라이드 22~27쪽이 thin feature를 따로 다룬다. 얇은 형상은 지터 열의 몇 샘플에만 잡히므로 color rectification이 입력에서 빠진 순간 history를 깎아 불안정하거나 매우 흐려진다고 진단한다. 대응으로 화소 폭 ridge를 "thin feature"로 검출해 lock을 걸고, 다음 rectification에서 그 history의 가중을 키워 clip되지 않게 한다. lock은 지터 열 길이만큼 유지되다 암묵적으로 소멸하며, 장면이 움직이면 lock도 같이 이동시키고 disocclusion과 저주파 휘도 비교(shading 변화)로 lock을 죽인다. 소스에서 검출은 렌더 해상도 3x3에서 이웃 8개를 중앙 휘도와 비(max/min)로 비교(유사 문턱 1.05)해, 중앙이 비유사 이웃의 극값(ridge)이고 중앙을 포함한 2x2 블록 네 개 중 하나라도 전부 유사하면 탈락하는 규칙이다. 통과하면 해당 화소에 lock 값 1.0을 쓰고, accumulate 패스에서 lock 상태(값과 남은 수명 2채널)를 motion vector로 재투영해 읽어 `max(휘도 불안정 계수, lock 기여)`로 clamp와 non-clamp history를 섞는다. 수명은 프레임당 가중 합에 비례해 줄어든다.
- 비용 정보: 슬라이드에 GPU별 FSR2 전체 시간 표가 있으나(RX 6800 XT 4K Quality < 1.1 ms 등 "Beta3, 변경 가능") 추출 텍스트에서 열 대응이 불분명해 적지 않음. thin feature lock만의 비용은 원문에 없음.
- 우리 파이프라인과의 관계: 검출은 현재 프레임 3x3 휘도만 읽으므로(history 읽기 없음) edge/weight 패스급 비용이지만, 검출 결과가 효과를 내려면 다음 프레임에 lock을 재투영해 읽어야 해서 우리가 잰 "count read 6.5 µs, 사슬 누적 6.1 µs"와 같은 종류의 history 읽기가 생긴다. 다만 lock 값은 1채널이라 history 색을 읽는 것보다 싸게 할 수 있는지가 쟁점이다(추정). 우리 T4~TF 사슬은 lock 대신 count를 쌓은 방식이라 구조가 비슷하다.
- 이미 시험했는지: 부분적으로 예(얇은 선 누적 사슬 T4, T8, L8, S8, RD, TF, `-thin-chain` 5a7dde5, `-thin-cost` 7623290: 모두 ④보다 이동 구간이 느림). FSR2식 ridge 검출 규칙과 지터 길이 기반 수명은 아니오.
- 이전 조사: 없음

### T5-12 Epic Games, "Thin Geometry Detection in TSR" (Unreal Engine 5.9 문서)
- 서지: Epic Games / Thin Geometry Detection with Temporal Super Resolution / Unreal Engine documentation (UE 5.9 표기, 도입 버전은 문서에 없음) / https://dev.epicgames.com/documentation/en-us/unreal-engine/thin-geometry-detection-with-temporal-super-resolution
- 종류: 문서
- 확인 범위: 문서 전체(웹 요약기로 읽음). 셰이더 소스(TSR .usf)는 열지 않음.
- 핵심: TSR의 neighbor clamp가 Nanite 잎, 머리카락, 가는 edge 같은 sub-pixel 형상의 history를 거부해서 깜빡임이 생긴다고 진단한다. 부분 coverage 화소가 지터에 따라 전경/배경을 오가므로 history가 매 프레임 버려진다는 설명이다. 해결은 (1) depth와 GBuffer shading model ID에서 depth 변화가 있는 sub-pixel 군집을, 그리고 depth edge와 고대비 휘도 선을 별도 문턱으로 검출하고, (2) 화소별 coverage를 시간 이동평균으로 추정해 참 coverage 비율로 수렴시키고 통계 검정으로 장면이 바뀌면 리셋하며, (3) 부분 coverage 화소일수록 neighbor clamp 경계를 더 풀어주는 것이다. 고대비 선은 확률적 OR로 누적하고 무작위 감쇠(영역 안에서 더 느림)로 유지한다. 화소별이 아니라 군집 단위로 억제하려고 gated spatial diffusion을 쓴다. 한계로 법선 맵 세부와 균일한 밀집 평행선은 신호가 없어 못 잡는다고 인정한다.
- 비용 정보: "공짜가 아니다"라고만 하고 µs, ms 수치는 원문에 없음. 추가 compute 패스 3개(GBuffer coverage 측정, 검출과 edge 분석, weight relaxation)가 생긴다. 번역(translucency) 속도 패스가 async compute 겹침을 막는 비용이 가장 크다고 함.
- 우리 파이프라인과의 관계: 얇은 선 처리가 "공간 단계(깊이·휘도 대비 검출)에서 coverage/선 마스크 → 시간 이동평균 → clamp 완화"의 세 단계로 이루어진다는 구조의 실제 사례. 검출 입력이 현재 프레임 depth와 휘도뿐이라 history 읽기가 필요 없는 검출 단계가 있다. 그러나 coverage 이동평균과 선 누적 자체가 화면 크기 텍스처의 history 읽기·쓰기이므로 우리의 count read, 사슬 누적과 같은 종류의 비용이다. 별도 compute 패스 3개는 빈 compute 패스 약 51 µs 기준이면 우리 예산(④ temporal 55~66 µs)을 넘는다.
- 이미 시험했는지: 부분적으로 예(얇은 선 누적 사슬 T4~TF, `-thin-chain` 5a7dde5). 깊이 기반 검출은 아니오.
- 이전 조사: 없음

### T5-13 Xu, "Temporal Antialiasing in Uncharted 4", SIGGRAPH 2016 Advances in Real-Time Rendering
- 서지: Ke Xu (Naughty Dog) / Temporal Antialiasing In Uncharted 4 / SIGGRAPH 2016 Advances in Real-Time Rendering in Games course / http://advances.realtimerendering.com/s2016/s16_Ke.pptx
- 종류: 발표
- 확인 범위: 슬라이드와 발표자 노트 텍스트 전체(pptx XML 추출, 그림 못 봄)
- 핵심: 얇은 선 자체를 다루는 장치는 없다. 3x3 min/max clamp를 쓰고(Dust 514 방식), clamp가 무력화되는 고주파 영역(밀집 풀, 어두운 곳의 밝은 요철)의 ghosting을 stencil 마스크로 처리한다. 노트 한 곳(motion vector 절)은 빠르게 지나가는 아주 얇은 물체는 TAA가 완전히 사라지게 만든다고 적고, 그런 효과(빗방울, 총알 궤적, 불똥)는 TAA 뒤에 그려 피한다고 한다. blend 계수는 UE4 방식을 따라 국소 대비가 낮으면 늘리고, 화소 이동이 subpixel이 되면 줄이고, history가 clamp 근처면 줄인다(슬라이드 45).
- 비용 정보: PS4 1080p에서 주 TAA 셰이더 0.8 ms 미만, sharpen 0.15 ms, stencil 확장 셰이더 0.4 ms. motion vector 계산은 별도.
- 우리 파이프라인과의 관계: 얇은 형상을 TAA에 태우지 않고 TAA 뒤에 그려 피하는 설계 선례이다(장면 합성 단계에서만 가능하므로 후처리 AA인 우리 파이프라인에는 적용 못 함). blend 계수를 이동 중 subpixel 이동일 때 줄이는 규칙은 velocity 가중과 관련이 있다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T5-14 Playdead, "temporal" TAA 구현(INSIDE 발표 코드), GitHub
- 서지: Playdead / TemporalReprojection.shader (repo playdeadgames/temporal) / GitHub, INSIDE의 TAA(Pedersen, GDC 2016 "Temporal Reprojection Anti-Aliasing in INSIDE")를 바탕으로 공개한 Unity 구현 / https://raw.githubusercontent.com/playdeadgames/temporal/master/Assets/Shaders/TemporalReprojection.shader. GDC 발표 슬라이드는 열지 못했다(GDC Vault는 접근 제한, 아래 "확인 못 한 출처").
- 종류: 소스
- 확인 범위: 위 셰이더 파일 1개(웹 요약기로 읽음). 파일 주석에 INSIDE 발표를 직접 언급하는 곳은 없다고 보고되어 발표와의 대응은 확인하지 못했다.
- 핵심: history를 3x3(9탭) 또는 마름모 5탭, 대각 4탭 neighborhood의 min/max AABB로 clip하고, 대각 4탭 변형은 탐색 반경을 `0.5 + 0.1666 × k_subpixel_motion`으로 두어 화소 이동이 작을수록 이웃을 넓힌다. blend는 휘도 차이로 가중(unbiased weight)해 feedback을 min~max 사이에서 고른다. 얇은 형상을 명시적으로 다루는 코드는 없다.
- 비용 정보: 원문에 없음. 화소당 읽기: 원색 4 또는 9탭 + history 1탭 + velocity 1탭(+ 깊이 3x3 dilation).
- 우리 파이프라인과의 관계: sub-pixel 이동일수록 neighborhood를 넓혀 분산을 키우는 규칙이 있다. 이는 이웃 읽기를 늘리는 방향이라 우리 비용 목표와 반대다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T5-15 NVIDIA, "DLSS Super Resolution Programming Guide" 310.6.0, 절 3.6.4 "Conservative raster on Motion Vector for thin features"
- 서지: NVIDIA / NVIDIA DLSS Super Resolution (version 310.6.0) Programming Guide, 2026-03 / https://raw.githubusercontent.com/NVIDIA/DLSS/main/doc/DLSS_Programming_Guide_Release.pdf (GitHub NVIDIA/DLSS 저장소 doc 폴더)
- 종류: 문서
- 확인 범위: 3.6.4절 전문, 3.7.4절 troubleshooting 일부, 알려진 한계(feature tracking) 절, 실행 시간 표 일부(PDF 텍스트 추출)
- 핵심: 얇은 기하는 입력 해상도의 rasterizer가 놓쳐서 화면에서 들락거린다. 놓친 프레임에는 색도 motion vector도 입력에 없으므로 DLSS가 이전에 그려진 그 물체를 배경의 motion vector에 잘못 대응시켜 구멍이 유지된다. 권장 우회책은 그 물체의 motion vector만 conservative rasterization(D3D11.3/12)으로 그리는 것이다. 색이 못 잡아도 velocity가 그 화소를 덮으므로 history가 물체와 함께 움직인다. 문서는 이것이 만병통치약이 아니고 DLSS가 history를 버리기로 결정할 수도 있다고 인정한다. 알려진 한계 절에는 아주 얇은 물체(전선), 작은 입자, 스크롤 텍스처, motion vector 누락 물체에서 feature tracking이 약해 DLSS가 특징을 지우거나 잔상을 낼 수 있다고 쓰여 있다.
- 비용 정보: 이 기법의 비용은 원문에 없음. DLSS 자체 실행 시간(Performance 모드, 입력은 출력의 1/4 화소, 호출 라이브러리 단독 측정): RTX 2080 Ti, 출력 1920×1080, 프리셋 E/F에서 0.41 ms(표의 행·열 정렬이 추출에서 애매해 이 값만 적음).
- 우리 파이프라인과의 관계: 문제 구조가 우리와 같다. 지터 때문에 선이 어떤 프레임에서 래스터화되지 않으면 그 화소의 velocity와 color가 모두 배경 값이라 history가 선과 함께 움직이지 못한다. 우리 velocity 패스는 깊이로 camera velocity를 계산하므로 velocity가 화소 단위 배경 값이다. 지오메트리 패스에서 conservative raster로 velocity를 따로 그리는 방식은 렌더러의 draw 변경이 필요하다. 우리 velocity는 깊이에서 계산하므로 놓친 선 화소에는 배경 깊이가 들어 있어 같은 효과를 내지 못한다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T5-16 Kim, "Temporally Stable Conservative Morphological Anti-Aliasing (TSCMAA)", Intel 코드 샘플 (2017)
- 서지: Sungye Kim 외(기고: Alluru, David, Goyder, Karla, Khabiri, Lanka, Strugar, Xiao) / Temporally Stable Conservative Morphological Anti-Aliasing (TSCMAA) / Intel Developer Zone Code Sample, v1, 2017-04 / https://www.intel.com/content/dam/develop/external/us/en/documents/tscmaa-codesample-v1.pdf
- 종류: 문서(코드 샘플 설명)
- 확인 범위: 설명 문서 전체(PDF 텍스트 추출, 그림 못 봄). 샘플 코드 패키지는 열지 않음.
- 핵심: CMAA의 edge 검출(휘도 차이, 기본 문턱 1/22)로 얻은 edge 후보 중 50%만 "TAA edge 후보"로 골라 그 화소에만 TAA를 건다. history 화소를 깊이로 재투영하고 5탭 Catmull-Rom으로 읽고, YCoCg variance clipping 뒤 blend 가중치 0.8로 CMAA 화소와 섞는다. 비후보 화소는 가중치 0(CMAA 출력 그대로)이다. 샘플 장면에 선, 잎, 투명 물체가 있고 text, 패턴, 선, 잎을 대상으로 한다고 적었다. 얇은 선을 위한 별도 장치는 문서에 없다.
- 비용 정보: 테스트 장면에서 MSAA 4x 품질에 비용 약 40% 절감, MSAA 2x와 비슷한 성능(해상도, GPU는 본 추출 텍스트에서 확인 못 함). 성능은 edge 수와 해상도에 비례.
- 우리 파이프라인과의 관계: 우리 ERSP가 본뜬 원형. TAA 대상 화소는 공간 단계가 검출한 edge 후보의 부분집합이며 문턱(50%)이 품질과 성능의 손잡이다. 얇은 1화소 선은 edge 문턱에 걸리지만 선택 비율이 50%이면 일부는 TAA 밖에 남는다는 점에서, 선 화소가 TAA 후보에서 빠지는 문제와 연결된다(추정).
- 이미 시험했는지: 예(ERDB/ERSP 계열, 브랜치 `experiment/final-smaa-demo-edge-t2xr`, `edge-t2xr-phase-check` 3066d58 등)
- 이전 조사: 있음(서지, 이번에 설명 문서 본문을 읽음)

### T5-17 Strugar, Lake 외, "Conservative Morphological Anti-Aliasing 2.0" (Intel 문서)와 CMAA2 공개 소스
- 서지: Filip Strugar 외(Intel) / Conservative Morphological Anti-Aliasing 2.0 / Intel 기술 문서 / https://www.intel.com/content/dam/develop/external/us/en/documents/conservative-morphological-anti-aliasing.pdf ; 소스 https://raw.githubusercontent.com/GameTechDev/CMAA2/master/Projects/CMAA2/CMAA2/CMAA2.hlsl. 저자 목록은 문서 본문에서 확인하지 못했고 Strugar 외로만 적음(이전 조사 서지를 따름).
- 종류: 문서 + 소스
- 확인 범위: 문서 앞부분(초록, 기존 기법 비교, Z 형태 분류), 소스는 `ComputeSimpleShapeBlendValues`와 edge 개수 검색 주변. 문서 후반(구현 상세, 성능 표)은 이 주제와 무관해 읽지 않음.
- 핵심: CMAA2는 1화소 길이의 보수적 Z/L 형태만 blend하며 "동작이 보수적이라 질감과 세부를 덜 뭉갠다"는 쪽으로 설계되었다. 소스에서 주변(이웃 8곳)의 edge가 많을수록 blend 계수를 줄이는 항(`saturate(1.30 − numberOfEdgesAllAround/10)`)이 있어, 얇은 선이나 격자처럼 edge가 밀집한 곳은 흐리지 않고 보존한다. 직선 단독 edge(edge 1개)는 blend 계수 0이다. 즉 1화소 선을 "복원"하는 것이 아니라 "건드리지 않는" 방식이다. 얇은 선 전용 처리는 없음.
- 비용 정보: 이 부분의 수치는 확인한 범위에 없음.
- 우리 파이프라인과의 관계: 공간 단계가 얇은 선을 지우지 않게 하는 쪽은 이미 SMAA의 local contrast adaptation과 CMAA2의 밀집 edge 감쇠로 갖춰져 있다. 문제는 1X에서도 선이 끊기는 것이므로 공간 단계에서 이 이상 선을 이어 붙이는 방법은 이 출처에 없다.
- 이미 시험했는지: 아니오
- 이전 조사: 있음(Strugar·Lake CMAA2 서지)

### T5-18 Lipp, Jarabo, Wimmer, Bode, "High-Performance Real-Time Implicit Strand-Based Hair Rendering via Software Rasterization", PACMCGIT 2026
- 서지: Lukas Lipp, Adrian Jarabo, Michael Wimmer, Lukas Bode / High-Performance Real-Time Implicit Strand-Based Hair Rendering via Software Rasterization / Proc. ACM Comput. Graph. Interact. Tech. 9(4), Article 58, 2026-07 / https://www.cg.tuwien.ac.at/research/publications/2026/LIPP-2026-HAIR/LIPP-2026-HAIR-paper.pdf (arXiv 2607.04230)
- 종류: 논문
- 확인 범위: 3.3절(필터), 4절 품질·성능, 한계 절 전후 내용(PDF 텍스트 추출, 그림 못 봄)
- 핵심: 1 spp에서 머리카락이 끊기는 문제를 temporal이 아니라 공간 한 패스로 푼다. 두 층을 같은 프레임에 쓴다. 화소 중심을 지나는 strand만 기록하는 중심 샘플층과, 화소에 닿는 모든 strand를 atomic min으로 기록하는 conservative 층이다. 필터 한 번(7×7 커널)에서 conservative 층에는 있는데 중심 샘플층에는 빠진 화소를 이웃 중심 hit 화소의 shading으로 "승격"해 끊긴 strand를 잇고, 접선 방향 blur를 건다. 투명도는 접선 방향 띠 안에서 중심 hit 수 대비 conservative hit 수의 비로 추정한다. conservative 단독은 고립 strand가 굵은 선이 되어 쓰지 않는다. 저자들은 temporal filtering 통합을 향후 과제로 남겼다(한계 절).
- 비용 정보: RTX 5080, 1920×1080(표 1). 재구성 필터는 보통 구성에서 약 0.6 ms를 더한다(그림 5 캡션의 분할 시간, 장면 해상도는 그림에 명시 없음). 먼 거리에서는 conservative 층의 atomic 경합으로 4.5 ms까지 급증, LOD를 켜면 0.4 ms. 필터 품질이 MSAA 4~8x에 가깝고 성능은 MSAA 2x에 가깝다고 보고.
- 우리 파이프라인과의 관계: "얇은 선이 있는 화소 정보를 같은 프레임에서 두 층으로 저장하고 한 번의 공간 패스에서 연결한다"는 구조로, 조사 목표(공간 패스 수준 비용으로 선 보존)에 가장 가까운 설계다. 다만 원 입력이 strand 래스터화(소프트웨어 래스터 + conservative 쓰기)여서 우리처럼 완성된 색 이미지만 받는 후처리에는 conservative 층이 없다. 우리 쪽 대응물은 깊이 버퍼의 최소/최대 같은 이미 있는 정보가 될 수 있으나 이는 추정이다.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T5-19 Tafuri, "Strand-based Hair Rendering in Frostbite", SIGGRAPH 2019 Advances in Real-Time Rendering
- 서지: Sebastian Tafuri (Frostbite) / Strand-based Hair Rendering in Frostbite / SIGGRAPH 2019 Advances in Real-Time Rendering in Games course / https://www.advances.realtimerendering.com/s2019/hair_presentation_final.pdf. 소속은 발표 텍스트에서 "Frostbite"만 확인함.
- 종류: 발표
- 확인 범위: 렌더링 절(스트랜드 폭, MSAA, visibility buffer, 중복 제거, 성능)과 노트. 산란, 시뮬레이션 절은 읽지 않음.
- 핵심: strand 폭이 화소보다 얇으면 끊기거나 사라지므로 tessellation 시 화소 크기에 맞춰 폭을 늘려야 하지만, 그러면 굵은 스파게티처럼 보이고 overdraw가 커진다고 명시한다. MSAA만 켜면 얇은 모양은 유지되나 overdraw가 늘어난다. 해법은 visibility buffer + MSAA 래스터 후 screen-space shading, 화소 안에서 비슷한 샘플은 한 번만 shading하는 sample dedup(약 2배 속도)이다. TAA 언급은 없다.
- 비용 정보: PS4, 900p, MSAA 없음, 모든 strand 렌더: 긴 머리 렌더 4.5 ms(strand 1만 개, 24만 점), 짧은 머리 1.9 ms(1.5만 개, 7.5만 점). 발표자가 WIP라고 명시.
- 우리 파이프라인과의 관계: 얇은 형상은 폭을 늘려 보존하면 굵어지고 샘플을 늘리면 비용이 는다는 trade-off의 선례. 후처리 SMAA에는 적용 불가.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T5-20 Hodes, "Temporal Upscaling: Past, Present, and Future" (FSR 2.2, GDC 2023)
- 서지: Stephan Hodes (AMD) / Temporal Upscaling: Past, Present, and Future / GDC 2023 (2023-03) / https://gpuopen.com/gdc-presentations/2023/GDC-2023-Temporal-Upscaling.pdf
- 종류: 발표
- 확인 범위: thin features, Lock Pass, 언제 unlock하는가, reactive/TC 마스크 슬라이드(PDF 텍스트 추출, 도식은 못 봄). 나머지 슬라이드는 훑기만 함.
- 핵심: T5-11의 FSR2 lock을 FSR 2.2 파이프라인 안에서 설명한다. Lock Pass는 Depth Clip과 Accumulate 사이의 독립 패스다. 3x3에서 중앙과 휘도가 비슷한 화소에 표시를 하고 2x2 정사각형을 이루는 표시 화소가 없으면 새 lock을 만든다. 검출은 렌더 해상도에서, lock은 표시 해상도에서 만든다. lock 화소는 color rectification에서 clamp되지 않는다. lock은 매 프레임 reproject되고, thin feature가 사라지면 죽고, 갱신이 없으면 시간에 따라 감쇠하는데 이것이 ghosting을 만들 수 있다고 인정한다. lock 해제 조건은 disocclusion/depth clip 마스크, 저주파 휘도 비교, reactive 마스크, 공간·시간 motion 발산이다. TC 마스크는 lock 수명을 줄이는 데 쓴다.
- 비용 정보: 이 슬라이드 범위에 lock pass 시간 수치는 없음.
- 우리 파이프라인과의 관계: T5-11과 같다. lock 검출은 현재 프레임 3x3 휘도만 쓰는 공간 규칙이고(history 읽기 없음), lock 상태 텍스처를 매 프레임 재투영해 읽고 쓰는 부분이 history 쪽 비용이다. "2x2 정사각형 규칙"은 1화소 폭 선만 남기고 2화소 폭 영역은 제외하므로, 우리가 말하는 1화소 선에 맞는 검출 규칙이다.
- 이미 시험했는지: 아니오(검출 규칙). 누적 방식은 T5-11 참조.
- 이전 조사: 없음

### T5-21 Wyman, McGuire, "Hashed Alpha Testing", I3D 2017
- 서지: Chris Wyman, Morgan McGuire (NVIDIA) / Hashed Alpha Testing / ACM SIGGRAPH Symposium on Interactive 3D Graphics and Games (I3D) 2017, San Francisco / https://casual-effects.com/research/Wyman2017Hashed/Wyman2017Hashed.pdf
- 종류: 논문
- 확인 범위: 초록, 2~5절 일부, 결과(표 1과 비용 문장). 알고리즘 수식은 읽지 않음.
- 핵심: alpha 마스크가 붙은 울타리 철선, 잎이 거리가 멀어지면 5화소 폭에서 1화소 폭으로 깎이다 사라지는 현상(그림 3)이 TAA 이전의 입력 단계에서 생긴다고 진단하고, 고정 임계값 대신 객체 공간 좌표 해시로 임계값을 정해 안정된 노이즈로 형상 면적을 유지한다. 화소 규모 노이즈를 TAA가 시간 평균으로 처리하게 한다. 한계로 래스터 격자가 너무 성긴 경우(billboard 자체가 화면에 안 잡힘)는 풀지 못하며 conservative rasterization이나 multisampling이 줄여 준다고 적었다.
- 비용 정보: GTX 1080, 1920×1080에서 hashed alpha test가 프레임당 0.1~0.3 ms를 더한다(본문 문장, 장면 의존).
- 우리 파이프라인과의 관계: 얇은 선의 일부 원인(alpha test 소실)이 AA 이전 재질 단계에 있다는 근거. 우리 후처리 SMAA 바깥이라 직접 적용 불가이며, Minecraft 돌 이음매와 Bistro 의자 다리는 alpha test 형상이 아니라 기하/질감 선이므로 해당하지 않을 가능성이 크다(추정).
- 이미 시험했는지: 아니오
- 이전 조사: 없음

### T5-22 Wang, Wyman, He, Sen, "Decoupled Coverage Anti-Aliasing", HPG 2015
- 서지: Yuxiang Wang, Chris Wyman, Yong He, Pradeep Sen / Decoupled Coverage Anti-Aliasing / High Performance Graphics 2015 / https://research.nvidia.com/sites/default/files/pubs/2015-08_Decoupled-Coverage-Anti-Aliasing/hpg15_DCAA.pdf
- 종류: 논문
- 확인 범위: 초록과 도입, 결과 서두(PDF 텍스트 추출). 알고리즘 상세와 성능 표 열 대응은 못 확인.
- 핵심: MSAA처럼 visibility 샘플을 많이 두되 depth, normal, coverage를 분리해 소수 표면으로 합치고(decoupled) 화소당 약 64개 visibility 상당의 coverage map을 유지해, 8x MSAA에도 남는 미세 기하(나뭇가지, 건물 디테일) 에일리어싱을 줄인다. 결과 절은 일반 경우에 시간적 아티팩트가 없다고 쓴다. "화소 안 얇은 형상의 coverage를 색과 따로 저장해 나중 단계에서 쓴다"는 해석적 AA 계열의 사례.
- 비용 정보: GeForce GTX 980, 1920×1080에서 장면별 AA 시간이 수 ms~수백 ms(표 1). 열 대응을 추출 텍스트에서 확인하지 못해 개별 수치는 적지 않음.
- 우리 파이프라인과의 관계: 지오메트리 패스에서 coverage를 만드는 방식이라 후처리 SMAA를 쓰는 우리 파이프라인에는 적용 불가이고 비용도 수 ms로 우리 µs 예산과 거리가 크다. 구조적 시사점(coverage를 색과 분리해 저장)만 참고.
- 이미 시험했는지: 아니오
- 이전 조사: 없음

## 이 주제의 후보 아이디어

문헌 전체에서 읽히는 구조는 세 가지다. (1) 1화소 이하 선이 사라지는 원인은 입력 샘플링이라, 1x 공간 필터(MLAA, SMAA 1x)는 구조상 복원하지 못한다(T5-05, T5-10, T5-09). (2) 실제로 선을 살리는 방식은 정보를 더하거나(ray, 서브샘플 G-buffer, conservative 층, conservative velocity: T5-04, T5-09, T5-15, T5-18) 상태를 다음 프레임으로 넘긴다(FSR2 lock, TSR coverage 평균과 선 누적: T5-11, T5-12, T5-20). (3) 상태를 넘기는 방식은 모두 검출을 현재 프레임 3x3의 휘도·깊이에서 하고(history 읽기 없음), 비용은 상태 텍스처를 읽고 쓰는 쪽에서 난다. 우리 조건에서 이동 구간 여유는 A-ERSP-OV 기준 ④보다 약 0.1~3.2 µs뿐이라(인계 문서 3절) 상태 텍스처를 새로 읽는 순간 여유를 넘는다(count read 6.5 µs, 인계 문서 6절). 따라서 아래 후보는 "기존 채널에 얹기"와 "먼저 원인을 재기" 두 가지에 집중한다. µs는 모두 우리 측정(화면 전체 texel 읽기 약 2.5 µs, 빈 compute 패스 약 51 µs, edge 패스 UAV 쓰기 +23~29 µs, camera velocity 패스 약 25 µs)에서 낸 추정이다.

1. **원인 분류를 먼저 한다(비용 0, 오프라인).**
   - 바뀌는 비용 요소: 없음. 기존 캡처 프레임(Minecraft 돌 이음매, Bistro 의자 다리)에서 1화소 선 화소를 (a) 현재 프레임 입력에 그 화소의 선이 없음, (b) 있으나 velocity 가중이나 같은 위상 검사로 history가 거부됨, (c) 있고 섞였으나 위상 때문에 점선처럼 보임으로 나눠 센다.
   - 방향과 근거: Salvi는 선이 현재 분포에서 빠져 history가 리셋되는 것을(T5-03), STAR은 얇은 선이 가끔 놓치는 샘플링 문제를(T5-06) 원인으로 든다. 우리 resolve는 clamp가 없으므로 (b)와 (a)의 비율이 해법 선택을 가른다. (a)가 대부분이면 history 상태 없이는 못 고친다(아래 2번 이하가 의미 있음). (b)가 크면 선 화소에 한해 거부 기준을 푸는 것만으로 충분할 수 있다(3번).
   - ④ 품질 위험: 없음(측정만).
   - 시험 방법: 기존 캡처 PNG와 velocity, 같은 위상 검사 결과를 오프라인으로 대조. 새 측정 불필요.
   - 근거: T5-03, T5-06, T5-02.

2. **ridge 검출을 edge/weight 패스에서 하고 결과를 이미 읽는 채널에 얹는다.**
   - 바뀌는 비용 요소: neighborhood(또는 FR의 fused resolve) 패스의 history 가중. 이동·정지 둘 다 해당하나 판정 비용은 이동 구간이 중요하다.
   - 방향과 근거: FSR2는 3x3에서 중앙이 이웃의 극값(ridge)이고 중앙을 포함하는 2x2 블록 중 전부 유사한 것이 없을 때 lock을 건다(T5-11, T5-20). TSR도 깊이와 휘도 대비 선을 별도 문턱으로 검출한다(T5-12). SMAA edge 패스는 이미 좌·상 edge와 휘도 차를 계산하고, weight 패스는 edge 텍스처를 읽는다. 1화소 선은 평행한 edge 쌍으로 나타나므로 weight 패스에서 거의 공짜로 판별될 가능성이 있다(추정). 결과는 새 텍스처가 아니라 neighborhood 패스가 이미 읽는 텍스처(blend weight나 edge 텍스처의 남는 비트, 또는 Adaptive 단계 표시가 이미 있는 채널)에 얹는다. 그러면 읽기 비용이 추가되지 않는다. 소비 쪽은 선 화소에서만 history 거부(velocity 가중, 같은 위상 검사)를 느슨하게 하는 것이다.
   - 예상 시간: 채널이 이미 있으면 ALU 몇 개와 비트 정리라 이동 +0~3 µs(추정). 새 렌더 타깃이나 UAV를 쓰면 edge 패스 UAV 시험(+23~29 µs)이 선례이므로 탈락 가능성이 높다. 기존 채널 여유 확인이 선결 과제다.
   - ④ 품질 위험: lock이 틀리면 ghosting(FSR2가 인정, T5-20), 질감 세부를 ridge로 오검출(TSR의 한계 목록, T5-12). 선택 경로 때 겪은 1X 모양 번쩍임과 달리 jitter는 유지되므로 위험은 선 화소에 한정된다.
   - 시험 방법: 먼저 오프라인으로 검출 규칙만 적용해 플래그 화소를 PNG에 칠해 선과 질감을 구분하는지 본다. 그다음 소비 쪽만 구현해 PNG 비교. 시간은 허락을 받고 잰다.
   - 근거: T5-11, T5-20, T5-12, T5-07.
   - 6절과 관계: 6절의 얇은 선 누적 사슬(T4~TF)은 count를 별도 텍스처에 쌓아 읽었다. 이 후보는 count 없이 1비트 플래그만 쓰므로 다르지만, 플래그를 소비하는 쪽이 history 읽기를 늘리면 같은 결과가 된다.

3. **플래그 1비트를 history alpha에 지속시켜 lock 수명(= 지터 길이 2프레임)을 만든다.**
   - 바뀌는 비용 요소: 이동 구간 resolve. 상태는 history와 함께 읽히므로 별도 읽기가 없다.
   - 방향과 근거: FSR2 lock은 지터 열 길이만큼 유지되다 소멸한다(T5-11). 2-phase T2x에서는 수명이 2프레임이다. 이 길이면 count 누적(T4~TF)이 필요 없다. Filmic SMAA의 공간 대비 추적도 같은 자리를 쓴다(T5-07, 슬라이드는 저장 위치를 밝히지 않아 추정).
   - 선결 조건: history alpha가 비어 있어야 한다. SMAA T2x는 alpha에 velocity를 쓰고 FR, ERSP는 비중에 쓴다(인계 문서 4절). 비어 있지 않으면 이 후보는 막힌다.
   - ④ 품질 위험: 선이 지나간 자리에 남는 lock 잔상. 우리 규칙의 같은 위상 검사와 velocity 불일치로 lock을 죽일 수 있다(FSR2의 해제 조건과 같은 구조, T5-20).
   - 시험 방법: 2번이 효과를 보인 뒤에만. 이동 구간 시간은 ④ 및 같은 공간 SMAA 기준 A-ERSP-OV와 비교.
   - 근거: T5-11, T5-20, T5-07.

4. **ridge 화소를 ERSP 선택 집합에 포함시킨다(점검).**
   - 바뀌는 비용 요소: ERSP 경계 선택. TSCMAA는 CMAA edge 후보의 50%만 TAA 후보로 쓴다(T5-16). 우리 ERSP가 선택하는 화소 집합에 1화소 선 화소가 모두 들어가는지 확인한다. 들어 있지 않다면 선 화소가 temporal 밖에 남아 1X처럼 보일 수 있다.
   - 예상 시간: 점검 자체는 0. 보강이 필요하면 선택 판정에 edge 쌍 조건 하나를 더하는 정도라 ALU 수준(추정).
   - ④ 품질 위험: 선택 화소가 늘면 ERSP의 resolve 비용이 늘어난다(화소당 ④의 약 4.3배라는 선택 경로 사례, 인계 문서 3절).
   - 시험 방법: ERSP 선택 마스크를 기존 브랜치로 PNG에 출력해 선 화소 포함 여부 확인(오프라인).
   - 근거: T5-16, T5-04.

5. **weight 패스에서 ridge 화소의 공간 blend를 약화한다.**
   - 바뀌는 비용 요소: 공간 패스(weight). 읽기 추가 없음.
   - 방향과 근거: CMAA2는 edge가 이웃에 많을수록 blend 계수를 줄이고 단독 직선 edge는 건드리지 않는다(T5-17). Filmic SMAA는 질감 세부를 morphological 패턴으로 오인하는 것을 막는 silhouette line 검출과 local contrast suppression을 둔다(T5-07). SMAA 논문도 1x에서는 얇은 선 연결이 복원되지 않는다고 한다(T5-05). 이 방법은 선을 복원하지 못하고 선이 흐려지는 정도만 줄인다.
   - ④ 품질 위험: 1화소 단차의 계단이 더 보일 수 있다. Adaptive 1% 단계와 공존해야 한다.
   - 시험 방법: 1X에서 먼저 PNG 확인. 1X가 개선되지 않으면 ④에서도 효과가 없다.
   - 근거: T5-17, T5-07, T5-05.

6. **깊이 3x3 nearest-depth로 선 근처 velocity를 확장한다.**
   - 바뀌는 비용 요소: camera velocity 패스(이동 구간만, 정지 구간은 velocity 패스를 생략하므로 영향 없음).
   - 방향과 근거: Karis는 가장 앞 velocity로 dilate(T5-02), Salvi는 3x3의 가장 긴 velocity를 쓴다(T5-03). DLSS 문서는 놓친 선이 배경 velocity와 짝지어져 구멍이 유지되는 구조를 서술하고 conservative raster velocity를 권한다(T5-15). 우리 velocity는 깊이에서 계산하므로 선이 샘플링되지 않은 화소의 깊이는 배경이라 같은 일이 일어난다.
   - 예상 시간: 깊이 읽기가 최대 8탭 늘어난다. 읽기 하나가 약 2.5 µs이므로 Gather를 써도 이동 +5~10 µs 안팎(추정)으로 A-ERSP-OV의 여유(0.1~3.2 µs)를 넘을 가능성이 높다. 시간 기준으로는 탈락 가능성이 크다.
   - ④ 품질 위험: 전경 물체 가장자리 AA 변화.
   - 시험 방법: 1번에서 (b)가 지배적일 때만 오프라인 품질 확인.
   - 근거: T5-02, T5-03, T5-15.

시도하지 않을 것: (i) FSR2식 lock에 별도 수명 텍스처를 쓰는 방식, TSR식 coverage 이동평균 텍스처(history 읽기가 늘어 6절 얇은 선 누적 사슬과 같음), (ii) 서브샘플 G-buffer, ray, conservative 층 기반 방식(T5-04, T5-09, T5-18: 렌더러 수정과 ms 단위 비용, 후처리 SMAA 파이프라인 밖), (iii) 재질 단계 처리(hashed alpha, T5-21: 우리 선은 alpha test 형상이 아닐 가능성이 큼).

## 확인 못 한 출처

- Pedersen, "Temporal Reprojection Anti-Aliasing in INSIDE", GDC 2016: GDC Vault 세션 페이지는 열었으나(제목, 발표자, 초록만 확인) 슬라이드 PDF는 접근 거부(Access Denied)와 로그인 제한으로 못 읽음. 대신 같은 구현을 공개한 Playdead 저장소 셰이더를 T5-14로 읽었으나 발표 내용과의 대응은 확인 못 함.
- Lottes, TSSAA 블로그(2011): Filmic SMAA 슬라이드 참고문헌에 "blog post, no longer available"이라고 적혀 있고, 검색에서 원문을 찾지 못함.
- Persson, GPAA/GBAA(Humus 사이트, GPU Pro 2 "Geometric Antialiasing Methods"): humus.name은 호스팅 보안 확인 페이지만 반환되어 본문을 못 읽었고, 책 장은 서지만 검색에서 확인함. 해석적 기하 AA 계열은 T5-22(DCAA), T5-09(SRAA), T5-08(HRAA 노트의 분석적 방법 서술)로 대체.
- Guo, Chen, Dong, Tong, "Classifier Guided Temporal Supersampling for Real-time Rendering", Pacific Graphics 2022 (CGF 41(7), pp. 237–246): diglib.eg.org 연결 시간 초과로 본문을 못 열었다. 검색 결과 요약에서 "기존 temporal 방법은 얇은 형상을 휴리스틱으로 처리한다"는 내용이 있다고 보였으나 본문 확인 못 함.
- Xiao 외, "Neural Supersampling for Real-time Rendering", SIGGRAPH 2020 / ExtraSS(SIGGRAPH Asia 2023): 본문을 열지 않았다. 검색 결과에서 얇은 구조에 관한 서술을 찾지 못함.
- Epic TSR 발표(Abadie, SIGGRAPH 2022 Advances)와 TSR 셰이더 소스: 슬라이드를 찾지 못했고 소스는 열지 않음. 대신 Epic 문서 T5-12 사용.
- Unigine TAA 문서("Fix Flicker" 옵션이 얇은 밧줄, 전선에 권장됨): 검색 결과 요약만 보고 열지 않음.
- Amulet(arXiv 2608.10423, 얇은 구조 frame extrapolation): 검색 결과 요약만 보고 열지 않음. frame extrapolation이라 이 주제와 거리도 있음.
- Intel XeSS, Epic hair 관련 TAA 문서: 조사하지 않음.
- 얇은 선 깜빡임과 끊김에 대한 지각 연구: 검색에서 얇은 선 렌더링에 특화된 연구를 찾지 못했다. 나온 결과는 디스플레이 깜빡임(CFF)과 시공간 대비 민감도 일반 모델뿐이라 출처로 세지 않았다.
- Wu 외 T5-01의 원문 PDF: 10 MB 제한으로 못 읽고 HTML 판 요약으로 대체함. 수식, 그림은 못 봄.
