# 최종 SMAA 데모 기준선

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(2026-12-14, 작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. Adaptive SMAA와 temporal 구성의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

2026-12-14에 `SMAA Adaptive + Temporal`의 temporal을 선택 경로 + Cross5 + 정지 구간 처리에서 Edge T2x-R(A-ERSP-OV)로 바꿨다. 사용자가 이날 논문의 최종 구성을 A-ERSP-OV로 정하고 데모 기준선도 교체하기로 했다. 바꾸기 전 기준선은 d5b6396이고 그 설명은 d5b6396의 이 문서에 있다.

2026-12-18에 Edge T2x-R이 직전 프레임의 선택을 R8 flag에서 읽도록 바꿨다(PH, 8faba00). 사용자가 이날 PH를 논문 구성과 이 기준선에 넣기로 했다. 고르는 화소가 같아 출력은 바뀌지 않고 temporal 시간이 4.6~5.6 µs 줄었다(연구 브랜치 `experiment/aersp-ov-ph` 87529f2의 `Docs/AERSP-OV-PH/readme-ko.md`).

브랜치

- `baseline/final-smaa-demo` (이 문서, `baseline/improved-smaa-demo` 1d54b7f에서 시작)
- `validation/final-smaa-demo-ph` 7a09f5d (PH를 넣은 8faba00의 검증)
- `validation/final-smaa-demo-edge-t2xr` b99234e (16d597d 위의 검증 harness와 결과)
- `experiment/aersp-ov-ph` 87529f2 (PH의 연구 브랜치, A-ERSP-OV-PH의 화면과 시간)
- `experiment/edge-t2xr-object-velocity` 197a4b5 (옮겨 온 A-ERSP-OV의 연구 브랜치)
- `validation/final-smaa-demo-equivalence` 978d7e0 (바꾸기 전 기준선 d5b6396의 검증)
- `baseline/improved-smaa-demo` 1d54b7f (정지 구간 처리가 없는 이전 데모 기준선, 그대로 둠)
- `origin/baseline/original-smaa` ee0020d (원본 CMAA2 데모)

## 무엇을 만들었나

산출물로 낼 기준선이다. 원본 CMAA2 데모(ee0020d)에 버그 수정 두 가지를 넣고 공간 개선과 temporal 개선을 AA 목록에서 고를 수 있게 했다. 연구에 쓰던 캡처와 측정 harness, 실험 분기, 진단 모드는 넣지 않았다.

AA 목록에 두 항목이 있다.

| 항목 | 키 | 내용 |
|---|---|---|
| `SMAA Adaptive` | `Y` | SMAA 1x에 Adaptive 1% 단계만 적용한다. temporal 처리는 없다 |
| `SMAA Adaptive + Temporal` | `T` | Adaptive 1% 단계에 Edge T2x-R을 더한다. 연구의 A-ERSP-OV-PH와 같은 구성이다(출력은 A-ERSP-OV와 같다) |

원본 `SMAA`(`4`), `SMAA_S2x`(`7`)와 나머지 AA 옵션은 그대로 있다.

## 실행 방법

1. Visual Studio 2022에서 `CMAA2.sln`을 열고 Release x64로 빌드한다(명령줄은 `MSBuild CMAA2.sln -p:Configuration=Release -p:Platform=x64`).
2. `Projects\CMAA2\CMAA2.exe`를 실행한다.
3. UI의 AA option 목록에서 항목을 고르거나 위 표의 키를 누른다.
4. SMAA 창의 Quality preset(LOW, MEDIUM, HIGH, ULTRA)이 두 항목에도 그대로 적용된다. 연구 측정은 ULTRA로 했다.
5. Bistro에서는 Play animation을 켜면 카메라가 움직인다. 다른 장면에서는 마우스 오른쪽 버튼을 눌러 카메라 조작을 켜고 W, A, S, D, Q, E로 움직인다. 정적 이미지(screenshot) 장면에서는 깊이와 카메라 움직임이 없어 `SMAA Adaptive + Temporal`을 고를 수 없다. `SMAA Adaptive`는 고를 수 있다.

## Edge T2x-R이 한 프레임에 하는 일

SMAA T2x-R(④)과 같은 jitter와 resolve 식을 쓰되, resolve를 neighborhood 패스 안에서 경계 근처 화소에만 건다.

1. 장면을 SMAA T2x의 jitter 쌍으로 매 프레임 그린다. SMAA의 subsample index도 T2x와 같이 짝을 맞춘다.
2. 카메라가 직전 프레임과 다르면 장면 depth와 현재, 이전 view-projection으로 camera velocity를 만든다. 카메라가 직전 프레임과 같으면 이 패스를 건너뛰고 velocity 텍스처를 한 번만 0으로 지운다. 물체 velocity를 그린 다음 프레임에는 다시 지운다.
3. world 행렬이 직전 프레임과 다른 불투명 강체를 camera velocity 위에 다시 그린다. 현재 jitter 투영으로 그리고 그 물체가 실제로 보이는 화소(장면 depth와 1e-5 안에서 같은 화소)에만 쓴다. 값은 jitter 없는 현재 화면 좌표와 이전 world 행렬, 이전 카메라로 구한 화면 좌표의 차이다.
4. SMAA 경계 패스와 가중치 패스는 원래대로 돈다. Adaptive 단계도 여기서 쓴다. 원시 경계 텍스처는 두 장을 번갈아 써서 다음 프레임이 직전 프레임의 경계를 읽을 수 있게 둔다.
5. neighborhood 패스가 공간 결과를 그 프레임의 history 텍스처에 쓰고, 같은 패스에서 고른 화소만 직전 공간 프레임과 섞어 화면 출력에 쓴다. 고르는 화소는 현재 경계의 양쪽 화소, velocity로 옮긴 위치에서 직전 프레임 경계의 양쪽에 있던 화소, 경계 threshold 아래에서 jitter로 바뀌는 세부(직전 색과의 차이가 제곱근 공간에서 3/255 초과 32/255 미만인 화소)다. 섞는 식은 SMAA T2x-R의 resolve와 같다. 나머지 화소는 그 프레임의 공간 결과를 그대로 낸다.
6. 같은 패스가 현재 경계 검사 결과(경계의 양쪽 화소인지)를 R8 flag 텍스처에 쓴다. flag도 두 장을 번갈아 쓴다. 다음 프레임은 직전 경계 검사에서 원시 경계 3곳 대신 velocity로 옮긴 위치의 flag 1곳을 읽는다. 같은 경계에 같은 검사를 한 결과라 고르는 화소는 같다. 리셋 뒤 첫 Edge T2x-R 프레임이나 다른 AA 항목 다음 프레임에는 flag가 없으므로 원시 경계를 읽고 flag만 쓴다.
7. 리셋 뒤 두 프레임이 지났고 카메라가 t, t−1, t−2 세 프레임 같으면 같은 위상 색 비교를 더한다. 두 프레임 전 공간 결과는 jitter 위상이 같으므로 움직이지 않은 화소라면 색이 같다. 고른 화소의 sRGB 값이 두 프레임 전과 채널 차이 1.5/255를 넘게 다르거나 직전 프레임에서 그렇게 표시된 화소는 섞지 않는다.
8. history를 리셋한 직후 첫 프레임은 직전 공간 프레임이 없어 ④처럼 그 프레임의 공간 결과끼리 resolve한다.

공간 결과는 텍스처 세 장(t, t−1, t−2)을 돌려 써서 복사가 없다. resolve는 ④가 따로 돌리는 패스에서 history를 RGBA8 sRGB 텍스처로 읽은 값과 같은 값을 써야 한다. 그래서 velocity를 담은 알파는 RTX 3060 Ti에서 잰 반올림 표(`FusedHistoryRounding.h`, 512 항목)를 거쳐 쓴다. 다른 GPU는 반올림이 다를 수 있고 그러면 일부 화소가 ④와 달라질 수 있다. 알파 한 단계 차이는 resolve 결과를 최대 약 20단계 움직인다. 다른 GPU에서는 확인하지 않았다.

## 포함한 것

| 커밋 | 내용 |
|---|---|
| 1d54b7f까지 (이전 기준선) | Adaptive 1% 단계, `SMAA Adaptive + Temporal` 항목(당시에는 선택 경로 + Cross5), BeginFrame 수정 |
| 318f1e3 수정 | SMAA 스텐실 초기화. Intel의 SMAA wrapper는 전용 스텐실을 지우지 않는다(SMAA 저자의 데모는 지운다). 그래서 SMAA 1x와 S2x에서 가중치 패스가 이전 프레임에 경계였던 화소에서도 돌았다. 그 화소에는 경계가 없어 가중치가 0이므로 일만 줄어든다 |
| 35c3778 UI | `SMAA Adaptive` 항목과 `Y` 키 |
| 72f6de5 temporal (16d597d에서 뺌) | 정지 구간 처리(DepthEarly P). d5b6396까지의 기준선에 있었다 |
| 16d597d temporal | temporal을 Edge T2x-R(A-ERSP-OV)로 바꿨다. 선택 경로, Cross5, 정지 구간 처리와 depth 버퍼 두 개(`vaGBuffer::SwapDepthBuffer`), `SelectedTemporal.hlsl`, `CatmullRomHistory5Tap.hlsli`는 뺐다. 강체 물체 velocity에 필요한 장면 그래프의 이전 world 행렬(`Modules/Scene/vaScene.*`, `Modules/Rendering/vaRenderMesh.h`)을 연구 브랜치 71dcdee에서 옮겼다 |
| 8faba00 temporal | Edge T2x-R이 직전 프레임의 경계 검사를 R8 flag에서 읽는다(PH). flag target 두 장(1080p에서 한 장 약 2.1 MB)이 늘었다. 출력은 같다 |

버그 수정은 두 가지다. BeginFrame 수정(e309268)은 OnTick이 BeginFrame을 한 프레임에 두 번 불러 데모 안의 프레임 시간 표시가 0으로 나오던 문제를 고친 것이다. 스텐실 초기화(318f1e3)는 원본 SMAA 경로까지 넓혔다.

공간 처리와 temporal 처리는 각각 `vaSMAAWrapper::SetAdaptiveSearch`, `SetEdgeTemporal`로 켠다. 다른 AA 항목에서는 둘 다 꺼져 원본 코드 경로를 탄다. 같은 위상 색 비교와 물체 velocity는 따로 끄는 선택지가 없고 temporal 항목에서 늘 켜진다.

## 뺀 것

- 선택 경로 + Cross5와 정지 구간 처리(DepthEarly P). d5b6396과 연구 브랜치에 그대로 있다
- Edge T2x-R의 다른 선택 규칙(ERDB, 카메라 velocity만 쓰는 검사 ERSC 등)과 경계 선택을 더 싸게 하는 구현(`experiment/edge-t2xr-selection-cost`). 뒤쪽은 시간을 재지 않았다
- native T2x, T2x Reprojected(④), T2x-R Fast 항목과 SMAA 패널의 Temporal 선택. 비교 기준이라 연구 브랜치에만 있다
- 패스별 GPU 타이머, 검증 harness. harness는 `validation/final-smaa-demo-edge-t2xr`에만 있다
- 화면 밖 history 수정(`b616dbc`), shader lifetime 수정, material publication 수정. 이유는 d5b6396의 이 문서와 같다

`P` 키 스크린샷(ee0020d에 이미 있던 기능)은 G-buffer 출력 색을 저장하므로 SMAA 계열에서는 AA 전 화면이 저장된다. 원본 동작이라 고치지 않았다.

## 남은 한계

- 물체 velocity는 강체만 다룬다. 엔진이 물체의 이전 world 행렬을 넘겨줘야 하고 변형되는 물체와 반투명 물체에는 velocity가 없다. 연구에서 확인한 움직이는 물체는 Bistro 스쿠터 하나, 경로 하나다.
- 카메라가 움직이는 구간에서 같은 공간 SMAA의 T2x-R보다 빠른 폭은 작다. PH를 넣은 뒤 이 구간의 temporal 시간은 A-T2X-R의 86.8%(Bistro), 89.5%(Minecraft), 92.4%(카메라+스쿠터)이고 AA 시간은 A-T2X-R보다 5.25%, 2.81%, 3.04% 짧다. PH 이전에는 카메라+스쿠터 장면 이동 구간이 A-T2X-R과 같거나 조금 느렸다(temporal 100.7%). 정지 구간의 큰 차이는 주로 camera velocity 패스를 건너뛴 데서 나온다(기준 문서 3.22절).
- 카메라와 스쿠터가 함께 움직이는 장면에서 이동 구간 전체 PSNR은 ④보다 0.047 dB 낮았다(원본 SMAA, 기준 문서 3.21절).
- 같은 위상 색 비교는 화면 밝기가 프레임마다 바뀌면 섞지 않는 쪽으로 동작한다. 자동 노출이 바뀌는 동안의 동작은 시험하지 않았다. 연구 캡처는 자동 노출을 즉시 적응시켰다.
- 원본 데모의 엔진 버그로 시작 1~3초 만에 종료 코드 0xC0000409로 꺼지는 일이 있다. 이전 검증(978d7e0)에서 Bistro 실행 직후 Minecraft를 시작한 경우 20번 중 세 번 나왔다. 다시 실행하면 정상으로 돌고 출력에는 영향이 없다. 사용자가 고치지 않고 두기로 했다(2026-12-13). 이번 검증의 다섯 실행에서는 나오지 않았다.
- 창을 최소화한 상태로 시작하면 원본 엔진의 ASSAO(`vaASSAOLite::UpdateTextures`, `Modules/Rendering/Effects/vaASSAOLite.cpp` 345행)에서 접근 위반(0xC0000005)으로 꺼진다. 이번 데모 확인 중 세 번 나왔고 이전 데모 기준선에서 만든 실행 파일(b675a96)도 같은 행에서 꺼졌다. 창 크기가 0이 될 때의 문제로 보이며 고치지 않았다. 일반 창으로 시작한 두 번도 같은 위치에서 꺼졌는데 그때 창이 최소화되었는지는 확인하지 못했다.

## 시간

이 브랜치에서는 시간을 재지 않았다. 같은 셰이더를 쓰는 연구 브랜치 87529f2의 측정(A-ERSP-OV-PH, 2026-12-17~18)을 따른다. 경계 선택 resolve 셰이더는 87529f2와 FXC 바이트가 같다(`validation/final-smaa-demo-ph`). RTX 3060 Ti, 1920×1080 borderless 전체 화면, Ultra, 4,800프레임 × 6회 교차 순서다.

temporal 시간(µs)은 같은 공간 SMAA의 T2x-R(A-T2X-R) 대비다. temporal 시간은 AA 전체 시간에서 같은 실행 T2x-R의 경계, 가중치, neighborhood 시간을 뺀 값이다.

| 장면 | A-T2X-R 이동 / 정지 | `SMAA Adaptive + Temporal` 이동 / 정지 | 비율 |
|---|---|---|---|
| Bistro | 62.5 / 54.8 | 54.3 / 33.1 | 86.8% / 60.5% |
| Minecraft | 64.6 / 55.2 | 57.8 / 35.2 | 89.5% / 63.9% |
| Bistro 카메라+스쿠터 | 62.6 / 54.9 | 57.9 / 33.3 | 92.4% / 60.7% |

AA 시간은 SMAA 패스 전체의 GPU 시간이고 Adaptive 공간 이득을 포함한다. 괄호는 95% 구간이다.

| 장면 | ④ O-T2X-R (µs) | `SMAA Adaptive + Temporal` (µs) | ④ 대비 |
|---|---:|---:|---:|
| Bistro | 161.00 | 137.18 | −14.80% [−15.02, −14.58] |
| Minecraft | 229.67 | 205.91 | −10.35% [−10.50, −10.20] |
| Bistro 카메라+스쿠터 | 161.05 | 138.98 | −13.70% [−14.07, −13.34] |

같은 실행에서 PH 이전 구성(A-ERSP-OV)은 ④ 대비 −11.68%, −8.26%, −10.65%였다. 이전 판의 정식 측정(197a4b5, c46)은 −11.65%, −8.14%, −10.31%였다. 분석은 `D:/SMAAResearchCaptures/c68/analysis/`, 보고서는 연구 브랜치의 `Projects/CMAA2/AutoBench/20261217_212826`(Bistro), `20261217_214154`(Minecraft), `20261218_022911`(카메라+스쿠터)이다.

`SMAA Adaptive`는 같은 프리셋의 원본 SMAA 1x보다 Ultra에서 Bistro 9.3%, Minecraft 6.9% 짧다(High 1.6%, 1.7%, Medium 0.5%, 1.1%, Low 0.2%, 0.4%. 숨김 창 engineering 측정, 기준 문서 3.1절).

## 원본 대비 줄 수

`git diff -w --ignore-blank-lines ee0020d 8faba00`(공백과 빈 줄 변화 제외, 문서 제외) 기준이다.

| 파일 | 추가 | 삭제 |
|---|---:|---:|
| `Projects/CMAA2/SMAA/FusedHistoryRounding.h`(새 파일, 반올림 표) | 519 | 0 |
| `Projects/CMAA2/SMAA/vaSMAAWrapperDX11.cpp` | 248 | 10 |
| `Projects/CMAA2/SMAA/SMAAWrapper.hlsl` | 104 | 4 |
| `Projects/CMAA2/SMAA/EdgeT2xReprojection.hlsl`(새 파일) | 113 | 0 |
| `Projects/CMAA2/SMAA/SMAA.cpp` | 96 | 37 |
| `Projects/CMAA2/SMAA/SMAA.hlsl` | 80 | 12 |
| `Projects/CMAA2/CMAA2Sample.cpp` | 38 | 7 |
| `Modules/Scene/vaScene.cpp` | 34 | 1 |
| `Projects/CMAA2/SMAA/vaSMAAWrapper.h` | 30 | 1 |
| `Modules/Rendering/vaRenderMesh.h` | 25 | 3 |
| `Projects/CMAA2/SMAA/SMAA.h` | 24 | 3 |
| `Modules/Scene/vaScene.h` | 4 | 0 |
| `Projects/CMAA2/CMAA2Sample.h` | 3 | 0 |
| 합계(13개 파일) | 1,318 | 78 |

반올림 표 519줄을 빼면 +799/−78이다. PH(8faba00)는 16d597d 대비 +47/−15다. PH 이전 16d597d는 +1,286/−78(표를 빼면 +767/−78)로, 바꾸기 전 기준선 d5b6396의 +813/−48보다 코드 줄이 46줄 적었다. 16d597d의 d5b6396 대비는 +961/−518(표를 빼면 +442/−518)이고 `SelectedTemporal.hlsl` 144줄, `CatmullRomHistory5Tap.hlsli` 48줄, `vaGBuffer`의 depth 버퍼 교체 12줄이 빠졌다.

## 검증 요약

PH를 넣은 8faba00은 `validation/final-smaa-demo-ph`(7a09f5d, `Docs/Final-SMAA-Demo-PH-Validation/readme-ko.md`)에서 같은 harness와 비교 목록으로 다시 확인했다. 26개 비교가 모두 240/240 바이트 단위로 같았다(프리셋은 c39, `SMAA Adaptive + Temporal` Ultra는 네 장면에서 c45 A-ERSP-OV와 카메라 경로 두 장면에서 c48 A-ERSP, Minecraft S2x는 c39). FXC는 302개 중 301개가 같았다. 경계 선택 resolve 32개는 연구 브랜치 87529f2의 edgeImpl 9 셰이더와 같았고, 다른 하나는 아래와 같은 카메라 velocity 반사 정보다. 프레임별 상태도 아래 표와 같았다. Minecraft 첫 시도가 원본 엔진 버그(0xC0000409)로 시작 직후 꺼져 다시 실행했다.

아래는 PH 이전 16d597d의 검증이다. 자세한 내용은 `validation/final-smaa-demo-edge-t2xr`의 `Docs/Final-SMAA-Demo-Edge-T2xR-Validation/readme-ko.md`에 있다. 검증 대상은 16d597d이고 연구 브랜치 197a4b5와 같은 240프레임 타임라인(정지 60, 이동 120, 정지 60)이다. 시간 측정은 하지 않았다.

| 항목 | 결과 |
|---|---|
| Release x64 빌드 | 16d597d와 검증 커밋 32d79cf 모두 성공 |
| 셰이더 바이트(FXC) | 286개 중 285개 같음. 원본 SMAA와 Adaptive 1x 진입점 176개는 d5b6396과, temporal 진입점 104개와 물체 velocity 셰이더 두 개는 197a4b5와 같다. 카메라 velocity 셰이더는 연구 브랜치에만 있는 상수(`PreviousViewProj2`, 선택 규칙 6, 7, 9용) 때문에 반사 정보만 달랐고 반사 정보를 뺀 컴파일에서는 같았다 |
| 원본 `SMAA` 1x, 프리셋 네 개 | 이전 기준선 검증 캡처(c39)와 Bistro, Minecraft 모두 4 × 240/240 같음 |
| `SMAA Adaptive`, 프리셋 네 개 | c39와 두 장면 모두 4 × 240/240 같음 |
| `SMAA Adaptive + Temporal`, Ultra | 197a4b5의 A-ERSP-OV 캡처(c45)와 Bistro, Minecraft, Bistro 스쿠터(카메라 정지), Bistro 카메라+스쿠터 모두 240/240 같음. 카메라 경로 두 장면은 물체 velocity가 없는 A-ERSP(c48)와도 240/240 같음 |
| `SMAA Adaptive + Temporal`, High, Medium, Low | 비교할 연구 캡처가 없어 찍지 않았다 |
| 원본 `SMAA_S2x`, 프리셋 네 개 | Minecraft 4 × 240/240 같음. Bistro는 같은 빌드를 두 번 찍어도 달라 비교하지 않았다 |
| 프레임별 상태 | 다섯 보고서 모두 FAIL 행 0. temporal 항목은 240프레임 모두 jitter, 카메라가 움직이는 장면에서 velocity 생략 119프레임과 같은 위상 비교 117프레임, 스쿠터 장면에서 61~180프레임에 물체 4개를 다시 그림. 다른 항목은 모두 0 |
| 실제 데모 화면 | AA 목록에 두 항목이 있고 `SMAA Adaptive + Temporal`을 고른 상태로 약 1분 동안 정상으로 그렸다. 데모 UI는 실제 마우스 입력만 받아 설정 파일로 항목을 골랐다 |

카메라+스쿠터 장면의 원본 PNG를 nearest 2배로 열어 본 화면에 스쿠터 이중 윤곽이나 깨진 화소는 없었다. FXAA, CMAA2, MSAA 항목은 코드가 바뀌지 않아 다시 찍지 않았다. `Y`, `T` 키는 입력을 주입해 시험하지 않았다.

## 커밋

- 318f1e3 fix(smaa): clear the SMAA stencil before every spatial pass
- 72f6de5 feat(smaa): add the still phase to SMAA Adaptive + Temporal (16d597d에서 뺌)
- 35c3778 feat(app): add the SMAA Adaptive option
- d5b6396 docs(smaa): describe the final SMAA demo baseline (이 문서의 이전 판)
- 16d597d feat(demo): use Edge T2x-R (A-ERSP-OV) for SMAA Adaptive + Temporal
- f0c8dca docs(demo): describe the Edge T2x-R (A-ERSP-OV) demo baseline
- 8faba00 feat(demo): read the previous Edge T2x-R selection from an R8 flag
- 이 문서를 고친 커밋(코드 변경 없음)
