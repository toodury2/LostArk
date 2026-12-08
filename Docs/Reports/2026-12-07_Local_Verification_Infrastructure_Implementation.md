# LostArk 수동 로컬 검증 인프라 구현

2026-12-07 KST · 현재 작업 트리 · EngineAssociation 5.8

**엔진 검증 실행 상태는 NOT RUN이다.** 이번 작업에서는 빌드, Blueprint 컴파일, 에디터 실행, PIE, 패키징을 실행하지 않았다.

## 기존 자료 조사

- `Saved/HUDA2/Implementation_20261206_174411/`의 `verify.py`, `inspect_bp.py`, `verify_bomb.py`, `verify_grenade.py`와 PIE-main, Bomb, Grenade-rendered 로그를 읽었다. HUD 소유권·자원·구독 수명 및 실제 MP 소모, 분리와 재부착, 렌더링 키 입력을 영구 테스트로 옮겼다.
- `Saved/HUDB2/pie_retry.py`, `Saved/HUDRestartVerification/`의 사망·QUIT 확인, `Saved/HUDAudit/`와 `Saved/HUDProgress/`의 저장 레이아웃 및 진행 표시 검사, Git의 HUD 레거시 감사도 대조했다. B2의 재시작·아덴 유지와 A2의 HUD 분리 계약은 런타임 시나리오다. A1/B1 계열의 MonsterCount 기본값, Mask, BottomToTop은 Blueprint 검사에 포함했다. 사람의 화면 비교는 수동 항목으로 등록했다.
- `Saved/ChaosStabilityVerification_20261206/verify_final.py`, `Saved/InputResponsibilityPIE.py`, `Saved/EditorResponsibilityFinal/`, `Saved/EditorResponsibilityClosure/`의 생산 Chaos 진행, Normal/Rare 공격 관측, 입력·폭발 표적 계측을 비교했다. Crystal 루프는 현재 리플렉션의 `CurrentHP`를 사용한다. 테스트 맵 작성, 그래프 T3D 덤프, 당시 기준 파일과 일회성 해시 비교, 입력 리매핑 복구, 일시적인 엔진 재현 실험은 실행 목록에서 제외했다.
- `Source/`와 `Plugins/`에서 프로젝트용 UCommandlet 및 등록된 C++ Automation 테스트 매크로를 찾지 못했다. 기존 UE Editor `-ExecutePythonScript`와 Python PIE 경로를 유지했다. `LostArkEditor.Target.cs`, `LostArk.uproject`와 이전 UBT 로그로 Editor 증분 명령을 구성했다.
- [책임 분리 보고서](2026-12-07_Editor_Responsibility_Final_Verification.md)와 [잔여 검증 보고서](2026-12-07_Editor_Responsibility_Verification_Closure.md)의 기존 판정은 변경하지 않았다.

## 추가 파일

| 파일 | 역할 |
|---|---|
| `Scripts/RunVerification.ps1` | 수동 진입점, 프로필 선택, 현재 작업 트리 기록, 빌드와 Editor 실행 |
| `Scripts/Verification/scenarios.json` | 12개 ID와 대상·기대값·실행 유형 |
| `Scripts/Verification/Utilities/Execution.ps1` | 설치 엔진 탐색, 실행 제한 시간, UBT 및 JSONL 리더, 한국어 보고서 |
| `Scripts/Verification/editor_runner.py` | 프로필별 시나리오 순차 실행, 종료 마커, PIE 정리 |
| `Scripts/Verification/Utilities/pie.py` | 생산 애셋 경로, PIE·입력·투영·피해·위젯 공통 로직 |
| `Scripts/Verification/Scenarios/blueprints.py` | Blueprint 컴파일·참조·위젯·기본값 |
| `Scripts/Verification/Scenarios/input_actions.py` | 렌더링 기반 플레이어 입력 |
| `Scripts/Verification/Scenarios/dungeon.py` | 생산 Chaos와 몬스터·처치·HUD·완료 |
| `Scripts/Verification/Scenarios/hud_lifecycle.py` | HUD A2 수명·재빙의·구독 |
| `Scripts/Verification/Scenarios/hud_results.py` | 사망, 결과 화면, RESTART, QUIT, HUD Exit |
| `Scripts/Verification/Scenarios/skills.py` | BombGun/Grenade MP·쿨다운 HUD |
| `Scripts/Verification/Scenarios/explosion_damage.py` | 격리 표적과 폭발별 반경/피해 |
| `Docs/Verification/README.md` | 실행, 결과 의미, 계보, 수동 검증과 추가 방법 |

`AGENTS.md`, 기존 문서, 프로젝트 소스·설정·Blueprint·레벨을 편집하지 않았다. `Saved/`의 이전 검증 스크립트는 그대로 유지했다. 전체 및 필터 실행마다 `Docs/Reports/`에 새 보고서, `Saved/Verification/`에 별도 실행 디렉터리를 생성하도록 구현했다. 자동 Git, 시작 시 실행, 예약, 감시, CI 연결은 구성하지 않았다.

## 검토와 검증

- PowerShell 파싱, Python AST 파싱 9개, 시나리오 참조 파일 12개 목록 조회, 현재 PC의 UE 5.8 경로 탐색을 확인했다.
- 엔진을 실행하지 않고 저장된 UBT 성공 로그와 검사용 JSONL 데이터를 읽었다. 완료, 예상 결과 누락, 에디터 비정상 종료에서 각각 PASS 결과 보존, 시작한 케이스 FAIL, 미시작 NOT RUN을 확인했다. 별도의 가짜 배치로 공백이 포함된 경로의 프로세스 인수 전달과 한국어 Markdown 쓰기도 검사했다.
- 첫 실제 Editor 세션에서 Native Python 바인딩, 설정 접근, NullRHI와 렌더링 그룹, 현재 맵의 입력·HUD 계측을 확인해야 한다. 기존 스크립트의 성공은 이번에 정리한 인프라의 실행 증거로 집계하지 않았다.
- 수동 시각 항목 두 개와 원시 델리게이트·원시 비유한 축·직렬화 왕복·강제 재진입 등 미계측 범위의 절차는 [운영 문서](../Verification/README.md)에서 확인할 수 있다.

