# 최종 SMAA 데모 Temporal 선택 검증

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(2026-12-13, 작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. Adaptive SMAA와 temporal 구성의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

브랜치

- `validation/final-smaa-demo-temporal-select` (이 문서, `validation/final-smaa-demo-equivalence` 978d7e0 위)
- `experiment/final-smaa-demo-temporal-select` 395c8bd (검증 대상, `baseline/final-smaa-demo` d5b6396에서 시작)
- `baseline/final-smaa-demo` d5b6396 (목록 항목 두 개로 고르던 기준선)
- `experiment/still-phase-depth-pingpong` 1227773 (개선한 temporal의 비교 캡처를 만든 연구 브랜치, 방식 이름 DepthEarly P)
- `tooling/adaptive-selected-cross5-minimal` 60bae94 (비교 캡처 c29를 만든 정리 브랜치)
- `experiment/selected-temporal-reprojection-off` db30281 (재투영 없는 T2x의 비교 캡처 c23을 만든 11월 브랜치)
- `origin/baseline/original-smaa` ee0020d (원본 CMAA2 데모)

검증 대상은 공간 처리(`SMAA`, `SMAA Adaptive`)와 Temporal(끔, `T2x`, `T2x-R`, `Improved`)을 따로 고르게 바꾼 데모다. 이 브랜치는 검증 대상의 두 커밋을 그대로 가져오고(6c7fbc7, 97ae3f4) harness를 새 구성에 맞게 고쳤다. 시간 측정(Smoke, Benchmark)은 하지 않았다.

## 확인한 것

| 조합 | 비교 대상 | 결과 |
|---|---|---|
| `SMAA`, Temporal 끔 (프리셋 네 개) | c29의 SMAA 1x | 두 장면 모두 4 × 240/240 같음 |
| `SMAA Adaptive`, Temporal 끔 (프리셋 네 개) | c29의 Adaptive 1x | 두 장면 모두 4 × 240/240 같음 |
| `SMAA` + `T2x` | c23의 O-T2X (2026-11-11) | 두 장면 모두 240/240 같음 |
| `SMAA` + `T2x-R` (④) | c29와 연구 캡처(2026-12-13)의 O-T2X-R | 두 장면 모두 240/240, 240/240 같음 |
| `SMAA Adaptive` + `T2x-R` | c29의 A-T2X-R | 두 장면 모두 240/240 같음 |
| `SMAA Adaptive` + `Improved` (Ultra) | 1227773의 DepthEarly P, DepthEarly | 두 장면 모두 240/240, 240/240 같음 |
| `SMAA Adaptive` + `Improved` (High, Medium, Low) | 0, 1프레임을 같은 프리셋의 Adaptive 1x와 비교 | 두 장면 모두 2/2 같음 |
| `SMAA Adaptive` + `T2x` | 기준 캡처 없음 | 정지 119프레임이 같은 실행의 `SMAA Adaptive` + `T2x-R`과 같음(아래) |
| `SMAA` + `Improved` | 기준 캡처 없음 | 0, 1프레임이 SMAA 1x와 같음. 나머지는 아래 |

그 밖에 확인한 것은 다음과 같다.

| 항목 | 방법 | 결과 |
|---|---|---|
| Release x64 빌드 | MSBuild `CMAA2.sln`, Release x64 | 395c8bd와 이 브랜치 모두 빌드 성공 |
| 셰이더 바이트 | `Tools/Validation/audit_improved_smaa_demo_shaders.py`, FXC 10.0.26100.0, 데모와 같은 매크로 | 249/249 같음. 셰이더 파일은 d5b6396과 같고 기준선에서 본 125개에 124개를 더했다(아래) |
| 프레임별 상태 | harness가 프레임마다 velocity 생략, jitter, 교체 판정 종류를 기록 | 두 보고서 모두 FAIL 행 0 |
| 실제 데모 화면과 실행 중 전환 | UI를 켠 창에서 Temporal 설정을 다섯 번 바꾸며 표시 화면과 상태 저장 | 아래 |

새 PNG는 모두 청크 CRC 검사를 통과했다. GPU 드라이버는 621.24였다.

## 캡처 조건

harness(`Projects/CMAA2/ImprovedSmaaValidation.inl`)는 기준선 검증과 같은 타임라인을 쓴다. 고정 60 Hz, 1920×1061 숨김 창, 자동 노출 즉시 적응, UI 숨김이다. mode마다 SMAA 자원과 history를 새로 만들고 flythrough play time 2.0에서 60프레임 warm-up을 한다. 그다음 240프레임(정지 60, 이동 120, 정지 60)을 저장하고 0프레임에서 history를 다시 초기화한다.

mode는 17개다.

| mode | AA 목록 | Temporal | 프리셋 |
|---|---|---|---|
| O-1X, O-High, O-Medium, O-Low | `SMAA` | 끔 | 네 개 |
| A-1X, A-High, A-Medium, A-Low | `SMAA Adaptive` | 끔 | 네 개 |
| O-T2X, O-T2X-R, O-SEL | `SMAA` | `T2x`, `T2x-R`, `Improved` | Ultra |
| A-T2X, A-T2X-R, A-SEL | `SMAA Adaptive` | `T2x`, `T2x-R`, `Improved` | Ultra |
| A-SEL-High, A-SEL-Medium, A-SEL-Low | `SMAA Adaptive` | `Improved` | 나머지 세 개 |

| 실행 | 내용 | git head | 결과 |
|---|---|---|---|
| cap2-bistro | Bistro 캡처 | 97ae3f4(작업 트리 변경 없음) | PASS, 보고서 `20261213_070911` |
| cap2-minecraft | Minecraft 캡처 | 97ae3f4 | PASS, 보고서 `20261213_071718` |
| screens2-bistro, screens2-minecraft | UI 화면과 실행 중 전환 | 97ae3f4 | PASS |
| cap-b, cap-m | method 이름을 줄이기 전 빌드의 캡처 | 83ee3b9 | PASS, 보고서 `20261213_064442`, `20261213_065253` |
| screens-bistro, screens-minecraft | method 이름을 줄이기 전 빌드의 UI 화면 | ae6e534 | PASS |

이 문서의 결과는 97ae3f4 빌드(실행 파일 SHA-256 AFFE3D30…)의 것이다. 83ee3b9 빌드의 캡처는 97ae3f4 빌드의 캡처와 두 장면 모두 17 × 240 PNG가 전부 같았다. 캡처는 `D:/SMAAResearchCaptures/c40/`에 있다.

각 실행은 `Tools/Validation/run_improved_smaa_validation.ps1`로 CMAA2 프로세스 0개, GPU P8, 60초 이상 입력 없음을 확인한 뒤 독립 프로세스 하나로 돌렸고 끝난 뒤 남은 CMAA2 프로세스는 0개였다. 시작 직후 종료(0xC0000409)는 이번 실행들에서 나오지 않았다.

비교에 쓴 캡처는 다음과 같다.

| 이름 | 경로 |
|---|---|
| c29 temporal | `D:/SMAAResearchCaptures/c29/acm/capture/{bistro/20261120_234106, minecraft/20261120_234452}` |
| c29 1x | `D:/SMAAResearchCaptures/c29/acm-1x/spatial/{bistro/20261120_234822, minecraft/20261120_235212}` |
| 연구 캡처 | `C:/SMAA38/ms/msb/capture/bistro/20261213_032425`, `C:/SMAA38/ms/msm/capture/minecraft/20261213_032836` |
| c23 | `D:/SMAAResearchCaptures/c23-reprojection-off-20261111/c23-b/capture/{bistro/20261111_192157, minecraft/20261111_192626}` |

c23은 같은 타임라인으로 찍은 11월 캡처다. c23의 O-T2X-R은 c29의 O-T2X-R과 240/240 같다(Bistro에서 확인). c23의 A-T2X, A-T2X-R은 Adaptive 단계가 지금과 달라 비교에 쓰지 않았다.

## 프레임별 상태

| mode | velocity 생략 | jitter | depth 판정 | 색 판정 |
|---|---:|---:|---:|---:|
| Temporal 끔 여덟 개 | 0 | 0 | 0 | 0 |
| O-T2X, O-T2X-R, A-T2X, A-T2X-R | 0 | 240 | 0 | 0 |
| O-SEL, A-SEL과 프리셋 세 개 | 119 | 117 | 4 | 113 |

두 장면이 같다. `T2x`, `T2x-R`은 warm-up을 포함한 모든 프레임에 jitter가 들어갔다. `Improved`는 기준선의 `SMAA Adaptive + Temporal`과 같은 수이고 공간 처리가 `SMAA`여도 같다.

## 기준 캡처가 없는 두 조합

`SMAA Adaptive` + `T2x`

- 카메라가 서 있으면 속도가 0이라 `T2x`와 `T2x-R`의 결과가 같아야 한다. 같은 실행의 A-T2X와 A-T2X-R은 0~60프레임 61/61, 181~239프레임 58/59가 같았고 이동 구간 120프레임과 멈춘 첫 프레임(181)만 달랐다. O-T2X와 O-T2X-R도 똑같은 프레임에서 같고 달랐다. A-T2X-R은 c29와 같으므로 A-T2X의 정지 119프레임은 간접적으로 c29와 같다.
- 이동 구간 120프레임과 181프레임은 비교할 기준이 없다. 원본 프레임만 확인했다.

`SMAA` + `Improved`

- 0, 1프레임은 jitter와 교체가 시작되기 전이라 SMAA 1x(c29 O-1X)와 같아야 하고 두 장면 모두 2/2 같았다.
- c29에는 정지 구간 처리가 없는 원본 탐색 + 선택 경로 + Cross5 캡처가 있다. O-SEL과 그 캡처의 차이는 A-SEL과 c29 최종 조합의 차이와 같은 모양이었다.

| 장면 | 프레임 | A-SEL과 c29 최종 조합 | O-SEL과 c29 원본 탐색 + 선택 + Cross5 |
|---|---:|---|---|
| Bistro | 61 | 50,620화소, 최대 128 | 51,487화소, 최대 128 |
| Bistro | 70 | 6,571화소, 최대 16 | 6,571화소, 최대 16 |
| Bistro | 120 | 22화소, 최대 2 | 18화소, 최대 2 |
| Bistro | 181 | 0 | 0 |
| Minecraft | 61 | 140,769화소, 최대 101 | 140,821화소, 최대 101 |
| Minecraft | 70 | 27,669화소, 최대 10 | 27,669화소, 최대 10 |
| Minecraft | 120 | 5화소, 최대 1 | 0 |
| Minecraft | 181 | 0 | 0 |

  정지 구간 처리가 남긴 history 차이가 이동을 시작하면서 줄어들고 멈춘 첫 프레임(181)에서는 두 쪽 모두 정지 구간 처리가 없는 캡처와 같다. 이동 구간에서 완전히 같은 프레임은 A-SEL이 Bistro 0, Minecraft 48이고 O-SEL이 Bistro 0, Minecraft 68이었다.
- 정지 구간(2~60, 182~239)의 화면은 비교할 기준이 없다. 프레임별 상태가 A-SEL과 같다는 것과 원본 프레임만 확인했다.

같은 Temporal에서 `SMAA Adaptive`와 `SMAA`의 차이는 네 Temporal 설정에서 비슷한 크기였다(30, 120, 183, 230프레임).

| 장면 | Temporal | 다른 화소 | 8/255를 넘는 화소 | 최대 |
|---|---|---:|---:|---:|
| Bistro | 끔 | 7,452~8,913 | 228~350 | 18~45 |
| Bistro | `T2x` | 10,910~13,623 | 96~244 | 19~30 |
| Bistro | `T2x-R` | 11,416~13,623 | 96~281 | 19~32 |
| Bistro | `Improved` | 10,922~13,695 | 99~138 | 19~26 |
| Minecraft | 끔 | 1,331~10,213 | 157~1,080 | 38~89 |
| Minecraft | `T2x` | 1,999~16,762 | 185~1,211 | 46~72 |
| Minecraft | `T2x-R` | 1,999~16,360 | 185~1,355 | 46~72 |
| Minecraft | `Improved` | 2,057~20,090 | 187~1,073 | 46~89 |

## 원본 프레임 확인

여덟 조합의 Ultra 원본 PNG를 nearest 4배로 나란히 봤다(Bistro x=897 y=420 150×90의 30, 120, 230프레임, Minecraft x=880 y=470 150×90의 120, 183, 230프레임). jitter와 subsample 조건은 mode마다 다르다(`T2x` 두 방식은 매 프레임 jitter, `Improved`는 정지 프레임만 jitter, 끔은 없음).

- 여덟 조합 모두 깨진 화소나 이상한 색은 없었다. `SMAA Adaptive` 쪽 네 장은 `SMAA` 쪽 네 장과 눈으로 구별되지 않았다.
- Minecraft 120프레임(이동 중)에서 벽돌 이음매는 `T2x`와 `T2x-R`에서 가로 세로 모두 이어져 보였다. Temporal을 끄면 가로 이음매가 보이지 않았고 `Improved`에서는 세로 이음매 하나가 흐리게 보이고 가로 이음매는 거의 보이지 않았다. 기준선 문서에 적힌 이동 중 이음매 약화와 같은 현상이며 공간 처리가 `SMAA`여도 `SMAA Adaptive`여도 같았다.
- 정지 프레임(183, 230)에서는 Temporal을 켠 여섯 조합 모두 이음매가 이어져 보였다.

이 확인은 정지 프레임을 본 것이다. 연속 재생은 보지 않았다.

## 실제 데모 화면과 실행 중 전환

`-improvedSmaaScreens`는 AutoBench 없이 시작 때 `SMAA Adaptive`를 고르고 Temporal을 켠 뒤 `Improved`로 둔다. Play animation을 켜고 300, 330, 360번째 프레임의 표시 화면을 UI와 함께 저장한다. 400프레임에서 카메라를 멈추고 520~523, 6000~6003프레임을 저장한다. 그다음 Temporal 설정을 다섯 번 바꾸고 바꾼 지 30프레임 뒤의 화면과 상태를 저장한다. 설정을 바꾸는 방법은 패널이나 `T`, `R` 키가 하는 것과 같다(설정 값을 직접 바꾼다).

| 순서 | 설정 | Adaptive | temporal | jitter | velocity 생략 | 판정 | history 표시 |
|---|---|---:|---:|---:|---:|---:|---:|
| 1 | `SMAA Adaptive` + `T2x` | 1 | 1 | 1 | 0 | 0 | 0 |
| 2 | `SMAA Adaptive` + `T2x-R` | 1 | 1 | 1 | 0 | 0 | 0 |
| 3 | `SMAA Adaptive`, Temporal 끔 | 1 | 0 | 0 | 0 | 0 | 0 |
| 4 | `SMAA` + `Improved`, 카메라 정지 | 0 | 1 | 1 | 1 | 색 판정 | 1 |
| 5 | `SMAA` + `T2x-R`, 카메라 이동 | 0 | 1 | 1 | 0 | 0 | 0 |

두 장면 모두 다섯 상태가 기대와 같았고 실행은 정상 종료했다. 실행 중에 Temporal을 바꿔도 temporal 텍스처를 새로 만들고 이어서 돈다. 정지 프레임 8장은 기준선과 같이 velocity 생략, jitter 적용, 색 판정 상태였다.

저장한 화면에서 확인한 것은 다음과 같다.

- AA option 목록의 마지막 항목은 `SMAA Adaptive`이고 `SMAA Adaptive + Temporal`은 없다.
- SMAA 패널에 Quality preset 아래로 Temporal 체크박스와 Temporal method 콤보가 보인다. Temporal을 끄면 콤보가 사라진다.
- method 이름은 처음에 `T2x Reprojected`, `Selected + Cross5`로 넣었는데 콤보 폭에서 잘려 보였다. `T2x-R`, `Improved`로 줄인 뒤에는 잘리지 않았다(395c8bd).

`T`, `R` 키는 키 입력을 넣어 시험하지 않았다. 키가 바꾸는 설정 값을 직접 바꿔 시험했다.

## 셰이더 감사

셰이더 파일 네 개는 d5b6396과 같다. 새로 쓰이는 매크로 조합을 더해 249개를 비교했고 모두 같았다(`fxc-audit.json`).

| 묶음 | 수 | 비교 대상 |
|---|---:|---|
| 원본 SMAA | 44 | ee0020d |
| Adaptive와 선택 경로 | 72 | 1227773 |
| 정지 구간 진입점 | 8 | 1227773 |
| 카메라 속도 | 1 | 1227773 |
| `T2x-R`, 원본 탐색 (SMAA_REPROJECTION) | 44 | ee0020d |
| `T2x-R`, Adaptive 탐색 | 44 | 1227773 |
| 원본 탐색 위의 선택 경로와 정지 구간 | 36 | 1227773 |

## 확인하지 못한 것

- `SMAA Adaptive` + `T2x`의 이동 구간과 `SMAA` + `Improved`의 정지 구간 화면은 바이트로 비교할 기준이 없다.
- 연속 재생에서의 품질은 보지 않았다. 여덟 조합의 품질을 서로 비교한 것도 아니다.
- 시간은 재지 않았다.
- `T`, `R` 키 입력과 마우스로 패널을 누르는 동작은 넣어 보지 않았다.
- S2x는 이 브랜치에서 다시 찍지 않았다. S2x 경로의 코드는 기준선과 같다.

## 기록

| 파일 | 내용 |
|---|---|
| `fxc-audit.json` | 셰이더 비교 249개 |
| `verify-bistro.json`, `verify-minecraft.json` | 연구 캡처와의 PNG 비교 |
| `state-check.json` | mode별 프레임 상태 수 |
| `t2x-still-check.json` | `T2x`와 `T2x-R`의 구간별 같은 프레임 수 |
| `runs.json` | 실행 기록(run.json 모음) |
| `switch-state.txt` | 실행 중 전환 상태(두 장면) |

이 브랜치의 `Docs/Final-SMAA-Demo-Validation/`은 기준선(d5b6396) 검증 기록이다. 거기 적힌 mode 이름(AT-Ultra 등)은 이 브랜치의 harness에서 A-SEL 등으로 바뀌었다.
