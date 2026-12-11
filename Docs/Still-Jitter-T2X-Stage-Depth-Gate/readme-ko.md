# 정지 구간 T2x 단계: 3×3 depth 검사

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(2026-12-09)다. 최종 조합(A+선택 경로+Cross5)의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서는 그 위에 얹은 후속 실험의 기록이다.

브랜치 `experiment/still-jitter-t2x-stage-depth-gate`는 `experiment/still-jitter-t2x-stage-immediate`의 `5152f62`에서 분기했다. 2026-12-12에 구현하고 쟀다. 정지 단계와 Now2의 설명은 부모 브랜치 문서들에 있다.

## 관련 브랜치

| 브랜치 | 끝 커밋(작성 시점) | 내용 |
|---|---|---|
| `experiment/adaptive-selected-cross5` | `4a26f7c` | 최종 조합이다. |
| `experiment/still-jitter-t2x-stage` | 별도 문서 | 정지 구간 T2x 단계(stage1, stage4)다. |
| `experiment/still-jitter-t2x-stage-guard` | 별도 문서 | 이동 첫 프레임 보호(guard)와 3×3 clamp다. |
| `experiment/still-jitter-t2x-stage-immediate` | 별도 문서 | 지터를 그 프레임의 카메라로 바로 정한다(Now). |
| `experiment/still-jitter-t2x-stage-depth-gate` | 이 문서 커밋 | Now2에 3×3 depth 검사를 더했다. |
| `experiment/still-jitter-t2x-stage-phase-depth` | 별도 문서 | Now2에 같은 위상 depth 검사를 더했다. |
| `experiment/still-jitter-t2x-stage-phase-hybrid` | 별도 문서 | 같은 위상 검사의 처음 세 프레임을 3×3 검사로 보완하고 depth 복사를 줄였다. 전체 결론은 그 문서에 있다. |

## 왜 했나

정지 단계는 카메라 velocity만 보고 앞 프레임을 섞는다. 카메라가 멈춘 동안 물체가 움직이면 그 자리의 앞 프레임 색은 다른 물체의 것이다. 스트레스 장면에서 stage1과 Now2의 날개 고스트는 3,822화소로 ④(3,734)와 같았다. clamp는 이 잔상을 줄였지만 정지 화면에 두 프레임 주기의 반짝임을 만들었다. 색 대신 depth로 물체가 바뀐 화소를 찾으면 정지 화면의 색에는 손대지 않고 잔상만 막을 수 있다고 봤다.

## 바꾼 것

| 커밋 | 내용 |
|---|---|
| `6072ceb` | SMAA 폴더. 정지 단계 혼합에 depth 검사 technique를 더했다. |
| `029bd96` | 하니스 mode `+StillT2X2NowDepth`, 경로 검사, 분석 도구, FXC 감사 결과(`fxc-audit.json`). |

- 매 프레임 depth를 복사해 다음 프레임에 앞 프레임 depth로 쓴다. 선택 경로의 필터 (b)가 쓰는 복사와 같은 자원이다.
- 혼합할 때 현재 화소의 view depth와 앞 프레임의 같은 화소, 이어서 3×3 이웃의 depth를 비교한다. 허용 오차는 0.01 + 0.005·z다. 하나도 맞지 않으면 그 화소는 혼합하지 않고 현재 결과를 쓴다.
- 지터 결정이 그 프레임의 카메라로 이뤄지는 Now 판에서만 켤 수 있다. 다른 조합은 오류로 막았다.

## 확인

- Release x64 빌드가 통과했다(실행 파일 `139567BCE991E94E…`). 경고는 원래 있던 C4834와 C4100뿐이다.
- FXC 감사에서 기존 328개 바이트코드가 그대로였고 새 technique 48개가 컴파일됐다. 기존 정지 단계 technique 32개는 `e64affa`와 같았다.
- 세 장면 모두 결과 행에 실패가 없었고 끝난 뒤 남은 CMAA2 프로세스는 0개였다. 앞 브랜치와 같은 8개 mode는 Now 실행 파일 캡처와 240/240 바이트 단위로 같았다. 스트레스 장면의 SS-Reference도 같았다.
- 경로 검사에서 NowDepth는 정지 단계 117프레임(스트레스 장면 238프레임)으로 Now2와 같았다.

| 레이블 | 단계 | 장면 | 보고서 |
|---|---|---|---|
| `sjd` | Capture | Bistro / Minecraft | `20261212_063518` / `20261212_063952` |
| `od` | Capture | object-motion | `20261212_064359` |

시간은 phase-depth 브랜치의 실행 파일로 쟀다. 그 실행 파일의 NowDepth 출력은 이 브랜치 캡처와 세 장면 모두 240/240 같았다. 결과는 phase-depth 문서에 있다.

## 품질

스트레스 장면에서는 잔상이 줄었다.

| mode | 전체 PSNR | 날개 MAE | 가리개 경로 MAE | 고스트 화소(날개 / 가리개) |
|---|---:|---:|---:|---:|
| ④ | 39.23 | 2.270 | 0.855 | 3,734 / 1,616 |
| 최종 조합 | 41.65 | 0.745 | 0.745 | 0 / 0 |
| Now2 | 38.14 | 2.466 | 1.034 | 3,822 / 1,731 |
| clamp | 41.35 | 1.016 | 0.718 | 812 / 385 |
| NowDepth | 41.18 | 1.132 | 0.737 | 921 / 423 |

그러나 Bistro와 Minecraft에서 NowDepth는 Now2와 같은 프레임이 f0~1과 이동 구간 일부(Bistro f99~181, Minecraft f133~181)뿐이었다. 장면에 움직이는 물체가 없는데도 정지 프레임마다 화소가 바뀌었다.

| 장면, 프레임 | Now2와 다른 화소 | 그중 8 초과 | PSNR Now2 | PSNR NowDepth | PSNR 최종 조합 |
|---|---:|---:|---:|---:|---:|
| Bistro f30 | 11,741 | 1,043 | 42.737 | 42.572 | 39.984 |
| Bistro f230 | 13,471 | 1,129 | 42.206 | 42.007 | 39.423 |
| Minecraft f30 | 9,111 | 2,188 | 39.054 | 38.931 | 36.613 |
| Minecraft f230 | 12,401 | 3,611 | 36.820 | 36.730 | 34.858 |

바뀐 화소만 보면 기준 영상과의 평균 오차가 Now2보다 컸다(Bistro 9.95 → 15.95, Minecraft 8.96 → 12.15). 화면의 약 0.6%에서 혼합이 빠진 것이다.

원본 PNG를 nearest로 직접 보고 확인한 것은 아래와 같다. 시트는 `D:/SMAAResearchCaptures/c37/inspection/zoom-sjd/`와 `stress-sjd/`에 있다.

- Bistro 의자와 탁자 다리 (1288,584) f228~233, 6배: Now2에서 매끈하던 얇은 다리와 등받이가 NowDepth에서는 조각나고 계단이 진 모양이었다. 이 위치에서는 프레임 사이 차이가 눈에 띄지 않았다.
- Minecraft 흙과 풀 경계 (1732,480) f228~233, 6배: NowDepth의 경계선이 Now2보다 진하고 최종 조합에 가까웠다. 조각난 모양은 보이지 않았다.
- 정지 안정 구간의 인접 프레임 변화가 Now2는 0인데 NowDepth는 Bistro 0.024, Minecraft 0.032였다. f228과 f229 사이에 Bistro 17,172화소(8 초과 906화소, 최대 111), Minecraft 12,740화소(8 초과 1,697화소, 최대 221)가 바뀌었고 f228과 f230은 같았다. 두 프레임 주기로 번갈아 바뀐다.
- 차이가 가장 큰 Minecraft 나뭇잎 사이 하늘 틈 (1637,981), 12배: NowDepth에서는 짝수 프레임에 2화소, 홀수 프레임에 1화소 폭으로 번갈아 보였다. Now2와 phase-depth 판은 여섯 프레임 모두 2화소였다. Bistro 탁자 모서리 (940,550)에서도 NowDepth의 밝은 모서리 색이 프레임마다 조금씩 바뀌었다. 시트는 phase-depth 실행의 `inspection/zoom-sjp/`에 있다.
- 스트레스 장면 날개 f100~105: Now2의 반투명한 두 겹은 사라졌지만 지나간 날개 자리에 얇은 윤곽선이 남았다.

정지 화면에서 두 위상은 서로 다른 화소 중심을 찍는다. 한 위상에서만 닿는 얇은 형상은 두 위상의 depth가 다르므로 3×3 안에서도 맞는 값을 찾지 못한다. 혼합이 정지 화면의 얇은 형상에서 빠지는 이유다. 빠지는 화소가 위상마다 달라서 그 자리는 한 위상의 영상이 번갈아 나온다. 정지 화면에서 두 위상을 섞는 것이 이 단계의 목적이므로 위상이 다른 depth를 비교하는 검사는 이 목적과 맞지 않는다.

## 시간

조건은 부모 문서와 같다(RTX 3060 Ti, 드라이버 621.24, 숨김 창, 4,800프레임 × 6회, engineering). phase-depth 브랜치 실행 파일 `D0A89EA1ECE838AA…`의 한 실행(`sjpb`, Bistro `20261212_070835`, Minecraft `20261212_073141`)에서 모든 mode를 교차 순서로 함께 쟀다. Bistro benchmark 동안에는 CPU에서 품질 분석 스크립트가 함께 돌아 프레임 간격(wall)이 3.2 ms로 늘었다. GPU 시간은 guard 실행 파일로 잰 앞 실행과 ④, 최종 조합, stage1 모두 1% 안쪽으로 같았다.

| mode | Bistro AA(ms) | 정지 구간 | 이동 구간 | Minecraft AA(ms) | 정지 구간 | 이동 구간 |
|---|---:|---:|---:|---:|---:|---:|
| ④ | 0.1616 | 0.1572 | 0.1659 | 0.2324 | 0.2118 | 0.2531 |
| 최종 조합 | 0.1251 | 0.1211 | 0.1292 | 0.2252 | 0.1968 | 0.2537 |
| Now2 | 0.1442 | 0.1574 | 0.1309 | 0.2479 | 0.2395 | 0.2563 |
| NowDepth | 0.1874 | 0.2168 | 0.1580 | 0.2892 | 0.2951 | 0.2833 |

혼합 pass는 NowDepth가 Bistro 0.071 ms, Minecraft 0.070 ms로 Now2(0.035, 0.038 ms)의 약 두 배였다. 이동 구간에서도 NowDepth는 Now2보다 0.027 ms 길었다. 이 판은 depth를 매 프레임 복사하므로 그 비용이 이동 중에도 남는다. 최종 조합 대비 이동 구간 AA 시간은 Bistro +22.28 ± 0.84%, Minecraft +11.68 ± 0.22%였다.

## 결론

3×3 depth 검사는 물체 잔상을 clamp와 비슷한 수준으로 줄였다. 그러나 정지 화면의 얇은 형상에서 혼합을 빼서 Bistro 의자 다리가 조각났고, 혼합이 빠진 화소 일부가 두 프레임 주기로 반짝였다. 정지 구간 PSNR도 Now2보다 0.1~0.2 dB 낮았다. 정지 화면을 흔들리게 하고 구조를 깨는 결함이므로 채택하지 않는다. 같은 위상끼리 depth를 비교하는 판을 phase-depth 브랜치에서 만들었다.

이 폴더의 `stress-object-motion-sjd.json`은 `D:/SMAAResearchCaptures/c37/analysis/`의 분석 결과를 복사한 것이다. Bistro와 Minecraft의 구간 PSNR은 phase-depth 브랜치 폴더의 `quality-sjp.json`에 이 mode까지 함께 들어 있다. 캡처 PNG는 `D:/SMAAResearchCaptures/c37/`와 `D:/SMAA37/`에 있고 Git에는 넣지 않았다.
