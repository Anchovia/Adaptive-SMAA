# 조사 공통 지침 (하위 조사원용)

연구: SMAA T2x(2-phase jitter) 기반 temporal 처리 시간을 줄이는 방법. 목표는 ④(O-T2X-R: 원본 SMAA T2x + camera/depth reprojection, DX11)와 비슷한 품질에서 temporal 처리 시간을 줄이는 것이다.
temporal 처리 시간 = velocity 패스 + resolve + temporal 때문에 늘어난 패스 시간. RTX 3060 Ti, 1920×1080에서 ④는 이동 63.5/65.8 µs, 정지 55.5/56.2 µs (camera velocity 약 25 µs, 따로 도는 resolve 31~41 µs).
resolve를 neighborhood blending 패스에 합친 FR은 이동 43.9/44.7, 정지 15.4/16.0 µs. TSCMAA를 본뜬 경계 선택 ERSP는 이동 60.6/63.7, 정지 38.8/41.6 µs로 FR보다 느리다. 이유: jitter를 켠 채 resolve를 건너뛰면 그 화소가 흔들려서, 건너뛸 화소 판정에 history를 모든 화소에서 읽어야 하고, resolve 비용 대부분이 history 읽기다.
핵심 질문: **jitter를 켠 상태에서 history를 읽지 않고도 "이 화소는 resolve가 필요 없다"고 판정하는 방법이 있는가?** (현재 프레임 정보, 이전 프레임 판정 저장, 타일 단위 판정 중 무엇을 쓰는가)

반드시 먼저 읽을 것: `C:\Users\USER\Desktop\research\Deliverables\Temporal-Handoff-20261216-ko.md` (4절 효과 확인된 요소, 5절 구조상 비용, 6절 탈락한 방향). 이 문서의 용어와 수치를 기준으로 쓴다. 이 문서는 읽기만 하고 수정하지 않는다.

## 규칙
- 구현, 빌드, 측정, 실행은 하지 않는다. 파일을 내려받아 실행하지 않는다. PDF와 웹 페이지는 읽기만 한다.
- 출처는 **실제로 열어서** 제목, 저자, 학회·연도, URL 또는 DOI를 확인한 것만 "확인함"으로 센다. 검색 결과 요약만 본 것, 본문이 안 열린 것은 "확인 못 함" 절에 따로 적는다. 저자, 연도, 수치를 지어내지 않는다. 기억에서 쓴 서지는 열어서 맞는지 확인하기 전에는 쓰지 않는다.
- 우선순위: (1) SIGGRAPH/SIGGRAPH Asia(TOG), Eurographics(CGF, STAR), EGSR, HPG, I3D, JCGT 논문 (2) SIGGRAPH Advances/Courses, GDC 발표 (3) Intel·AMD·NVIDIA 공식 문서와 공개 소스(FidelityFX, UE, Intel GameTech) (4) 블로그. 주제당 절반 이상은 (1)(2)로 채운다. 공개 소스는 raw 파일이나 GitHub 페이지를 읽기만 한다.
- 이미 다른 조사에서 다룬 출처(아래 "이전 조사" 목록)도 본문을 이번에 읽었으면 새로 센다. 본문을 읽지 못했으면 "이전 조사에 있음"으로만 표시한다.
- 요약은 자기 말로 쓴다. 직접 인용은 출처당 한 번, 15단어 미만, 따옴표와 출처 표시와 함께.
- 비용 수치는 원문에 있는 것만 적고 GPU와 해상도를 함께 적는다. 원문에 없는 µs 수치는 쓰지 않거나 "추정"이라고 표시한다.
- temporal 개선을 AA 전체 시간 대비 %로 말하지 않는다. 평이한 한국어, 사실 위주, 홍보 문구·안내 문구·변명 금지.
- **중간 결과는 scratchpad나 임시 폴더에 두지 않는다.** 이 폴더(`Docs/Temporal-Literature-Survey/`)의 자기 파일에 출처 하나 읽을 때마다 바로 덧붙여 쓴다. 출처 5개마다 `git add <자기 파일>; git commit -m "..." -- <자기 파일>`로 커밋한다(커밋 메시지 끝에 `Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>`). `index.lock` 오류가 나면 몇 초 뒤 다시 한다. 자기 파일만 커밋하고 push하지 않는다. 다른 파일은 건드리지 않는다.
- 시작할 때 자기 파일이 이미 있으면 읽고, 있는 출처는 건너뛰고 이어서 쓴다.

## 파일 형식
파일 맨 위에 주제 이름과 한 줄 범위. 출처마다 아래 형식으로 쓴다(번호는 `T<주제번호>-<순번>`).

```
### T1-03 Karis, "High Quality Temporal Supersampling", SIGGRAPH 2014 Advances in Real-Time Rendering
- 서지: 저자 / 제목 / 학회·연도 / URL 또는 DOI
- 종류: 논문 | 발표 | 문서 | 소스 | 블로그
- 확인 범위: 본문 전체 | 일부(어디) | 슬라이드 전체 | 소스 파일(경로)
- 핵심: 2~3문장, 자기 말로
- 비용 정보: 원문의 수치(GPU, 해상도 포함) 또는 "원문에 없음"
- 우리 파이프라인과의 관계: 어느 비용 요소(velocity / resolve / 추가 neighborhood 작업)에 닿는지, 이동/정지 구간
- 이미 시험했는지: 인계 문서 4절·6절의 항목(브랜치명)과 겹치면 표시, 아니면 "아니오"
- 이전 조사: 있음(어느 조사) | 없음
```

파일 끝에 두 절을 둔다.
1. `## 이 주제의 후보 아이디어`: 아이디어마다 (바뀌는 비용 요소와 이동/정지 구간, 예상 방향과 근거, ④ 품질 위험, 시험 방법, 근거 출처 번호). µs 추정은 우리 측정(화면 전체 texel 읽기 약 2.5 µs, 빈 compute 패스 약 51 µs, edge 패스 UAV 쓰기 +23~29 µs, camera velocity 패스 약 25 µs)을 근거로 하고 추정이라고 밝힌다. 인계 문서 6절에서 이미 탈락한 방향과 같으면 쓰지 않거나 "6절과 같음"으로 표시한다.
2. `## 확인 못 한 출처`: 시도했으나 열지 못했거나 본문을 못 읽은 것과 이유.
(주제 3은 `## 핵심 질문에 대한 답`도 추가: 위 핵심 질문에 문헌이 주는 답을 출처 번호와 함께.)

## 이전 조사(이미 서지는 확인됨, 본문은 대부분 안 읽음)
Nah 외 AXAA (SIGGRAPH 2016 Posters); Marrs 외 Adaptive Temporal Antialiasing (HPG 2018, 일부만 읽음); Yang·Liu·Salvi TAA STAR (CGF 2020, 본문 미확인); Jimenez 외 SMAA (CGF 2012); Strugar·Lake CMAA2 (Intel); Intel TSCMAA code sample; Reshetov MLAA (HPG 2009, 본문 미확인); Yang 외 Visually Lossless Content and Motion Adaptive Shading in Games (I3D 2019, 초록만); Ikkala 외 k-DOP clipping (SIGGRAPH Asia 2024 TC); Herveau 외 Minimal CNN TAA (HPG 2023); Zeng 외 Temporally Reliable Motion Vectors (CGF 2021); Schied 외 A-SVGF (HPG 2018); Xiao 외 Neural Supersampling (TOG 2020); ExtraSS, Mob-FGSR, FuseSR 등 신경망 업샘플링; Lottes FXAA.
이것들은 본문을 읽었으면 센다.

## 완료 보고
마지막 메시지에 확인한 출처 수, 확인 못 한 출처 수, 파일 경로, 마지막 커밋 해시, 가장 쓸 만한 아이디어 3개를 한 줄씩 적는다.
