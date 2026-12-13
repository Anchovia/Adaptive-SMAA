# Edge T2x-R 선택 화소 마스크 캡처

작성 2026-12-14. 결과보고서 그림용으로 Edge T2x-R(ERSP)이 resolve할 화소를 흰색과 검은색 마스크로 저장했다. 브랜치 `validation/edge-t2xr-selection-mask-figure`, `experiment/edge-t2xr-selection-cost`(bbeed56)에서 분기했다.

## 바꾼 것

- `FusedT2xReprojection.hlsl`의 `EDGE_SELECT_ONLY 1` 진단(검증 모드 `O-ERSP-SO`)이 선택 결과를 출력 alpha에만 쓰던 것을 화면 출력 RGB에 흰색(선택)과 검은색(비선택)으로 쓰게 바꿨다. PNG 저장은 RGB만 남겨 alpha로는 마스크를 볼 수 없었다.
- history(SV_TARGET1)는 그대로 공간 결과다. 선택 검사는 현재 경계, 재투영한 이전 경계, 이전 프레임 색과의 차이 band(3/255~32/255)를 ERSP와 같은 입력으로 한다. 같은 위상 색 비교는 resolve 단계의 검사라 마스크에 들어가지 않는다. 마스크는 같은 위상 검사 전의 선택 화소다.
- 다른 모드의 셰이더와 출력은 바뀌지 않는다. 이 진단은 시간 측정에 쓰지 않는다.

## 캡처

`D:/SMAAResearchCaptures/c49/mask-{bistro,minecraft}-try1`. 1920×1061 숨김 창, 240프레임(정지 0~59, 이동 60~179, 정지 180~239), 원본 SMAA Ultra. 같은 실행의 O-ERSP는 c48 캡처와 두 장면 240/240 PNG가 같았다.

## 선택 화소 비율 (마스크의 흰 화소, 화면 대비)

| 장면 | 정지 f0–59 | 이동 f60–179 (최대) | 정지 f180–239 | 240프레임 평균 |
|---|---:|---:|---:|---:|
| Bistro | 12.99% | 13.97% (14.92%) | 14.14% | 13.77% |
| Minecraft | 16.68% | 55.72% (69.49%) | 60.13% | 47.06% |

Minecraft는 블록 텍스처의 세부가 이전 프레임 색과의 차이 band에 많이 걸려 이동 중 화면의 절반 넘게 선택된다. 선택 경로(최종 조합)의 resolve 화소 비율(Bistro 2.98%, Minecraft 19.96%)보다 높다. 경계 선택이 Minecraft에서 resolve를 크게 줄이지 못한 이유(단계별 시간 문서)와 맞는다.
