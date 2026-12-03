# 개선된 SMAA 데모: SMAA T2x-R 항목과 화면 밖 history 거부

base 커밋은 `experiment/improved-smaa-demo-t2x-r` b675a96(SMAA T2x-R 비교 항목을 더한 데모)이다. 그 위에 화면 밖 history 거부 수정(`experiment/improved-smaa-demo-offscreen-history` b616dbc)을 옮겨 왔다. T2x-R, 화면 밖 history, toggle, 기준선 브랜치는 옮기지 않았다.

브랜치

- `experiment/improved-smaa-demo-t2x-r-offscreen` (이 문서, b675a96에서 시작)
- `validation/improved-smaa-demo-t2x-r-offscreen` (T2x-R 검증 2db109b 위에 b616dbc를 옮겨 온 타임라인 검증)
- `validation/improved-smaa-demo-t2x-r-offscreen-translation` (화면 밖 history 검증 fd02e2d 위에 T2x-R 커밋을 옮겨 온 평행 이동 경로 검증)
- `experiment/improved-smaa-demo-t2x-r` b675a96, `experiment/improved-smaa-demo-offscreen-history` b616dbc

## 바꾼 것

`SMAA Adaptive + Temporal`의 선택 경로 resolve(`SelectedResolveVelocityCross5PS`)에서 history 위치(uv − v)가 화면 밖이면 가중치를 0으로 한다. 카메라가 움직일 때 화면 가장자리로 들어오는 내용이 이전 프레임 가장자리 줄을 끌어와 줄무늬로 섞이던 것을 막는다. b616dbc와 같은 수정이고 셰이더 두 줄이다. SMAA T2x-R, 원본 SMAA, 다른 AA 항목은 바뀌지 않는다.

이 수정으로 데모의 `SMAA Adaptive + Temporal`은 카메라가 움직이는 프레임에서 연구에서 측정한 최종 조합(Adaptive 1% + 선택 경로 + Cross5, c28/c29)과 출력이 달라진다. 정지 프레임은 같다. 그래서 정식 시간 측정 결과(④ 대비 AA 시간 Bistro −23.3%, Minecraft −3.4%, `validation/adaptive-selected-cross5-formal-timing`)는 이 수정 전 코드로 잰 값이다. 수정은 비교 한 번을 더할 뿐이지만 수정 후 시간은 재지 않았다.

RESULTS_PLACEHOLDER
