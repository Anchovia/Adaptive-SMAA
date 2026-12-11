# 정지 구간 T2x 단계 (최종 조합 위)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(2026-12-09)다. 최종 조합(A+선택 경로+Cross5)의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서는 그 위에 얹은 후속 실험의 기록이다.

브랜치 `experiment/still-jitter-t2x-stage`는 `experiment/adaptive-selected-cross5`의 `4a26f7c`(최종 조합 c28, 기준 문서 안내 커밋)에서 분기했다. 2026-12-12에 구현하고 쟀다. `-R`은 계속 camera/depth reprojection만 뜻한다.

## 관련 브랜치

| 브랜치 | 끝 커밋(작성 시점) | 내용 |
|---|---|---|
| `experiment/adaptive-selected-cross5` | `4a26f7c` | 이 브랜치의 기반인 최종 조합이다. |
| `experiment/still-jitter-t2x-stage` | 이 문서 커밋 | 정지 구간 T2x 단계(stage1, stage4)를 더했다. |
| `experiment/still-jitter-t2x-stage-guard` | 별도 문서 | stage1에 이동 첫 프레임 보호(guard)와 3×3 clamp를 더했다. |
| `experiment/still-jitter-t2x-stage-immediate` | 별도 문서 | 지터 결정을 그 프레임의 카메라로 바로 하는 판(Now)이다. |
| `experiment/still-jitter-t2x-stage-depth-gate` | 별도 문서 | Now 판에 3×3 depth 검사를 더했다. |
| `experiment/still-jitter-t2x-stage-phase-depth` | 별도 문서 | Now2에 같은 위상 depth 검사를 더했다. |
| `experiment/still-jitter-t2x-stage-phase-hybrid` | 별도 문서 | 같은 위상 검사의 처음 세 프레임을 3×3 검사로 보완하고 depth 복사를 줄였다. 전체 결론은 그 문서에 있다. |

## 왜 했나

최종 조합은 SMAA 1X 위에서 지터 없이 선택 화소만 temporal resolve를 한다. 그래서 카메라가 멈춘 구간에서는 ④(O-T2X-R)처럼 두 위상의 표본을 쌓지 못한다. 기준 문서의 측정에서도 정지 구간 PSNR은 ④보다 낮았다. Filmic SMAA(Jimenez 2016)처럼 정지 때만 T2x 표본을 쓰고 이동 때는 지금 방식을 그대로 쓰면 이 차이를 줄일 수 있는지 확인했다.

## 바꾼 것

| 커밋 | 내용 |
|---|---|
| `b46c483` | SMAA 폴더 +137/−5. 정지 구간 T2x 단계를 더했다. |
| `6dc3d9e` | 캡처·시간 하니스, 실행 스크립트 mode 목록, 스트레스 장면(487f5c9에서 가져온 `CMAA2Sample.cpp/.h`의 object-motion 장면)을 더했다. |
| `e22db80` | 분석 도구 7개와 FXC 감사 결과(`fxc-audit.json`)를 더했다. |

동작은 아래와 같다.

1. 지터를 빼고 만든 view-projection이 앞 프레임과 같으면(원소별 상대 오차 1e-6) 정지 프레임 수를 1 늘리고, 다르면 0으로 둔다.
2. 정지 프레임이 N개 이상 이어지면 다음 프레임부터 ±0.25 쌍 지터와 `MODE_SMAA_T2X`(subsample index)를 쓴다. N=1이 stage1, N=4가 stage4다.
3. 그런 프레임에서는 선택 resolve 앞에 화면 전체 두 프레임 혼합을 한 번 돌린다. 앞 프레임의 공간 결과를 uv−v에서 point로 읽고 가중치 0.5 × saturate(1 − sqrt(||v| − |vp||) × scale)로 섞는다. ④의 resolve와 같은 식이다. 결과는 선택 화소 밖의 다음 history가 되고 선택 resolve의 입력이 된다.
4. 지터는 앞 프레임 끝에서 정해진다. 그래서 카메라가 처음 움직인 f61에도 지터와 혼합이 한 번 들어간다.

정지 단계가 아닌 프레임은 최종 조합과 같은 경로를 탄다.

## 확인

- Release x64 빌드가 통과했다. 경고는 원래 있던 C4834(`CMAA2Sample.cpp:165`)와 C4100(`:1627`)뿐이다.
- FXC 감사에서 기존 셰이더 16/16의 바이트코드가 그대로였고 새 technique도 모두 컴파일됐다.
- 캡처는 고정 60 Hz, 정지 60 / 이동 120 / 정지 60프레임, 1920×1061 숨김 창이다. 카메라는 f61~f180에서 앞 프레임과 달라진다.
- ④와 최종 조합의 240프레임은 c28 캡처와 바이트 단위로 같았다(두 장면 모두 240/240).
- 경로 검사에서 정지 단계가 돈 프레임은 stage1 118개(2~61, 182~239), stage4 112개(5~61, 185~239)로 예상과 모두 맞았다.

실행 기록은 아래와 같다. 이 브랜치의 렌더러로 만든 실행 파일은 `B1FD00981EECFF34…`(Bistro 첫 실행만 `F5BD09653A198F0F…`)다. 시간은 guard 브랜치의 실행 파일 `F649542DC9A8C705…`로 쟀다. 그 실행 파일의 stage1/stage4 출력은 이 브랜치 실행 파일의 캡처와 240프레임 모두 바이트 단위로 같았다(`stress-port-regression.json`).

| 레이블 | 단계 | 장면 | 보고서 |
|---|---|---|---|
| `sj` | Capture | Bistro | `20261212_050654` |
| `sj` | Capture | Minecraft | `20261212_051045` |
| `sjs` | Capture | object-motion | `20261212_051548` |
| `sjc` | Capture(guard 실행 파일) | Bistro / Minecraft | `20261212_052902` / `20261212_053135` |
| `sjcb` | Benchmark(guard 실행 파일) | Bistro / Minecraft | `20261212_053713` / `20261212_054734` |

## 품질

기준 영상은 SS-Reference(2배 해상도, 3×3 격자, 8×MSAA, history 없음)다. 구간은 정지 전 f5~59, 이동 f60~179, 정지 전환 f180~209, 정지 안정 f220~239다. 표는 PSNR(dB)이다.

| 장면 | 구간 | O-1X | ④ | 최종 조합 | stage1 | stage4 |
|---|---|---:|---:|---:|---:|---:|
| Bistro | 정지 전 | 39.99 | 42.44 | 39.98 | 42.80 | 42.75 |
| Bistro | 이동 | 39.68 | 40.38 | 40.87 | 40.90 | 40.90 |
| Bistro | 정지 전환 | 39.23 | 41.71 | 39.55 | 42.09 | 41.77 |
| Bistro | 정지 안정 | 39.23 | 41.86 | 39.42 | 42.21 | 42.20 |
| Minecraft | 정지 전 | 36.61 | 38.74 | 36.61 | 39.12 | 39.08 |
| Minecraft | 이동 | 34.73 | 34.35 | 35.93 | 35.92 | 35.92 |
| Minecraft | 정지 전환 | 34.65 | 36.17 | 34.97 | 36.81 | 36.62 |
| Minecraft | 정지 안정 | 34.65 | 36.38 | 34.86 | 36.82 | 36.84 |

경계 영역만 보면 정지 안정 구간 Bistro는 최종 조합 30.56, ④ 33.07, stage1 33.45 dB였고, Minecraft는 32.69, 34.22, 34.66 dB였다. 정지 안정 구간의 인접 프레임 변화는 다섯 mode 모두 0이었다.

원본 PNG를 nearest ×4/×6으로 직접 보고 확인한 것은 아래와 같다. 비교 시트는 `D:/SMAAResearchCaptures/c37/inspection/`(`zoom/`, `zoom-sjc/`)에 있다.

- 정지 안정 구간(f230~235)에서 Bistro 창틀과 의자, Minecraft 블록 이음매의 얇은 선을 stage1/stage4가 ④처럼 이어서 그렸다. 최종 조합은 계단이 보였고 Minecraft의 1픽셀 파란 선이 거의 끊겼다.
- 이동 구간(Bistro f120~125)에서 최종 조합, stage1, stage4는 눈으로 구분되지 않았다.
- 정지 전환에서 Minecraft 파란 선이 단계가 시작된 직후 몇 프레임 동안 점선처럼 보였다(stage1 f183~185, stage4 f186~188). 그 뒤에는 이어졌다.
- 이동 첫 프레임 f61에서 Minecraft (1200,880) 부근에 앞 프레임의 풀 색이 흙 위에 초록으로 번졌다. ④에도 같은 번짐이 있다. 지터가 앞 프레임 끝에서 정해져서 f61에도 혼합이 돈 결과다. f61의 기준 영상 대비 고스트 화소는 stage1 16,622개로 최종 조합 5,029개, ④ 9,874개보다 많았다.

스트레스 장면 object-motion(카메라 고정, 가리개가 미끄러지고 회전 날개가 1.2회/초로 돈다)에서는 단계가 처음부터 끝까지 돈다.

| mode | 전체 PSNR | 날개 MAE | 가리개 경로 MAE | 고스트 화소(날개 / 가리개) |
|---|---:|---:|---:|---:|
| ④ | 39.23 | 2.270 | 0.855 | 3,734 / 1,616 |
| 최종 조합 | 41.65 | 0.745 | 0.745 | 0 / 0 |
| stage1 | 38.14 | 2.466 | 1.034 | 3,822 / 1,731 |
| stage4 | 38.14 | 2.465 | 1.031 | 3,821 / 1,730 |

f100~105 시트에서 stage1의 날개는 ④처럼 반투명한 두 겹으로 보였다. 카메라 velocity만 쓰므로 카메라가 멈춘 동안 움직이는 물체는 막지 못한다.

## 시간

RTX 3060 Ti, 드라이버 621.24, 1920×1061 숨김 창, warm-up 300프레임 뒤 4,800프레임 × 6회(정방향·역방향 교대)다. 분류는 engineering이다. 대괄호 대신 ± 뒤에 반복 6회의 95% 구간을 적었다.

| mode | Bistro AA(ms) | Bistro 정지 구간 | Minecraft AA(ms) | Minecraft 정지 구간 |
|---|---:|---:|---:|---:|
| ④ | 0.1631 | 0.1591 | 0.2336 | 0.2131 |
| 최종 조합 | 0.1262 | 0.1220 | 0.2265 | 0.1978 |
| stage1 | 0.1452 | 0.1586 | 0.2490 | 0.2403 |
| stage4 | 0.1444 | 0.1568 | 0.2489 | 0.2399 |

| 비교 | Bistro | Minecraft |
|---|---:|---:|
| 최종 조합 / ④ | −22.62 ± 0.20% | −3.04 ± 0.72% |
| stage1 / 최종 조합, 전체 | +15.07 ± 0.52% | +9.95 ± 1.11% |
| stage1 / 최종 조합, 정지 구간 | +29.99 ± 0.67% | +21.53 ± 2.25% |
| stage1 / 최종 조합, 이동 구간 | +1.09 ± 0.40% | +0.98 ± 0.33% |
| stage1 / ④, 전체 | −10.96 ± 0.50% | +6.59 ± 0.31% |
| stage1 / ④, 정지 구간 | −0.26 ± 0.84% | +12.79 ± 0.39% |

혼합 pass 자체는 Bistro 0.0355 ms, Minecraft 0.0378 ms였다. WholeFrame은 stage1이 ④보다 Bistro −0.54%, Minecraft +1.98%였다. 이동 구간도 최종 조합보다 1% 안팎 길었다. f61 한 프레임의 혼합만으로는 0.2% 정도라 나머지 원인은 따로 확인하지 않았다.

## 결론

정지 단계는 정지 구간 화질을 ④ 이상으로 돌려놓았다. 정지 안정 PSNR은 최종 조합보다 Bistro 2.79 dB, Minecraft 1.96 dB 높았고 ④보다도 0.35, 0.44 dB 높았다. 이동 구간 화질은 최종 조합과 같았다. N=1과 N=4의 차이는 정지 전환 처음 몇 프레임뿐이었고 나머지는 같았다.

비용은 정지 프레임마다 혼합 pass 약 0.036 ms다. 정지 구간 AA 시간은 Bistro에서 ④와 같아졌고 Minecraft에서는 ④보다 12.8% 길었다. 남은 문제는 두 가지다. 하나는 지터 결정이 한 프레임 늦어 이동 첫 프레임에 앞 프레임이 번지는 것이고, 다른 하나는 카메라가 멈춘 동안 움직이는 물체에 ④와 같은 잔상이 생기는 것이다. 앞의 문제는 guard 브랜치와 immediate 브랜치에서, 뒤의 문제는 guard 브랜치의 clamp와 depth-gate, phase-depth, phase-hybrid 브랜치에서 다뤘다.

## 산출물

이 폴더의 `quality.json`, `stress-object-motion.json`, `timing-bench.json`, `timing-smoke.json`, `stress-port-regression.json`은 `D:/SMAAResearchCaptures/c37/analysis/`의 분석 결과를 복사한 것이다. 캡처 PNG는 `D:/SMAAResearchCaptures/c37/`와 `D:/SMAA37/`에 있고 Git에는 넣지 않았다.
