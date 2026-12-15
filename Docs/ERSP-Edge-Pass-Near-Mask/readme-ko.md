# Edge T2x-R 경계 근처 마스크를 edge 패스에서 만들기 (2026-12-15)

> 최신 결과 기준 문서는 `Deliverables/SMAA-Paper-Reference-Summary-ko.md`(작업 폴더 `C:/Users/USER/Desktop/research`, Git에 넣지 않음)다. Adaptive SMAA와 temporal 구성의 품질, 시간, 결정 상태는 그 문서를 따른다. 이 문서의 수치나 서술과 다르면 그 문서가 우선이다.

## 목적

원본 SMAA에서 O-ERSP는 이동 프레임 AA 시간이 ④보다 2.9 / 1.5 / 3.5 µs(Bistro / Minecraft / 카메라+스쿠터) 짧을 뿐이다(`validation/ersp-selection-cost-timing`, `Docs/ERSP-Selection-Cost-Timing/readme-ko.md`). 경계 화소를 고를 때 neighborhood 패스는 이번 프레임 raw edge 세 texel과, 카메라로 재투영한 이전 프레임 위치의 raw edge 세 texel을 읽는다. 같은 texel을 Gather로 읽는 구현은 더 느렸다. 이번에는 경계 근처 판정을 edge 검출 패스에서 미리 해 두고, neighborhood 패스가 프레임마다 값 하나만 읽게 했다. temporal 처리의 속도를 보므로 원본 SMAA끼리(O- 대 ④), Adaptive끼리(A- 대 A-T2X-R) 비교했다.

## 구현

브랜치 `experiment/ersp-edge-pass-near-mask`(`validation/ersp-selection-cost-timing` c333459에서 분기, 구현 9281c75).

- edgeImpl 7을 더했다. SMAA edge 검출 셰이더는 그대로 부르고, edge가 있는 화소가 R8 마스크(UAV)에 자기 자신, 왼쪽 edge(R)가 있으면 왼쪽 이웃, 위쪽 edge(G)가 있으면 위쪽 이웃을 표시한다. 이 집합은 기존 선택이 raw edge 세 texel로 찾던 집합(자기 화소의 edge, 오른쪽 이웃의 왼쪽 edge, 아래 이웃의 위쪽 edge)과 같다. 화면 왼쪽과 위쪽 밖으로 나가는 쓰기는 버려진다. edge가 없어 discard되는 화소는 쓰지 않으므로 stencil과 edge 출력은 바뀌지 않는다.
- 마스크 두 장을 번갈아 쓰고, edge 패스 앞에서 이번 프레임 마스크를 지운다. UAV 때문에 이 edge 셰이더만 ps_5_0으로 컴파일한다(`FusedNearMask*EdgePS`, `Projects/CMAA2/SMAA/FusedT2xReprojection.hlsl`).
- neighborhood 패스(`EDGE_SELECT_MASK 1`)는 이번 프레임 마스크(t16)의 화소 하나와 이전 프레임 마스크(t10)의 재투영 위치 화소 하나를 읽는다. 직전 프레임이 마스크를 쓰지 않았으면(history 초기화 직후) 그 프레임만 기존 raw edge 선택을 쓴다.
- 변형 4와 5(ERSP 이동, 정지)에 적용했다. 검증 모드는 O-ERSP-N, A-ERSP-N, O-ERSP-OV-N, A-ERSP-OV-N이다.

## 확인한 것

- FXC(10.0.26100.0): 기존 구현 edgeImpl 0~6의 neighborhood DXBC는 원본과 Adaptive, 변형 4와 5 모두 c333459와 바이트 단위로 같았다. 새 neighborhood 셰이더의 texel 읽기(ld)는 7개에서 3개로, 명령 수는 약 124에서 100으로 줄었다. 새 edge 셰이더는 discard 뒤 typed UAV 쓰기 세 개를 가진다.
- Release x64 빌드가 통과했다. 실행 파일 SHA-256 앞 16자는 `9A0E74F74BBA8BFD`다.
- 카메라+스쿠터, Bistro, Minecraft, 스쿠터(카메라 정지) 네 장면을 캡처했다(`D:/SMAAResearchCaptures/c62/cap-<장면>-try1`). 네 장면 모두 O-ERSP-N, A-ERSP-N, O-ERSP-OV-N, A-ERSP-OV-N이 대응 모드(O-ERSP, A-ERSP, O-ERSP-OV, A-ERSP-OV)와 240프레임 모두 바이트 단위로 같았다. 새 빌드의 O-ERSP와 A-ERSP도 c48 캡처와 240프레임 모두 같았다(`c62/compare.json`).

## 조건

- `-improvedSmaaBenchmark`, 보이는 테두리 없는 1920×1080 창, RTX 3060 Ti. warm-up 300 뒤 4,800프레임×6회, 회마다 모드 순서를 뒤집었고 대괄호는 6회 평균의 95% 구간이다.
- `IMPROVED_SMAA_STAGES=1`로 패스별 시간도 기록했다(`Tools/Validation/analyze_stage_timing.py`). 단계 범위는 모든 모드에서 같은 수만큼 열린다.
- 모드는 O-T2X-R(④), O-ERSP, O-ERSP-N, O-ERSP-OV, O-ERSP-OV-N, A-T2X-R, A-ERSP-OV, A-ERSP-OV-N이다(`D:/SMAAResearchCaptures/c62/run_timing.ps1`, 실행 이름 `tnm-Benchmark-<장면>-try1`).
- 세 장면 모두 한 번에 통과했다. 실행 전 GPU P8을 두 번 확인했고 실행 전후 CMAA2는 0개였다. 실행 때 git head 9281c75, `renderer_dirty` false. 결과는 `c62/analysis/timing-*.json`, `stage-*.json`이다.

## 결과

원본 SMAA, ④ 대비 AA 시간

| 장면 | 구간 | ④ (ms) | O-ERSP | O-ERSP-N | O-ERSP-OV | O-ERSP-OV-N |
|---|---|---:|---:|---:|---:|---:|
| Bistro | 전체 | 0.161372 | −6.09% | +2.77% [+2.42, +3.12] | −6.09% | +2.76% |
| | 이동 | 0.166512 | −1.80% [−1.98, −1.62] | +6.43% [+6.08, +6.78] | −1.79% | +6.43% |
| | 정지 | 0.156231 | −10.66% | −1.13% | −10.66% | −1.15% |
| Minecraft | 전체 | 0.231969 | −3.35% | +3.88% [+3.67, +4.09] | −3.37% | +3.89% |
| | 이동 | 0.255711 | −0.55% [−0.72, −0.37] | +6.61% [+6.33, +6.89] | −0.58% | +6.65% |
| | 정지 | 0.208227 | −6.78% | +0.53% | −6.79% | +0.51% |
| 카메라+스쿠터 | 전체 | 0.161201 | −5.98% | +3.14% [+2.80, +3.48] | −5.02% | +4.11% |
| | 이동 | 0.166092 | −1.69% [−1.93, −1.44] | +6.89% [+6.54, +7.24] | +0.25% [−0.01, +0.50] | +8.85% |
| | 정지 | 0.156309 | −10.55% | −0.85% | −10.61% | −0.94% |

Adaptive SMAA, 이동 프레임 AA 시간(µs, A-T2X-R 대비)

| 장면 | A-T2X-R | A-ERSP-OV | A-ERSP-OV-N |
|---|---:|---:|---:|
| Bistro | 157.5 | 154.2 (−3.4) | 168.1 (+10.5) |
| Minecraft | 243.9 | 241.9 (−2.0) | 260.8 (+17.0) |
| 카메라+스쿠터 | 157.1 | 157.3 (+0.2) | 171.8 (+14.7) |

O-ERSP-N의 단계별 시간에서 O-ERSP를 뺀 값(µs, Bistro / Minecraft / 카메라+스쿠터)

| 구간 | edge | neighborhood | AA 전체 |
|---|---|---|---|
| 이동 | +23.0 / +29.3 / +23.2 | −9.5 / −10.7 / −9.0 | +13.7 / +18.3 / +14.2 |
| 정지 | +22.7 / +26.1 / +22.9 | −7.9 / −10.7 / −7.8 | +14.9 / +15.2 / +15.2 |

- neighborhood 패스는 읽기 네 개가 줄어 9~11 µs 짧아졌다.
- edge 패스는 23~29 µs 길어졌다. 이 증가에는 마스크 지우기, UAV를 묶은 ps_5_0 edge 셰이더, UAV 쓰기가 모두 들어 있고, 이번 측정으로는 셋을 나누지 않았다. edge가 많은 Minecraft에서 더 늘었다.
- O-ERSP는 c61 측정(이동 −1.70 / −0.60 / −2.09%)과 0.4%포인트 안에서 같았다.

## 판정

O-ERSP-N과 O-ERSP-OV-N은 세 장면의 이동 프레임이 ④보다 6.4~8.9% 길어 탈락이다. Adaptive끼리 비교해도 A-ERSP-OV-N은 A-T2X-R보다 이동 프레임이 10.5~17.0 µs 길다. 경계 근처 판정을 edge 패스로 옮기면 neighborhood의 읽기는 줄지만, UAV로 마스크를 만드는 비용이 그보다 두 배 이상 크다.
