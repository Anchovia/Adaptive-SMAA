# 최종 SMAA 데모 기준선

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(2026-12-13, 작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. Adaptive SMAA와 temporal 구성의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

브랜치

- `baseline/final-smaa-demo` (이 문서, `baseline/improved-smaa-demo` 1d54b7f에서 시작)
- `validation/final-smaa-demo-equivalence` 978d7e0 (이 기준선 위의 검증 harness와 결과)
- `validation/final-smaa-demo-shader-lifetime` eed8fd3 (셰이더 수명 수정 시험, 이 기준선에 넣지 않음)
- `baseline/improved-smaa-demo` 1d54b7f (정지 구간 처리가 없는 이전 데모 기준선, 그대로 둠)
- `experiment/still-phase-depth-pingpong` 1227773 (옮겨 온 정지 구간 처리의 연구 브랜치, 방식 이름 DepthEarly P)
- `tooling/adaptive-selected-cross5-minimal` 60bae94 (이동 구간 처리인 최종 조합의 정리 브랜치)
- `origin/baseline/original-smaa` ee0020d (원본 CMAA2 데모)

## 무엇을 만들었나

산출물로 낼 기준선이다. 원본 CMAA2 데모(ee0020d)에 버그 수정 두 가지를 넣고 지금까지 만든 공간 개선과 temporal 개선을 AA 목록에서 고를 수 있게 했다. 연구에 쓰던 캡처와 측정 harness, 실험 분기, 진단 모드는 넣지 않았다.

AA 목록에 두 항목이 있다.

| 항목 | 키 | 내용 |
|---|---|---|
| `SMAA Adaptive` | `Y` | SMAA 1x에 Adaptive 1% 단계만 적용한다. temporal 처리는 없다 |
| `SMAA Adaptive + Temporal` | `T` | Adaptive 1% 단계에 최종 temporal을 더한다. 이동 구간은 선택 경로 + (c') Cross5이고 정지 구간은 아래의 정지 구간 처리다 |

원본 `SMAA`(`4`), `SMAA_S2x`(`7`)와 나머지 AA 옵션은 그대로 있다.

## 실행 방법

1. Visual Studio 2022에서 `CMAA2.sln`을 열고 Release x64로 빌드한다(명령줄은 `MSBuild CMAA2.sln -p:Configuration=Release -p:Platform=x64`).
2. `Projects\CMAA2\CMAA2.exe`를 실행한다.
3. UI의 AA option 목록에서 항목을 고르거나 위 표의 키를 누른다.
4. SMAA 창의 Quality preset(LOW, MEDIUM, HIGH, ULTRA)이 두 항목에도 그대로 적용된다. 연구 측정은 ULTRA로 했다.
5. Bistro에서는 Play animation을 켜면 카메라가 움직인다. 다른 장면에서는 마우스 오른쪽 버튼을 눌러 카메라 조작을 켜고 W, A, S, D, Q, E로 움직인다. 정적 이미지(screenshot) 장면에서는 깊이와 카메라 움직임이 없어 `SMAA Adaptive + Temporal`을 고를 수 없다. `SMAA Adaptive`는 고를 수 있다.

## 최종 temporal이 한 프레임에 하는 일

카메라가 움직이는 프레임은 이전 기준선과 같다.

1. 장면 depth와 현재, 이전 view-projection으로 camera velocity를 만든다.
2. SMAA 경계 패스가 현재 원시 경계와 카메라 재투영한 이전 원시 경계를 스텐실에 표시한다. Adaptive 단계도 여기서 쓴다.
3. 가중치 패스와 neighborhood 패스를 돌린다. neighborhood 패스는 공간 결과를 현재 공간 텍스처와 다음 history에 함께 쓴다.
4. 표시한 화소만 이전 history와 섞는다(Catmull-Rom 5-tap, 가중치 0.8에 Cross5 속도 검사를 곱함). 다음 history가 그 프레임의 출력이다.

카메라가 직전 프레임과 같으면 정지 구간 처리가 들어간다.

1. 카메라가 직전 프레임과 같은 프레임은 velocity 패스를 돌리지 않는다. velocity 텍스처는 한 번만 0으로 지운다.
2. 같은 카메라가 두 프레임 이어진 뒤부터는 SMAA T2x의 jitter 쌍으로 장면을 그린다. 이 프레임을 교체 프레임이라고 부른다. neighborhood 패스가 직전 공간 프레임과 가중치 0.5로 섞은 값을 출력에 직접 쓰고 선택 resolve는 돌지 않는다.
3. 교체 프레임은 바뀌지 않은 화소만 섞는다. 바뀐 화소는 그 프레임의 공간 결과를 그대로 낸다.
4. 한 정지 구간의 첫 두 교체 프레임은 depth로 판정한다. 직전 프레임의 중심 depth가 현재 프레임의 3×3 depth 범위 안에 있고 그 반대도 성립하는 화소를 섞는다.
5. 세 번째 교체 프레임부터는 색으로 판정한다. 두 프레임 전의 공간 결과는 jitter 위상이 같으므로 움직이지 않은 화소라면 색이 같다. sRGB 값의 채널 차이가 1.5/255 이하이고 직전 프레임의 같은 비교도 통과한 화소만 섞는다.

직전 프레임의 depth는 복사하지 않는다. 데모가 장면 depth 버퍼를 두 개 두고(`vaGBuffer::SwapDepthBuffer`) 필요한 프레임에만 다른 버퍼에 그린다. 공간 결과도 텍스처 세 장을 돌려 써서 복사가 없다.

멈춘 뒤 프레임 순서는 다음과 같다. 멈춘 첫 프레임은 jitter 없이 그리고 velocity 패스만 건너뛴다. 둘째, 셋째 프레임은 depth 검사를 하는 교체 프레임이다. 넷째 프레임부터는 색 비교를 하는 교체 프레임이다.

## 포함한 것

| 커밋 | 내용 |
|---|---|
| 1d54b7f까지 (이전 기준선) | Adaptive 1% 단계, 선택 경로 + (c') Cross5, `SMAA Adaptive + Temporal` 항목, BeginFrame 수정. `Docs/Improved-SMAA-Demo`에 있던 설명은 이 문서로 옮겼다 |
| 318f1e3 수정 | SMAA 스텐실 초기화. Intel의 SMAA wrapper는 전용 스텐실을 지우지 않는다(SMAA 저자의 데모는 지운다). 그래서 SMAA 1x와 S2x에서 가중치 패스가 이전 프레임에 경계였던 화소에서도 돌았다. 그 화소에는 경계가 없어 가중치가 0이므로 일만 줄어든다. SMAA 1x는 두 장면에서, S2x는 Minecraft에서 넣기 전과 출력이 같았다(아래 검증 요약). 이전 기준선은 선택 경로에서만 지웠다 |
| 72f6de5 temporal | 정지 구간 처리(위 절). 연구 브랜치 1227773의 DepthEarly P와 같은 동작이다 |
| 35c3778 UI | `SMAA Adaptive` 항목과 `Y` 키 |

버그 수정은 두 가지다. BeginFrame 수정(e309268)은 OnTick이 BeginFrame을 한 프레임에 두 번 불러 데모 안의 프레임 시간 표시가 0으로 나오던 문제를 고친 것이고 이전 기준선에 이미 있었다. 스텐실 초기화(318f1e3)는 이번에 원본 SMAA 경로까지 넓혔다.

공간 처리와 temporal 처리는 각각 `vaSMAAWrapper::SetAdaptiveSearch`, `SetSelectedTemporal`로 켠다. 다른 AA 항목에서는 둘 다 꺼져 원본 코드 경로를 탄다. 정지 구간 처리는 따로 끄는 선택지가 없고 temporal 항목에서 늘 켜진다.

## 뺀 것

- native T2x, T2x Reprojected(④) 항목. 비교 기준이라 연구 브랜치에만 있다
- 19번(velocity를 경계 패스에서 계산하는 경로), Cross5를 끄는 선택지
- 정지 구간 처리의 다른 판. Swap만 쓰는 판, Strict만 쓰는 판, DepthAll, depth 복사, Gather 읽기, compute 마스크(M, PM)와 진단 변형은 넣지 않았다. compute 마스크는 출력이 같고 멈춘 직후 둘째, 셋째 프레임이 약 4 µs 짧지만 compute 셰이더와 마스크 텍스처가 더 필요해 뺐다
- 화면 밖 history 수정(`b616dbc`). 이동 구간 출력을 바꾸고 Minecraft 확인이 끝나지 않았다
- shader lifetime 수정(PrepareForDestruction). 원본 데모는 머티리얼 셰이더가 백그라운드에서 컴파일되는 도중에 그 셰이더가 지워지면 시작 직후에 꺼진다(아래 남은 한계). 이 수정을 시험하니 종료는 없어졌지만 40번 중 두 번 실행이 끝나지 않았고 그 원인을 확인하지 못해 넣지 않았다
- material publication 수정(791b211). 연구 브랜치에도 들어 있지 않고 시험하지 않았다
- AutoBench 확장, fixed delta, 캡처 harness, 연구 문서와 도구. 검증 harness는 `validation/final-smaa-demo-equivalence`에만 있다

`P` 키 스크린샷(ee0020d에 이미 있던 기능)은 G-buffer 출력 색을 저장하므로 SMAA 계열에서는 AA 전 화면이 저장된다. 원본 동작이라 고치지 않았다.

## 남은 한계

정지 구간 처리에 세 가지가 남아 있다. 고치려던 시도는 기준 문서 3.8~3.14절에 있다.

1. 카메라가 멈춘 채 물체가 움직이면 물체 주변의 정지 배경이 2프레임 주기로 약 1/4화소 흔들린다. 합성 장면에서 프레임당 216화소, Bistro 스쿠터에서 20.9화소였다. 모든 교체 프레임에 depth 검사를 하는 판(DepthAll)은 움직이는 가장자리에 1픽셀 잔상을 남겨 쓰지 않았다.
2. 멈춘 직후 세 프레임 동안 1픽셀보다 가는 구조(의자 다리, 풀잎, 먼 벽의 세로선)가 흔들린다. 이 세 프레임의 PSNR은 Minecraft에서 정지 구간 처리가 없는 구성보다 0.79 dB 낮다.
3. 멈춘 직후 둘째, 셋째 프레임의 AA 시간이 ④보다 길다(Bistro +20.0, +17.4 µs, Minecraft +24.2, +25.6 µs). 평균 AA 시간과 멈춘 직후 네 프레임의 합은 ④보다 짧다.

정지 구간 밖에도 알아 둘 것이 있다.

- 원본 데모의 엔진 버그로 시작 1~3초 만에 종료 코드 0xC0000409로 꺼지는 일이 있다. 검증 중 Bistro 실행 직후에 Minecraft를 시작한 경우에만 나왔고 같은 순서 20번 중 세 번이었다. 다시 실행하면 정상으로 돌고 출력에는 영향이 없다. 사람이 UI에서 장면을 바꿀 때도 나오는지는 시험하지 않았다
- 이동 구간에서는 가는 선이 공간 처리만 한 화면보다 옅다. Minecraft의 블록 이음매에서 보인다. 선택 경로의 성질이고 ④와 품질이 같다고 쓰지 않는다
- 색 비교는 자동 노출이 바뀌는 동안에는 덜 통과할 수 있다. 실제 실행에서 멈춘 직후 0.13초 시점의 Minecraft 화면은 밝기가 바뀌는 중이라 프레임끼리 달랐고 노출이 가라앉은 뒤에는 차이가 1/255 이하였다. 연구 캡처는 자동 노출을 즉시 적응시켜 이 구간이 없다

물체 움직임은 처리하지 않는다. velocity는 카메라와 depth만 쓴다. 색 비교는 정지 중 움직인 화소를 섞지 않을 뿐 물체를 따라 history를 옮기지 않는다.

## 시간

이 브랜치에서는 시간을 재지 않았다. 같은 동작을 하는 연구 브랜치의 정식 측정을 따른다. RTX 3060 Ti, 1920×1080 borderless 전체 화면, Ultra, 4,800프레임 × 6회 교차 순서이고 AA 시간은 SMAA 패스 전체의 GPU 시간이다. 괄호는 95% 구간이다.

| 구성 | Bistro AA (µs) | ④ 대비 | Minecraft AA (µs) | ④ 대비 |
|---|---:|---:|---:|---:|
| ④ O-T2X-R | 163.36 | | 233.43 | |
| 이전 기준선(Adaptive + 선택 경로 + Cross5) | 125.29 | −23.31% [−23.44, −23.17] | 225.96 | −3.20% [−3.49, −2.91] |
| `SMAA Adaptive + Temporal`(DepthEarly P) | 120.51 | −26.23% [−26.48, −25.99] | 215.39 | −7.73% [−8.00, −7.45] |

출처는 `experiment/still-phase-depth-pingpong`(1227773)의 `Docs/Still-Phase-Depth-PingPong/readme-ko.md`이고 Benchmark 보고서는 Bistro `20261213_025441`, Minecraft `20261213_030638`이다.

`SMAA Adaptive`는 같은 프리셋의 원본 SMAA 1x보다 Ultra에서 Bistro 9.3%, Minecraft 6.9% 짧다(High 1.6%, 1.7%, Medium 0.5%, 1.1%, Low 0.2%, 0.4%. 숨김 창 engineering 측정, 기준 문서 3.1절).

## 원본 대비 줄 수

`git diff -w --ignore-blank-lines ee0020d 35c3778`(공백과 빈 줄 변화 제외, 문서 제외) 기준이다.

| 파일 | 추가 | 삭제 |
|---|---:|---:|
| `Projects/CMAA2/SMAA/vaSMAAWrapperDX11.cpp` | 273 | 9 |
| `Projects/CMAA2/SMAA/SelectedTemporal.hlsl`(새 파일) | 144 | 0 |
| `Projects/CMAA2/SMAA/SMAA.cpp` | 86 | 11 |
| `Projects/CMAA2/SMAA/SMAA.hlsl` | 80 | 12 |
| `Projects/CMAA2/CMAA2Sample.cpp` | 49 | 7 |
| `Projects/CMAA2/SMAA/CatmullRomHistory5Tap.hlsli`(새 파일) | 48 | 0 |
| `Projects/CMAA2/SMAA/SMAAWrapper.hlsl` | 46 | 4 |
| `Projects/CMAA2/SMAA/vaSMAAWrapper.h` | 39 | 1 |
| `Projects/CMAA2/SMAA/SMAA.h` | 33 | 4 |
| `Modules/Rendering/vaGBuffer.cpp` | 9 | 0 |
| `Projects/CMAA2/CMAA2Sample.h` | 3 | 0 |
| `Modules/Rendering/vaGBuffer.h` | 3 | 0 |
| 합계(12개 파일) | 813 | 48 |

이전 기준선(1d54b7f)보다는 +276/−23이다. 스텐실 초기화(318f1e3) +3/−2, 정지 구간 처리(72f6de5) +261/−15, `SMAA Adaptive` 항목(35c3778) +12/−6이다.

## 검증 요약

자세한 내용은 `validation/final-smaa-demo-equivalence`의 `Docs/Final-SMAA-Demo-Validation/readme-ko.md`에 있다. 검증 대상은 35c3778이고 두 장면(Bistro, Minecraft) 240프레임 타임라인이다.

| 항목 | 결과 |
|---|---|
| 셰이더 바이트(FXC) | 125/125 같음. 원본 SMAA 진입점 44개는 ee0020d와, 나머지 81개는 연구 브랜치 1227773과 같다 |
| 원본 `SMAA` 1x, 프리셋 네 개 | 이전 캡처(c29)와 두 장면 모두 4 × 240/240 같음 |
| `SMAA Adaptive`, 프리셋 네 개 | c29의 Adaptive 1x와 두 장면 모두 4 × 240/240 같음 |
| `SMAA Adaptive + Temporal`, Ultra | 연구 브랜치 1227773의 DepthEarly P 캡처와 두 장면 모두 240/240 같음 |
| `SMAA Adaptive + Temporal`, High, Medium, Low | 교체가 시작되기 전인 0, 1프레임이 같은 프리셋의 Adaptive 1x와 같음. 나머지 프레임은 비교할 연구 캡처가 없다 |
| 프레임별 상태 | velocity 생략 119프레임, jitter 117프레임, depth 판정 2, 3, 182, 183프레임, 색 판정 113프레임. 다른 항목에서는 모두 0 |
| 원본 `SMAA_S2x`와 스텐실 초기화 | Minecraft는 초기화 전후 4 × 240/240 같음. Bistro는 같은 빌드를 두 번 찍어도 몇 화소(24개 이하, 최대 3/255)가 달라 바이트 비교로 판정하지 못했다 |
| 실제 데모 화면 | 목록에 두 항목이 보이고 카메라를 멈추면 정지 구간 처리가 켜진다. 노출이 가라앉은 뒤 정지 프레임끼리의 차이는 Bistro에서 1/255를 넘는 화소 1~3개, Minecraft에서 최대 1/255였다 |

원본 PNG를 nearest 4배로 열어 본 화면에 깨진 화소나 이상한 색은 없었다. FXAA, CMAA2, MSAA 항목은 코드가 바뀌지 않아 다시 찍지 않았다. `Y`, `T` 키는 입력을 주입해 시험하지 않았다.

## 커밋

- 318f1e3 fix(smaa): clear the SMAA stencil before every spatial pass
- 72f6de5 feat(smaa): add the still phase to SMAA Adaptive + Temporal
- 35c3778 feat(app): add the SMAA Adaptive option
- 이 문서를 넣은 커밋(코드 변경 없음)
