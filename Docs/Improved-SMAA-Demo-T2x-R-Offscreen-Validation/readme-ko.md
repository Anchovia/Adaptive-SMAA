# 개선된 SMAA 데모 T2x-R + 화면 밖 history 거부 검증

브랜치

- `validation/improved-smaa-demo-t2x-r-offscreen` (이 문서, T2x-R 검증 `validation/improved-smaa-demo-t2x-r` 2db109b 위에 b616dbc를 옮겨 왔다)
- `validation/improved-smaa-demo-t2x-r-offscreen-translation` (평행 이동 경로 검증, 화면 밖 history 검증 fd02e2d 위에 T2x-R 커밋 c044670을 옮겨 왔다)
- `experiment/improved-smaa-demo-t2x-r-offscreen` f334bd5 (검증 대상, T2x-R 브랜치 b675a96에 b616dbc를 옮겨 왔다)
- `experiment/improved-smaa-demo-t2x-r` b675a96, `experiment/improved-smaa-demo-offscreen-history` b616dbc

T2x-R 항목을 더한 데모에 화면 밖 history 거부 수정을 넣은 빌드가 두 브랜치의 출력을 각각 그대로 지키는지 확인했다. 타임라인(c28~c34와 같은 240프레임)은 이 브랜치의 harness로, 평행 이동 일곱 경로(c33과 같은 경로)는 평행 이동 검증 브랜치의 harness로 찍었다. 시간 측정은 하지 않았다.

## 확인한 것

| 항목 | 방법 | 결과 |
|---|---|---|
| Release x64 빌드 | MSBuild `CMAA2.sln`, Release x64 | 실험 브랜치와 두 검증 브랜치 모두 성공. 실행 파일 SHA-256은 실험 브랜치 `3A213474…`, 이 브랜치 `B00C1034…`, 평행 이동 검증 `53E6A7BA…`다 |
| 셰이더 | `Tools/Validation/audit_t2xr_offscreen_shaders.py`, FXC 10.0.26100.0, 데모와 같은 매크로 | b675a96과 비교해 원본 SMAA 44/44, T2x-R 빌드(SMAA_REPROJECTION=1) 44/44, 카메라 속도 1/1, Adaptive SMAA와 선택 경로 68/72가 같은 DXBC다. 다른 4개는 `SelectedResolveVelocityCross5PS`의 LOW, MEDIUM, HIGH, ULTRA다. Adaptive SMAA와 선택 경로 72개는 b616dbc와 모두 같다 |
| T2x-R | 타임라인 PNG를 T2x-R 브랜치 검증 캡처(c34)와 SHA-256 비교 | 두 장면 모두 Ultra, High, Medium, Low 240/240, T2xR-Reset150 150~239 90/90, Switch-T2xR-O1X 240/240, Switch-T2xR-AT 0~89와 150~239 180/180 같음 |
| 원본 SMAA 1x와 Temporal 끔 | O-1X·High·Medium·Low는 c29 SMAA 1X, ATOff-*는 c29 Adaptive 1X와 비교 | 두 장면 모두 8개 비교가 240/240 같음 |
| Adaptive + Temporal 정지 구간 | 0~59프레임을 Ultra는 c28, High·Medium·Low는 c30과 비교 | 두 장면 모두 60/60 같음 |
| Adaptive + Temporal 전체 | 240프레임을 b616dbc 빌드로 같은 타임라인을 찍은 c35와 비교 | 두 장면 모두 네 프리셋 240/240 같음 |
| 전환 | Switch-T2xR-AT 90~149를 같은 실행의 AT-Reset90과 비교 | 두 장면 모두 60/60 같음 |
| 평행 이동 일곱 경로 | 평행 이동 검증 빌드로 Off와 On을 찍어 c33(b616dbc 빌드)과 네 조건 전 프레임, camera.csv 비교(`compare_runs_identical.py`) | TODO_TR |
| 프레임별 상태 | harness가 매 프레임 AA 항목, 프리셋, Adaptive 여부, 선택 경로, T2x-R, jitter, temporal 텍스처, history 출력 교체를 확인 | 모든 실행의 모든 mode와 프레임에서 PASS |

새 PNG는 모두 청크 CRC 검사를 통과했다. 타임라인 판정은 `Tools/Validation/verify_t2xr_offscreen.py`가 한다(`verify-bistro.json`, `verify-minecraft.json`). 평행 이동 판정은 평행 이동 검증 브랜치의 `Docs/Improved-SMAA-Demo-T2x-R-Offscreen-Translation/`에 있다.

## Adaptive + Temporal 이동 프레임과 c28

화면 밖 거부는 history 위치(uv − v)가 화면 밖인 화소에만 작용하므로 정지 프레임은 바뀌지 않는다. 연구에서 시간을 잰 최종 조합(c28)과 비교해 이동 구간 60~239프레임 가운데 몇 프레임이 달라졌는지 세었다. Ultra는 c28, High·Medium·Low는 c30과 비교했다.

| 장면 | Ultra | High | Medium | Low |
|---|---:|---:|---:|---:|
| Bistro | 0/180 | 0/180 | 0/180 | 0/180 |
| Minecraft | TODO_MC | | | |

TODO_MC_TEXT

## 판정을 다시 돌린 것

Bistro 첫 판정에서 AT-Medium과 b616dbc 빌드 비교가 239/240(첫 차이 frame_00146.png)으로 나와 연속 실행이 멈췄다. 세 파일(c36 새 캡처, c35 b616dbc 빌드, c30)의 146번 프레임 SHA-256을 다시 계산하니 모두 `0fa76bc6c757…`였고 화소 차이도 0이었다. 145, 147번도 같았다. 판정을 다시 두 번 돌렸고 두 번 모두 240/240 같았다. 파일을 읽는 도중의 일시적 오류로 보이지만 원인은 확인하지 못했다. 첫 판정 결과는 `D:\SMAAResearchCaptures\c36\verify-bistro-run1-mismatch.json`에 남겼다.

## 실행 기록

TODO_RUNS

각 실행은 CMAA2 프로세스 0개, GPU P8, 60초 이상 입력 없음을 확인한 독립 프로세스 하나였고 끝난 뒤 남은 CMAA2 프로세스는 0개였다.

창 크기가 바뀐 두 실행이 있었다. b616dbc 빌드 Minecraft 첫 실행은 AT-Low 101프레임부터, 합친 빌드 Bistro 첫 실행은 ATOff-Low 224프레임부터 창 안쪽 크기가 1920×1061에서 1902×1039로, 이어서 1902×1001로 바뀌었다. 앱의 프레임별 크기 검사가 두 실행을 실패로 판정했고 크기가 바뀐 원인은 확인하지 못했다. b616dbc Minecraft 첫 실행에서 크기가 바뀌기 전에 찍은 AT-Ultra, High, Medium은 다시 찍은 실행과 240/240 같았다. 이후 두 harness는 창 크기가 1920×1061이 아니면 크기를 되돌리고 그 mode를 warm-up부터 다시 찍도록 고쳤다(한 mode가 저장 구간에서 다섯 번 넘게 다시 시작하면 실패). 다시 찍은 실행에서는 크기 변화가 없었다.

실행 스크립트도 고쳤다. 전에는 CMAA2 프로세스를 입력 없음 대기 전에 한 번만 확인했다. 지금은 입력 없음 대기 뒤와 GPU P8 대기 뒤에 다시 확인하고 CMAA2가 열려 있거나 입력이 있거나 GPU가 바쁘면 실패하지 않고 다시 기다린다. `-WaitForIdleMinutes`가 지나야 멈춘다.

## 저장 공간 때문에 지운 프레임

D 드라이브 여유 공간이 15 GB 안쪽이라 검증을 마친 뒤 기준 캡처와 바이트까지 같은 프레임을 지웠다. 지우기 전에 프레임별 SHA-256과 기준 파일 경로를 manifest로 남겼고 기준 파일(c28, c29, c30)은 그대로 있다(`Tools/Validation/prune_identical_modes.py`).

- `pruned-c36-bistro.json`, `pruned-c36-minecraft.json`: 합친 빌드의 O-1X·High·Medium·Low와 ATOff 네 프리셋(c29와 같음)
- `pruned-c35-bistro.json`, `pruned-c35-minecraft.json`, `pruned-c35-minecraft-run1.json`: b616dbc 빌드의 같은 8개 mode. 그 빌드의 AT-Toggle, AT-Reset150은 이번 비교에 쓰지 않아 지웠다
- `pruned-c31-bistro.json`, `pruned-c31-minecraft.json`: 이전 toggle 검증 캡처(c31)에서 c29, c30과 같았던 12개 mode
- 평행 이동 일곱 경로는 c33과 모든 프레임이 같다는 판정 뒤 프레임 폴더를 지우고 camera.csv와 보고서만 남겼다

T2x-R, 전환, AT 네 프리셋과 기준 실행 프레임은 남겼다.

## 검증용으로만 바꾼 것

- 이 브랜치: `verify_t2xr_offscreen.py`, `audit_t2xr_offscreen_shaders.py`, `run_t2xr_offscreen_checks.py`(남은 캡처를 순서대로 돌리고 판정과 정리를 하는 스크립트), `prune_identical_modes.py`의 `--modes`, 실행 스크립트의 대기와 `-Root`(다른 worktree의 빌드를 같은 규칙으로 실행), harness의 창 크기 복구
- 평행 이동 검증 브랜치: `compare_runs_identical.py`, 실행 스크립트의 대기, harness의 창 크기 복구

## 한계

- T2x-R의 High·Medium·Low는 T2x-R 브랜치 출력과 같은지만 확인했다. 연구 기준은 Ultra(c28, c29의 O-T2X-R)에만 있다.
- 실제 키 입력은 이번에 다시 하지 않았다. C++ 변경이 없고 키 처리 코드는 T2x-R 브랜치와 같다.
- FXAA, CMAA2, MSAA, S2x는 다시 찍지 않았다. 코드와 셰이더가 그대로다.

## 자료

- 이 폴더의 `verify-bistro.json`, `verify-minecraft.json`, `fxc-audit.json`, `runs.json`, `pruned-*.json`
- 캡처(Git에 넣지 않음)
  - 합친 빌드 타임라인: `D:\SMAAResearchCaptures\c36\cap-b\capture\bistro\20261125_203545`, TODO_MC_PATH
  - 합친 빌드 평행 이동: `D:\SMAAResearchCaptures\c36\comb-*`
  - b616dbc 빌드 타임라인: `D:\SMAAResearchCaptures\c35\ref-b616-b\capture\bistro\20261125_190759`, `ref-b616-m\capture\minecraft\20261125_200127`
- 비교 기준
  - c34(T2x-R 브랜치): `D:\SMAAResearchCaptures\c34\cap-b\capture\bistro\20261125_182416`, `cap-m\capture\minecraft\20261125_183943`
  - c33(b616dbc 평행 이동): `D:\SMAAResearchCaptures\c33\fix-*`
  - c28: `D:\SMAAResearchCaptures\c28\ac\capture\bistro\20261120_210101`, `minecraft\20261120_210421`
  - c29 SMAA 1X와 Adaptive 1X: `D:\SMAAResearchCaptures\c29\acm-1x\spatial\bistro\20261120_234822`, `minecraft\20261120_235212`
  - c30: `D:\SMAAResearchCaptures\c30\cap-b\capture\bistro\20261124_162100`, `cap-m\capture\minecraft\20261124_162635`
