# 최종 SMAA 데모 기준선 검증

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(2026-12-13, 작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. Adaptive SMAA와 temporal 구성의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

브랜치

- `validation/final-smaa-demo-equivalence` (이 문서, `baseline/final-smaa-demo` 35c3778 위)
- `baseline/final-smaa-demo` (검증 대상, `baseline/improved-smaa-demo` 1d54b7f에서 시작)
- `validation/final-smaa-demo-shader-lifetime` eed8fd3 (이 브랜치 e7e82ac 위에 셰이더 수명 수정만 더한 시험 브랜치, 기준선에 넣지 않음)
- `experiment/still-phase-depth-pingpong` 1227773 (비교 캡처를 만든 연구 브랜치, 방식 이름 DepthEarly P)
- `tooling/adaptive-selected-cross5-minimal` 60bae94 (비교 캡처 c29를 만든 정리 브랜치)
- `origin/baseline/original-smaa` ee0020d (원본 CMAA2 데모)

검증 대상 코드는 기준선의 35c3778이다. 기준선의 그다음 커밋은 문서뿐이라 렌더러 코드는 같다. 시간 측정(Smoke, Benchmark)은 하지 않았다.

## 확인한 것

| 항목 | 방법 | 결과 |
|---|---|---|
| Release x64 빌드 | MSBuild `CMAA2.sln`, Release x64 | 기준선 35c3778과 검증 커밋 모두 빌드 성공 |
| 셰이더 바이트 | `Tools/Validation/audit_improved_smaa_demo_shaders.py`, FXC 10.0.26100.0, 데모와 같은 매크로 | 125/125 같음. 원본 SMAA 진입점 44개는 ee0020d와 같고 새 항목 72개, 정지 구간 진입점 8개, 카메라 속도 셰이더 1개는 1227773과 같은 DXBC다 |
| 원본 SMAA 1x 출력 | 프리셋 네 개 240프레임 PNG를 c29 SpatialCapture와 SHA-256 비교 | Bistro, Minecraft 모두 4 × 240/240 같음. 스텐실 초기화(318f1e3)를 넣은 뒤에도 출력이 같다 |
| `SMAA Adaptive` 출력 | 프리셋 네 개 240프레임을 c29의 Adaptive 1x(A-1X, A-High, A-Medium, A-Low)와 비교 | 두 장면 모두 4 × 240/240 같음 |
| `SMAA Adaptive + Temporal` 출력(Ultra) | 240프레임을 연구 브랜치 1227773의 DepthEarly P, DepthEarly 캡처와 비교 | 두 장면 모두 240/240, 240/240 같음 |
| temporal 항목의 프리셋 적용 | High, Medium, Low의 0, 1프레임은 jitter와 교체가 시작되기 전이라 같은 프리셋의 Adaptive 1x와 같아야 한다 | 두 장면 모두 세 프리셋의 2/2가 같았다 |
| 프레임별 상태 | harness가 프레임마다 velocity 생략, jitter, 교체 판정 종류를 기록 | 두 보고서 모두 FAIL 행 0. temporal 네 mode는 velocity 생략 119프레임, jitter 117프레임, depth 판정 2, 3, 182, 183프레임, 색 판정 113프레임이고 다른 mode는 모두 0이다 |
| 원본 SMAA S2x와 스텐실 초기화 | 초기화가 있는 빌드와 없는 빌드로 S2x 프리셋 네 개를 240프레임씩 찍어 비교 | Minecraft 4 × 240/240 같음. Bistro는 같은 빌드를 두 번 찍어도 달라 판정할 수 없다(아래) |
| 실제 데모 화면 | UI를 켠 창에서 temporal 항목을 고르고 카메라를 움직였다 멈춘 뒤 표시 화면 저장 | 아래 |

새 PNG는 모두 청크 CRC 검사를 통과했다. GPU 드라이버는 621.24였다.

참고로 이전 기준선의 출력인 c29 최종 조합(Adaptive + 선택 경로 + Cross5)과는 일부러 다르다. Ultra에서 이동 구간 120프레임 중 Bistro 0, Minecraft 48프레임이 같았고 뒤쪽 정지 구간 181~239프레임은 1/59만 같았다. 정지 구간 처리가 들어가서 생기는 차이다.

## 캡처 조건

검증 harness(`Projects/CMAA2/ImprovedSmaaValidation.inl`)는 연구 캡처와 같은 타임라인을 쓴다. 고정 60 Hz, 1920×1061 숨김 창, 자동 노출 즉시 적응, UI 숨김이다. mode마다 SMAA 자원과 history를 새로 만들고 flythrough play time 2.0에서 60프레임 warm-up을 한다. 그다음 240프레임 동안 정지 60, 이동 120(play time 2.0→4.0), 정지 60이고 0프레임에서 history를 다시 시작한다. mode는 O-1X, O-High, O-Medium, O-Low, A-1X, A-High, A-Medium, A-Low, AT-Ultra, AT-High, AT-Medium, AT-Low 12개다.

| 실행 | 장면 | git head | 결과 |
|---|---|---|---|
| cap-b | Bistro 캡처 | b84fc2b(작업 트리 변경 없음) | PASS, 보고서 `20261213_045938` |
| cap-m | Minecraft 캡처 | b84fc2b | 시작 2.7초 뒤 종료 코드 0xC0000409(아래 시작 직후 종료) |
| cap-m2 | Minecraft 캡처 | b84fc2b, 같은 실행 파일 | PASS, 보고서 `20261213_051955` |
| screens-b2, screens-m2 | 일반 UI 스크린샷 | 0b34e07 | PASS |
| s2x-b, s2x-m | S2x, 스텐실 초기화 있음 | b7d7ef8 | PASS, 보고서 `20261213_054024`, `20261213_054220` |
| s2x-b-noclear, s2x-b-noclear2 | Bistro S2x, 초기화 없음 | b7d7ef8에 `s2x-no-stencil-clear.diff` 적용 | PASS, 보고서 `20261213_054438`, `20261213_055135` |
| s2x-m-noclear | Minecraft S2x, 초기화 없음 | 같음 | 시작 2.5초 뒤 종료 코드 0xC0000409 |
| s2x-m-noclear2 | Minecraft S2x, 초기화 없음 | 같음 | PASS, 보고서 `20261213_054848` |

각 실행은 `Tools/Validation/run_improved_smaa_validation.ps1`로 CMAA2 프로세스 0개, GPU P8, 60초 이상 입력 없음을 확인한 뒤 독립 프로세스 하나로 돌렸고 끝난 뒤 남은 CMAA2 프로세스는 0개였다. screens-b, screens-m은 정지 화면을 한 번만 저장하던 첫 판이라 screens-b2, screens-m2로 다시 찍었다.

## 원본 프레임 확인

120, 183, 230프레임의 원본 PNG를 nearest 4배로 열어 c29의 A-Low, 새 캡처의 AT-Low, AT-Ultra를 나란히 봤다(Bistro x=897 y=420, Minecraft x=880 y=470 주변). 깨진 화소나 이상한 색은 없었다. Minecraft 120프레임에서는 가는 이음매가 공간 처리만 한 화면보다 temporal 항목에서 옅었다. 이동 구간의 알려진 성질이고 이번에 생긴 차이가 아니다. 이 확인은 정상 동작 확인이며 화질 우열 판단이 아니다.

## 실제 데모 화면

`-improvedSmaaScreens`는 AutoBench 없이 시작 때 `SMAA Adaptive + Temporal`을 고르고(목록을 누른 것과 같다) Play animation을 켠다. 300, 330, 360번째 프레임의 표시 화면을 UI와 함께 저장하고 400프레임에서 카메라를 멈춘 뒤 520~523, 6000~6003프레임을 저장한다. 저장한 정지 프레임의 상태는 `still_state.txt`에 적는다.

- AA option 목록에 `SMAA Adaptive`와 `SMAA Adaptive + Temporal`이 있고 뒤 항목이 선택되어 있다. SMAA 패널에 Quality preset ULTRA가 보인다.
- GPU Profiling 패널의 SMAA 줄은 Bistro 약 0.126 ms, Minecraft 약 0.099 ms였다. 실시간 표시이며 측정 결과가 아니다.
- 저장한 정지 프레임 8장은 두 장면 모두 velocity 생략, jitter 적용, 색 판정 상태였다. 정지 구간 처리가 실제 실행에서도 켜진다.

정지 프레임끼리의 차이는 UI를 뺀 장면 영역(x 400~1519, y 30~1049, 1,142,400화소)에서 셌다.

| 장면 | 프레임 | 이웃 프레임 | 두 프레임 간격(같은 jitter 위상) |
|---|---|---|---|
| Bistro | 520~523, 6000~6003 | 약 20,750화소가 다르고 1/255를 넘는 화소는 1~3개(최대 3~5) | 4~5화소 |
| Minecraft | 520~523 | 51~62% 화소가 다르고 8/255를 넘는 화소는 57~145개 | 23,000~32,000화소가 1/255를 넘게 다름 |
| Minecraft | 6000~6003 | 1,418화소 이하, 최대 1/255 | 849화소 이하, 최대 1/255 |

Minecraft의 520~523프레임은 멈춘 지 약 0.13초(약 946 FPS)밖에 지나지 않아 자동 노출이 아직 바뀌는 중이었다. 노출이 가라앉은 6000~6003프레임에서는 차이가 1/255 이하다. 연구 캡처는 자동 노출을 즉시 적응시키므로 이 구간이 없다. 실제 실행에서 멈춘 직후 화면 밝기가 바뀌는 동안 색 판정이 얼마나 통과하는지는 따로 재지 않았다.

## S2x와 스텐실 초기화

스텐실 초기화(318f1e3)는 원본 SMAA 1x와 S2x 경로에도 적용된다. 1x는 위 표대로 c29와 같다. S2x는 비교할 이전 캡처가 없어 초기화가 없는 빌드를 만들어 비교했다.

- Minecraft는 프리셋 네 개 모두 240/240 같았다.
- Bistro는 프리셋마다 24~29프레임이 달랐다. 다른 프레임에서 다른 화소는 24개 이하이고 차이는 최대 3/255였다.
- 초기화가 없는 같은 실행 파일로 Bistro를 한 번 더 찍으니 그 두 실행끼리도 15~26프레임이 같은 크기로 달랐다. Bistro의 S2x(MSAA 2x)는 실행마다 몇 화소가 달라지므로 이 차이를 스텐실 초기화의 영향으로 볼 수 없다.

Bistro S2x에서 스텐실 초기화가 출력을 바꾸지 않는다는 것은 바이트 비교로 확인하지 못했다. 반복 실행의 차이와 같은 크기라는 것까지만 확인했다.

## 시작 직후 종료

Minecraft 장면의 실행이 시작 1.4~2.7초 만에 종료 코드 0xC0000409(-1073740791)로 끝나는 일이 다섯 번 있었다. 다시 실행하면 정상으로 돌았고 정상으로 시작한 실행의 출력에는 영향이 없다.

- 실제 캡처 실행에서 두 번 나왔다(cap-m, s2x-m-noclear). 둘 다 Bistro 실행이 끝난 직후의 Minecraft 시작이었다.
- 같은 순서(Bistro harness 실행을 정상 종료하고 3초 뒤 Minecraft 시작)를 `Tools/Validation/run_start_pair_trials.ps1`로 20번 반복하니 세 번 나왔다.
- Minecraft만 이어서 시작한 18번(캐시 그대로 6번, 다른 작업을 함께 돌린 8번, 셰이더 캐시 파일 없이 4번)에서는 나오지 않았다. Bistro 시작에서는 한 번도 나오지 않았다.

종료 때 기록한 호출 스택 세 개는 모두 같다(`abort-stack.txt`). 스레드 풀의 백그라운드 셰이더 컴파일 작업이 `vaShader.cpp` 94행에서 `CreateShader()`를 부르다가 pure virtual call로 끝난다. 컴파일 중인 셰이더 객체가 먼저 지워진 경우다. 컴파일이 끝나기를 기다리는 코드는 `vaShaderDX11` 소멸자에 있는데 그 소멸자는 파생 클래스가 이미 지워진 뒤에 돈다.

이 코드는 원본 데모의 것이다. `Modules/` 아래에서 ee0020d와 다른 파일은 `vaGBuffer.cpp`, `vaGBuffer.h`(depth 버퍼 교대 12줄)뿐이고 셰이더 코드는 그대로다. 이전 기준선(1d54b7f)의 `Modules/`는 ee0020d와 완전히 같다. 9월 28일에 원본 기준선의 Minecraft 캡처(`20260928_165112`)가 같은 종료 코드로 끝난 기록도 있다. 그때는 PNG를 모두 저장한 뒤 종료하는 시점이었고 이번처럼 시작 직후는 아니었다. 이전 기준선이나 원본 빌드로 같은 반복 시험을 하지는 않았다.

모르는 것이 두 가지 있다. Bistro 실행 직후라는 조건이 왜 필요한지 확인하지 못했다. 사람이 데모를 띄워 UI에서 장면을 바꿀 때도 나오는지 시험하지 않았다. 다섯 번 모두 명령줄 harness 실행이었다.

### 셰이더 수명 수정 시험

연구 브랜치에 있는 수정(4bff3e1, 셰이더를 지우기 전에 백그라운드 컴파일을 기다림)을 `validation/final-smaa-demo-shader-lifetime`(eed8fd3)에 넣어 같은 순서를 40번 돌렸다.

| 빌드 | 쌍 | 0xC0000409 종료 | 120초 안에 끝나지 않음 |
|---|---:|---:|---:|
| 수정 없음(e7e82ac) | 20 | 3 | 0 |
| 수정 있음(eed8fd3) | 40 | 0 | 2 |

종료는 없어졌지만 Minecraft 실행 두 번이 프레임을 하나도 저장하지 못한 채 120초 동안 끝나지 않아 프로세스를 멈췄다. 이 멈춤의 원인은 확인하지 못했다. 그래서 이 수정은 기준선에 넣지 않았고 기준선의 버그 수정은 BeginFrame과 스텐실 초기화 두 가지로 둔다. 시작하자마자 꺼지면 다시 실행하면 된다.

## 검증용으로만 바꾼 것

기준선에는 없고 이 브랜치에만 있다.

- `CMAA2Sample`: 고정 tick, UI를 그린 뒤 back buffer 저장, `GetSMAA()`, 검증 명령 연결(`-improvedSmaaCapture`, `-improvedSmaaS2x`, `-improvedSmaaShowcase`, `-improvedSmaaScreens`)
- `vaSMAAWrapper`: harness가 프리셋을 정하고 프레임 상태를 읽는 접근자
- `Projects/CMAA2/ImprovedSmaaValidation.inl`(종료 때 호출 스택 기록, `IMPROVED_SMAA_QUICK=1`이면 mode 하나와 12프레임만 도는 짧은 실행 포함), `Tools/Validation/*`

## 한계

- FXAA, CMAA2, MSAA 항목은 다시 찍지 않았다. 코드가 바뀌지 않았다.
- `Y`, `T` 키는 입력을 주입해 시험하지 않았다. harness와 스크린샷 모드는 목록 선택과 같은 설정을 코드로 바꿨다.
- 정적 이미지 장면은 시험하지 않았다.
- temporal 항목의 High, Medium, Low는 0, 1프레임만 기준 캡처와 비교했다. 나머지 프레임은 비교할 연구 캡처가 없다.
- Bistro S2x는 실행마다 몇 화소가 달라 바이트 비교가 되지 않는다.
- 시작 직후 종료는 고치지 않았다.

## 자료

- 이 폴더의 `fxc-audit.json`, `verify-bistro.json`, `verify-minecraft.json`, `state-check.json`, `runs.json`, `screens-stats.json`, `verify-s2x-stencil.json`, `s2x-no-stencil-clear.diff`, `cold-start-trials.json`, `start-pair-trials.json`, `abort-stack.txt`
- 새 캡처(Git에 넣지 않음): `D:\SMAAResearchCaptures\c39\cap-b\capture\bistro\20261213_045938`, `cap-m2\capture\minecraft\20261213_051955`, 스크린샷 `screens-b2`, `screens-m2`, S2x `s2x-b`, `s2x-m`, `s2x-b-noclear`, `s2x-b-noclear2`, `s2x-m-noclear2`, 확대 시트 `sheets`
- 비교 기준: 연구 캡처 `C:\SMAA38\ms\msb\capture\bistro\20261213_032425`, `C:\SMAA38\ms\msm\capture\minecraft\20261213_032836`, c29 `D:\SMAAResearchCaptures\c29\acm-1x\spatial\{bistro\20261120_234822, minecraft\20261120_235212}`, `c29\acm\capture\{bistro\20261120_234106, minecraft\20261120_234452}`
