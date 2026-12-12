# 정지 구간 교체(Swap)와 같은 위상 색 비교(Strict) 정리 브랜치

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(2026-12-12, 작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. 최종 조합(A+선택 경로+Cross5)의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

브랜치 `tooling/still-phase-strict-minimal`은 `tooling/adaptive-selected-cross5-minimal`의 `ccca7b5`(최종 조합 정리 브랜치 `60bae94`에 기준 문서 안내만 더한 커밋)에서 분기했다. 실험 브랜치 `experiment/still-t2x-replace-phase-color`(`2094a9b`)의 Swap과 Strict에 필요한 코드만 최종 조합 정리 브랜치 위에 옮긴 정리 구현이다. 2026-12-12에 만들었고 push하지 않았다. `-R`은 계속 camera/depth reprojection만 뜻한다.

## 관련 브랜치

| 브랜치 | 끝 커밋(작성 시점) | 이 브랜치와의 관계 |
|---|---|---|
| `tooling/adaptive-selected-cross5-minimal` | `ccca7b5` | 이 브랜치의 기반이다. 최종 조합 정리 구현이다. |
| `experiment/still-t2x-replace-phase-color` | `2094a9b` | Strict, Warm, Guard 실험이다. 출력 비교 대상이고 하니스 장면 코드와 실행 스크립트를 가져왔다. |
| `experiment/still-t2x-replace` | `633880c` | Swap 실험이다. |
| `experiment/still-jitter-t2x-stage-immediate` | `771f5a4` | 지터를 그 프레임의 카메라로 바로 정하는 방식(Now2)이다. |
| `experiment/adaptive-selected-cross5` | `4a26f7c` | 최종 조합 결합 브랜치다. |

## 넣은 것

| 커밋 | 내용 |
|---|---|
| `5d92da2` | 렌더러. 아래에 설명한다. 앱(`CMAA2Sample.cpp`)에는 지터를 읽기 전에 `PrepareStillJitter`를 부르는 한 줄만 더했다. |
| `0aa7068` | 하니스, FXC 검사, 줄 수. 하니스는 ④, 최종 조합, 최종 조합+Swap, 최종 조합+Strict 네 mode를 실험 브랜치와 같은 이름으로 캡처하고 잰다. 합성 장면(thin-lines, object-motion, combined)과 그 장면의 SS-Reference 캡처, 실행 스크립트는 실험 브랜치 것을 그대로 가져왔다. |

렌더러에 넣은 것은 다음과 같다.

- 정지 판단. 지터를 읽기 전에 그 프레임의 지터 없는 viewProj를 직전 프레임과 원소별 상대 오차 1e-6으로 비교해 같은 프레임이 연달아 몇 번인지 센다. 두 번째 정지 프레임부터 짝 지터(±0.25)를 켠다(Now2).
- velocity 생략. 카메라가 직전 프레임과 같으면 camera velocity 패스를 건너뛴다. velocity 텍스처는 한 번만 0으로 지우고, Cross5 맞바꿈과 함께 '0으로 지워짐' 표시도 맞바꾼다.
- Swap. 지터가 켜진 프레임은 T2X 공간 처리를 쓰고, 이웃 패스가 history에 현재와 직전 공간 결과의 반반 섞음을 바로 쓴다(`SelectedNeighborhoodStillT2XPS`). 선택 resolve는 돌지 않는다.
- Strict. 공간 결과를 텍스처 세 장으로 돌려 쓴다. 교체한 프레임이 세 번째부터면 t와 t−2, t−1과 t−3(직전 프레임이 공간 결과의 알파에 남긴 표시)을 sRGB 1.5/255로 비교해 어느 쪽이든 바뀐 화소는 섞지 않는다(`SelectedNeighborhoodStillPhasePS`). 첫 두 교체 프레임은 비교 없이 섞지 않는다(`SelectedNeighborhoodStillPhaseUncheckedPS`).
- 스위치 `SetStillReplace(replace, phaseCheck)`. 값이 바뀌면 history를 지운다. 선택 경로와 Cross5가 켜져 있어야 하고 19번(velocity를 edge 패스에서 계산)과는 함께 쓰지 못한다. 조건이 맞지 않으면 오류를 내고 그리지 않는다.

실험 브랜치에 있던 다음 것은 넣지 않았다. 지연 판단(다음 프레임에 지터 결정), 별도 stage 패스와 그 clamp 판(`SelectedStillT2XStagePS`, `SelectedStillT2XStageClampPS`), 움직임 막기, Warm, Guard와 그 진입점, 불일치 화소 집계, 진단 보기다. 셰이더는 Strict 매크로에서 FORCE와 RANGE 인자를 뺐을 뿐 식은 같다.

## 셰이더 검사

`Tools/SMAA/audit_still_phase_strict_minimal_shaders.py`로 FXC 바이트를 비교했다(`fxc-audit.json`). Original과 Adaptive × 프리셋 4개로 컴파일했다.

| 비교 | 결과 |
|---|---|
| 기반 `ccca7b5`에 있던 진입점(SMAA 11개는 reprojection 유무, 선택 경로 12개는 reprojection만) | 272/272 같음 |
| 새 진입점 3개와 실험 브랜치 `2094a9b`의 같은 이름 진입점(reprojection 유무) | 48/48 같음 |

Release x64 빌드의 경고는 기존 두 개(C4834, C4100)와 PDB 형식 레코드 경고(LNK4020)뿐이었다.

## 출력 검증

이 브랜치의 실행 파일(SHA-256 `C0FE5A0C…4C672D8`, 렌더러 소스와 하니스는 커밋 `0aa7068`과 같음)로 장면마다 독립 clean process에서 캡처했다. 조건은 실험 브랜치와 같다(Ultra, fixed 60 Hz, 정지 60 / 이동 120 / 정지 60프레임, warm-up 60, 1920×1061 숨김 창). 출력 폴더는 `C:\SMAA38\sm`이다.

| 레이블 | 장면 | 보고서 | 프레임 검사 | 결과 |
|---|---|---|---|---|
| `smb` | Bistro | `20261212_212100` | 960/960 PASS | PASS (21:20–21:22) |
| `smm` | Minecraft | `20261212_212252` | 960/960 PASS | PASS (21:22–21:24) |
| `smo` | object-motion | `20261212_212439` | 1,200/1,200 PASS | PASS (21:24–21:26) |

실행 전마다 CMAA2 0개를 확인했고 끝난 뒤 남은 CMAA2도 0개였다. 프레임 검사는 화소 대신 경로를 본다. Swap과 Strict는 velocity 생략이 Bistro·Minecraft 정지 구간(위상 1~60, 181~239)과 object-motion 모든 프레임(위상 0 제외)에서만 일어나야 하고, 교체는 그 가운데 두 번째 정지 프레임부터, Strict의 비교 판은 교체 세 번째 프레임부터 써야 한다. 모든 프레임이 그대로였다.

PNG는 SHA-256으로 실험 브랜치 캡처(`C:\SMAA38\gb`, `gm`, `go`, 보고서 `20261212_200258`, `20261212_200607`, `20261212_200920`)와 비교했다.

| mode | Bistro | Minecraft | object-motion |
|---|---:|---:|---:|
| ④ O-T2X-R | 240/240 | 240/240 | 240/240 |
| 최종 조합 | 240/240 | 240/240 | 240/240 |
| 최종 조합+Swap | 240/240 | 240/240 | 240/240 |
| 최종 조합+Strict | 240/240 | 240/240 | 240/240 |
| SS-Reference | | | 240/240 |

모두 같았다. 정리 브랜치의 Swap과 Strict 출력은 실험 브랜치와 바이트 단위로 같다. 이 분석 PC는 메모리 오류 기록이 있어 '다름' 판정은 다시 읽어 확인하기로 했지만 이번에는 다른 파일이 없었다.

## 줄 수

SMAA 폴더의 .cpp .h .inl .hlsl .hlsli 변경을 `git diff -w --ignore-blank-lines`로 셌다(`Tools/SMAA/count_smaa_lines.py`, 결과 `line-counts.json`). 코드 줄은 추가된 줄 가운데 빈 줄과 주석을 뺀 줄이다. 앱 파일의 한 줄 호출은 SMAA 폴더 밖이라 세지 않았다.

| 비교 | 추가 | 삭제 | 코드 줄 | 셰이더 코드 | C++ 코드 |
|---|---:|---:|---:|---:|---:|
| 최종 조합 정리 브랜치(`ccca7b5`) 대비 | 191 | 10 | 158 | 29 | 129 |
| 선택 경로 기준선(`b6c3ebc`) 대비 | 351 | 42 | 291 | 118 | 173 |
| 원본 SMAA(`ee0020d`) 대비 | 874 | 81 | 708 | 239 | 469 |

최종 조합은 선택 경로 기준선 대비 133줄, 원본 SMAA 대비 560줄이었다. Swap과 Strict를 더하면 그 위에 158줄이 붙는다. 대부분은 `vaSMAAWrapperDX11.cpp`의 정지 판단, velocity 생략, 공간 결과 텍스처 관리(92줄)다.
