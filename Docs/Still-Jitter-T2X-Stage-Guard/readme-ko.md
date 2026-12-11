# 정지 구간 T2x 단계: 이동 첫 프레임 보호와 3×3 clamp

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(2026-12-09)다. 최종 조합(A+선택 경로+Cross5)의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서는 그 위에 얹은 후속 실험의 기록이다.

브랜치 `experiment/still-jitter-t2x-stage-guard`는 `experiment/still-jitter-t2x-stage`의 `e22db80`에서 분기했다. 2026-12-12에 구현하고 쟀다. 정지 단계 자체의 설명과 stage1/stage4 결과는 부모 브랜치의 `Docs/Still-Jitter-T2X-Stage/readme-ko.md`에 있다.

## 관련 브랜치

| 브랜치 | 끝 커밋(작성 시점) | 내용 |
|---|---|---|
| `experiment/adaptive-selected-cross5` | `4a26f7c` | 최종 조합이다. |
| `experiment/still-jitter-t2x-stage` | 별도 문서 | 정지 구간 T2x 단계(stage1, stage4)다. |
| `experiment/still-jitter-t2x-stage-guard` | 이 문서 커밋 | 이동 첫 프레임 보호(guard)와 3×3 clamp를 더했다. |
| `experiment/still-jitter-t2x-stage-immediate` | 별도 문서 | 지터 결정을 그 프레임의 카메라로 바로 하는 판(Now)이다. |
| `experiment/still-jitter-t2x-stage-depth-gate` | 별도 문서 | Now 판에 3×3 depth 검사를 더했다. |
| `experiment/still-jitter-t2x-stage-phase-depth` | 별도 문서 | Now2에 같은 위상 depth 검사를 더했다. |
| `experiment/still-jitter-t2x-stage-phase-hybrid` | 별도 문서 | 같은 위상 검사의 처음 세 프레임을 3×3 검사로 보완하고 depth 복사를 줄였다. 전체 결론은 그 문서에 있다. |

## 왜 했나

stage1에는 두 문제가 남았다. 지터가 앞 프레임 끝에서 정해져서 카메라가 처음 움직인 f61에도 혼합이 돌아 앞 프레임이 번졌다(Minecraft f61 고스트 화소 16,622개). 또 카메라 velocity만 쓰므로 카메라가 멈춘 동안 움직이는 물체에 ④와 같은 잔상이 생겼다. 두 가지를 각각 막는 장치를 독립 옵션으로 더했다.

## 바꾼 것

| 커밋 | 내용 |
|---|---|
| `45ab5d4` | SMAA 폴더. guard와 clamp 옵션, clamp technique를 더했다. |
| `e64affa` | 하니스에 두 mode(`+StillT2X1Guard`, `+StillT2X1GuardClamp`), 경로 검사, PNG 저장 실패 행을 더했고 분석 도구가 두 mode를 읽게 했다. FXC 감사 결과는 `fxc-audit.json`이다. |

- guard는 stage1에서 정지 단계 프레임인데 이번 프레임의 정지 프레임 수가 0이면(카메라가 막 움직였으면) 혼합을 건너뛴다. 그 프레임의 지터와 `MODE_SMAA_T2X`는 그대로 남는다.
- clamp는 guard에 더해 혼합 전에 앞 프레임 색을 현재 공간 결과 3×3 이웃의 채널별 최소·최대로 자른다. 선택 resolve의 필터 (a)와 같은 방식이다.

mode 이름이 길어 PNG 경로가 MAX_PATH(260자)를 넘었다. 그래서 이름을 줄였고, 그래도 넘는 경우를 잡도록 PNG 저장이 실패하면 보고서에 `failed_png` 행을 쓴다.

## 확인

- Release x64 빌드가 통과했다(실행 파일 `F649542DC9A8C705…`). 경고는 원래 있던 C4834와 C4100뿐이다.
- FXC 감사에서 기존 328개 바이트코드가 그대로였고 새 technique 32개가 컴파일됐다.
- 두 장면 6-mode 캡처에서 부모와 같은 네 mode(④, 최종 조합, stage1, stage4)는 부모 실행 파일 캡처와 240/240 바이트 단위로 같았다. ④와 최종 조합은 c28 캡처와도 같았다.
- 경로 검사에서 guard와 clamp는 정지 단계 118프레임, 혼합을 건너뛴 프레임은 f61 하나로 예상과 맞았다.
- 스트레스 장면 첫 캡처(`sjcs`, `20261212_053501`)는 clamp mode의 PNG 경로가 262자라 실패했다. 짧은 출력 경로 `D:\SMAA37`로 다시 캡처했고(`om`, `20261212_055210`, 실패 행 0) 나머지 6 mode는 실패한 실행과 바이트 단위로 같았다.

| 레이블 | 단계 | 장면 | 보고서 |
|---|---|---|---|
| `sjc` | Capture | Bistro / Minecraft | `20261212_052902` / `20261212_053135` |
| `om` | Capture | object-motion | `20261212_055210` |
| `sjct` | Smoke | Bistro / Minecraft | `20261212_053631` / `20261212_054658` |
| `sjcb` | Benchmark | Bistro / Minecraft | `20261212_053713` / `20261212_054734` |

## 품질

기준 영상, 구간, 고스트 판정은 부모 문서와 같다. 이동 첫 프레임 f61만 따로 보면 아래와 같다.

| 장면, 프레임 | ④ | 최종 조합 | stage1 | guard | clamp |
|---|---:|---:|---:|---:|---:|
| Minecraft f61 PSNR(dB) | 34.74 | 36.77 | 34.89 | 35.07 | 35.05 |
| Minecraft f61 고스트 화소 | 9,874 | 5,029 | 16,622 | 10,867 | 10,841 |
| Minecraft f62 고스트 화소 | | 3,787 | 8,583 | 5,433 | |
| Bistro f61 PSNR(dB) | | 40.88 | 41.10 | 40.22 | |
| Bistro f61 고스트 화소 | | 117 | 1,278 | 1,473 | |

구간 평균 PSNR에서 guard는 stage1과 같았다(정지 안정 Bistro 42.21, Minecraft 36.82 dB). clamp는 42.12, 36.78 dB로 조금 낮았다. clamp만 정지 안정 구간의 인접 프레임 변화가 0이 아니었다(Bistro 0.122, Minecraft 0.118). f230과 f231 사이에 Bistro 180,219화소(24 초과 126화소, 최대 133), Minecraft 139,917화소(24 초과 259화소, 최대 152)가 바뀌었고 f230과 f232는 같았다. 두 프레임 주기로 번갈아 바뀐다.

스트레스 장면 object-motion 결과는 아래와 같다. 카메라가 고정이라 guard는 stage1과 출력이 같다.

| mode | 전체 PSNR | 날개 MAE | 가리개 경로 MAE | 고스트 화소(날개 / 가리개) |
|---|---:|---:|---:|---:|
| ④ | 39.23 | 2.270 | 0.855 | 3,734 / 1,616 |
| 최종 조합 | 41.65 | 0.745 | 0.745 | 0 / 0 |
| stage1, guard | 38.14 | 2.466 | 1.034 | 3,822 / 1,731 |
| clamp | 41.35 | 1.016 | 0.718 | 812 / 385 |

원본 PNG를 nearest로 직접 보고 확인한 것은 아래와 같다. 시트는 `D:/SMAAResearchCaptures/c37/inspection/zoom-sjc/`와 `stress-sjc/`에 있다.

- Minecraft f61 (1200,880): stage1의 초록 번짐이 guard와 clamp에는 없었고 최종 조합과 비슷하게 보였다.
- 그래도 Minecraft (1400,776)와 Bistro (966,470)의 f61에서 guard는 최종 조합과 미세하게 달랐다. 혼합 없이 한 위상의 T2x 영상만 남아 경계의 AA가 반쯤 약해진 모습이다. Bistro f61에서 guard가 stage1보다 PSNR과 고스트 수 모두 나쁜 이유다.
- 정지 안정 구간에서 clamp의 Minecraft 이음매 선은 어두운 부분의 위치가 프레임마다 바뀌었다. 재생하면 30 Hz로 반짝인다. Bistro에서도 같은 현상이 있으나 덜 보였다.
- 스트레스 장면 f100~105에서 stage1과 guard의 날개는 ④처럼 반투명한 두 겹이었고 clamp는 최종 조합처럼 한 겹으로 또렷했다.

## 시간

조건은 부모 문서와 같다(RTX 3060 Ti, 드라이버 621.24, 숨김 창, 4,800프레임 × 6회, engineering).

| mode | Bistro AA(ms) | Bistro 정지 구간 | Minecraft AA(ms) | Minecraft 정지 구간 |
|---|---:|---:|---:|---:|
| ④ | 0.1631 | 0.1591 | 0.2336 | 0.2131 |
| 최종 조합 | 0.1262 | 0.1220 | 0.2265 | 0.1978 |
| stage1 | 0.1452 | 0.1586 | 0.2490 | 0.2403 |
| guard | 0.1454 | 0.1589 | 0.2486 | 0.2404 |
| clamp | 0.1734 | 0.2131 | 0.2749 | 0.2912 |

| 비교 | Bistro | Minecraft |
|---|---:|---:|
| guard / ④, 전체 | −10.84 ± 0.38% | +6.43 ± 0.15% |
| clamp / ④, 전체 | +6.36 ± 0.44% | +17.67 ± 0.91% |
| clamp / 최종 조합, 정지 구간 | +74.67 ± 1.46% | +47.23 ± 0.59% |

혼합 pass는 clamp가 Bistro 0.092 ms, Minecraft 0.093 ms로 clamp 없는 판(0.036, 0.038 ms)보다 약 0.057 ms 길었다.

## 결론

guard는 f61의 눈에 보이는 번짐을 없앴지만 그 프레임이 한 위상의 T2x 영상으로 남는다. Minecraft에서는 고스트가 stage1보다 35% 줄었으나 최종 조합의 두 배였고, Bistro에서는 오히려 stage1보다 나빴다. 지터를 그대로 두고 혼합만 빼는 방식으로는 이 프레임을 고칠 수 없다. 그래서 immediate 브랜치에서 지터 결정 자체를 그 프레임의 카메라로 하게 바꿨다.

clamp는 카메라가 멈춘 동안 움직이는 물체의 잔상을 크게 줄였다(날개 고스트 3,822 → 812화소). 그러나 정지 안정 구간에 두 프레임 주기의 반짝임을 새로 만들었다. 정지 구간 화질을 올리려고 넣은 단계가 정지 구간을 흔들리게 하므로 채택하지 않는다. 비용도 정지 프레임마다 약 0.057 ms 더 든다. 물체 잔상은 depth-gate, phase-depth, phase-hybrid 브랜치에서 depth 변화로 다시 막아 봤다.

이 폴더의 `quality-sjc.json`, `stress-object-motion-sjc.json`은 `D:/SMAAResearchCaptures/c37/analysis/`의 분석 결과를 복사한 것이다. 시간 결과는 부모 브랜치 폴더의 `timing-bench.json`, `timing-smoke.json`과 같은 실행이다. 캡처 PNG는 `D:/SMAAResearchCaptures/c37/`와 `D:/SMAA37/`에 있고 Git에는 넣지 않았다.
