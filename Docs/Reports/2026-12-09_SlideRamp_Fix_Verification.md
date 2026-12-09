# Chaos 오르막 슬라이드 수정 검증

조사 지점은 Chaos 맵 `/Game/Blueprints/Map/Chaos`의 X=-4567.434, Y=149.014, Z=-97.311이다. [기존 조사](2026-12-09_SlideStop_Chaos_Coordinate.md)에서 이 지점 주변의 세 접근 방향에서 보행 가능한 바닥 메시에 수평 스윕이 막히는 것을 관측했다.

`Source/LostArk/private/Player/LostArkCharacter.cpp`의 `ALostArkCharacter::Tick()`에서 첫 XY 스윕이 유효한 보행 가능 충돌로 끝나면 남은 XY 변위에 충돌면 법선으로 계산한 상승량을 더해 캡슐을 한 번 더 스윕한다. XY 잔여 거리인 `SlideRemainingDistance`에서는 실제 XY 변위만 차감한다. 별도 바닥 높이 보정과 NavMesh 경계 판정은 계속 사용한다. 에디터에서 설정할 항목은 없다.

## 검증

`LostArkEditor Win64 Development` 빌드에 성공했다. 렌더링 PIE에서 세 접근점에 플레이어를 배치하고, 해당 지점을 지나도록 커서를 조준한 뒤 실제 캐릭터의 `Slide()`를 호출했다. 커서가 맞은 지점으로부터 예상 XY 이동 거리를 계산하고, 이동 후 실제 XY 거리와 비교했다. 허용 오차는 4 cm였다.

| 출발점 XY | 기대 XY (cm) | 실제 XY (cm) | 종료 시 Z 변화 (cm) |
|---|---:|---:|---:|
| -4567.434, 69.014 | 177.41 | 177.41 | +8.01 |
| -4647.434, 229.014 | 255.96 | 255.96 | -11.63 |
| -4487.434, 69.014 | 253.39 | 253.39 | +5.34 |

세 경로 모두 통과했다. 이번 PIE에서는 캐릭터 함수 진입점으로 실행했으며 키 매핑, 벽 충돌과 NavMesh 경계의 별도 재현은 미실행이다. [PIE 결과](../../Saved/SlideStop_20261209/fix-events.jsonl)
