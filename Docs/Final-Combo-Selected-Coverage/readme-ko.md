# 최종 조합의 선택 화소 비율 직접 측정

> **최신 결과 기준 문서는 이 문서가 아니다.** Adaptive SMAA(1% 단계), 선택 경로 + (c') Cross5, 최종 조합(A+선택 경로+Cross5)의 최신 품질·시간·구현·결정 상태는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(2026-12-12, 작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

브랜치 `validation/final-combo-selected-coverage`는 `experiment/adaptive-selected-cross5`의 문서 커밋 `4a26f7c` 위에 진단 하나를 더했다. 2026-12-12에 측정했다. 렌더링 결과와 기존 mode는 바꾸지 않았다.

## 질문

기준 문서 3.2절은 Minecraft에서 선택 resolve의 시간 절감이 없는 이유를 "edge 화소가 56~60%"라고 설명했다. Bistro는 "약 12%"라고 적었다. 이 비율이 선택 경로가 실제로 resolve하는 화소인지 확인했다.

## 출처 확인

두 비율은 영역별 PSNR 분석(`D:/SMAAResearchCaptures/c28/analysis/region-psnr`)의 edge 영역 비율이다. 그 분석은 O-1X나 supersample 기준 영상에서 Rec.709 luma의 4방향 이웃 차이가 12.75(8-bit) 이상인 곳을 3×3으로 넓혀 edge 영역으로 잡았다. 화질 차이가 어느 영역에서 나오는지 보려는 mask이고, 선택 경로의 stencil과는 정의가 다르다. 선택 경로는 현재 프레임의 SMAA 1차 pass raw edge와 camera 재투영한 이전 프레임 raw edge(깊이 검사 포함)를 stencil에 표시하고 그 화소만 resolve한다.

## 방법

`vaSMAAWrapperDX11::Draw`의 `SR_Resolve` 범위에서 선택 resolve draw를 occlusion query와 pipeline-statistics query로 감쌌다. resolve는 stencil 검사를 하는 전체 화면 draw 하나이므로 통과한 sample 수가 resolve한 화소 수다. 진단은 기본 Off이고 `SetSelectedCoverageQuery(true)`일 때만 query를 만든다. CPU가 결과를 기다리므로 시간 측정에는 쓰지 않는다.

하니스 `ColorBlendOptimization.inl`에 `CoverageCapture` 단계(`-smaaColorBlendOptimizationCoverageCapture <scene> <output>`)를 더했다. Capture와 같은 timeline(Ultra, fixed 60 Hz, warm-up 60, 정지 60 / 이동 120 / 정지 60프레임)을 한 번 돌고 PNG는 쓰지 않는다. 선택 경로 네 mode(Original/Adaptive, Cross5 유무)만 돈다. 프레임마다 `coverage,mode,frame,selected_pixels,selected_percent,ps_invocations` 행을 남긴다.

실행은 `Tools/SMAA/run_color_blend_preservation.ps1 -Harness Optimization -Phase CoverageCapture`로 장면마다 독립 clean process에서 했다. 1920×1061 숨김 창, RTX 3060 Ti, 드라이버 621.24다. 실행 전후 CMAA2 프로세스는 0개였다.

| 장면 | git head | 실행 파일 SHA-256 | 보고서 | 보고서 SHA-256 |
|---|---|---|---|---|
| Bistro | `78bd39a` | `51773C235633A58B…` | `20261212_152103` | `AFF31D1A32BD5EFC…` |
| Minecraft | `9aec20b` | `DC41EEF35962E1D5…` | `20261212_154243` | `3BA29471FDF41BAB…` |

Minecraft 첫 실행(`20261212_152118`, `78bd39a`)은 20분 timeout으로 종료됐고 보고서가 남지 않았다. 로그는 장면 로드와 material shader 재컴파일 직후에서 끊겼다. 원인은 확인하지 못했다. query 결과를 무한히 기다리는 루프가 원인일 수 있어서 `9aec20b`에서 대기를 2초로 제한하고, 제한을 넘으면 -2와 로그를 남기게 고쳤다. 다시 돈 실행은 정상 종료했고 -2나 로그 오류는 없었다. 결과가 준비된 경우의 값은 두 커밋에서 같다. 첫 실행의 부분 결과는 쓰지 않았다.

## 결과

두 장면 모두 960행이 모두 기록됐고 Aggregate PASS다. occlusion query 값과 PSInvocations는 모든 프레임에서 같았다. 네 mode의 값도 프레임마다 같았다. Adaptive는 탐색 길이만 바꾸고 Cross5는 resolve 안의 비중만 바꾸므로 선택 범위는 같아야 하고, 측정도 그랬다.

| 장면 | 정지 f0–59 | 이동 f60–179 (최대, frame) | 정지 f180–239 | 240프레임 평균 | 평균 화소 수 |
|---|---:|---:|---:|---:|---:|
| Bistro | 2.46% | 3.35% (3.56%, f178) | 2.77% | 2.98% | 60,679 |
| Minecraft | 6.46% | 25.86% (32.09%, f129) | 21.66% | 19.96% | 406,541 |

Minecraft는 이동이 시작되면 f70 11.6%, f90 22.2%, f120 31.7%로 늘고 f130 무렵 최대가 된다. 이동 뒤 정지 구간은 카메라가 시작 위치와 다른 곳을 보고 있어 21.6%로 시작 정지 구간(6.5%)보다 높다. 프레임별 값은 `coverage-frames.csv`, 구간 요약은 `coverage-summary.json`에 있다.

기준 문서의 "Bistro 약 12%, Minecraft 56~60%"는 실제 선택 비율의 약 4배, 약 3배였다.

## resolve 시간과의 관계

정식 시간 측정(2026-11-21, 1920×1080 전체 화면, 4,800프레임×6회, `validation/adaptive-selected-cross5-formal-timing`)은 같은 240프레임 timeline을 반복하므로 240프레임 평균 비율이 resolve 평균 시간에 대응한다. 해상도가 조금 달라 비율로 비교했다.

두 장면의 resolve 시간과 평균 비율로 "고정 비용 + 화소당 비용"을 맞췄다. 두 장면의 화소당 비용이 같다고 가정한 두 점 추정이다.

| 구성 | Bistro resolve | Minecraft resolve | 고정 비용 | 화면 1%당 | 화소당 비용, ④ 대비 | ④와 같아지는 선택 비율 |
|---|---:|---:|---:|---:|---:|---:|
| A+선택 경로 | 8.28 µs | 28.79 µs | 4.7 µs | 1.21 µs | 약 3.5배 | 약 25.2% |
| A+선택 경로+Cross5 (최종) | 10.20 µs | 35.57 µs | 5.8 µs | 1.49 µs | 약 4.3배 | 약 19.7% |
| ④ O-T2X-R (화면 전체) | 34.01 µs | 35.11 µs | | 0.35 µs | 1배 | |

선택 resolve는 화소 하나에 현재 색, velocity, Catmull-Rom history 5-tap, Cross5 이전 velocity 5개를 읽고 sRGB 변환을 pow로 직접 계산한 뒤 제곱 혼합한다. ④ resolve는 현재 색, velocity, 이전 색 하나를 읽고 lerp만 한다. 그래서 화소당 비용이 몇 배 크다. Bistro는 선택 비율이 3%라 이 차이가 드러나지 않는다. Minecraft 평균 19.96%는 최종 조합의 손익분기점과 거의 같아서 resolve 시간이 ④와 비슷하다(+0.45 µs). Cross5가 없을 때는 손익분기점이 25% 근처라 ④보다 6.3 µs 짧았다.

이동 구간만 보면 Minecraft 선택 비율이 평균 26%, 최대 32%라서 최종 조합의 선택 resolve는 ④보다 길 것으로 추정한다. 정지 시작 구간(6.5%)에서는 짧다. 구간별 시간은 재지 않았다.

## 해석과 다음 판단

- Minecraft에서 선택 경로가 시간을 줄이려면 선택 화소 수보다 화소당 비용이 문제다. pow 기반 sRGB 변환, history 5-tap, Cross5의 5회 Load가 후보다. 어느 쪽이 큰지는 재지 않았다.
- 고정 비용 약 5 µs는 stencil 검사를 하는 전체 화면 draw가 모든 화소를 rasterize하는 비용으로 보인다. 두 점 추정이라 확정하지 않는다.
- 이 측정은 시간 측정이 아니다. 새 시간 측정은 하지 않았다.

## 바뀐 파일

- `Projects/CMAA2/SMAA/vaSMAAWrapper.h`, `vaSMAAWrapperDX11.cpp`: 기본 Off인 선택 화소 query 진단, 2초 대기 제한
- `Projects/CMAA2/ColorBlendOptimization.inl`: `CoverageCapture` 단계
- `Tools/SMAA/run_color_blend_preservation.ps1`: `CoverageCapture` 단계 허용
- 이 폴더: `readme-ko.md`, `coverage-frames.csv`, `coverage-summary.json`
