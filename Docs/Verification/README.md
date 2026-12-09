# LostArk 수동 로컬 검증

## 실행

Windows PowerShell에서 프로젝트 루트를 열어 실행한다. 에디터의 작업을 저장하고 종료한 뒤 검증한다. 러너는 실행 중인 에디터를 종료하지 않는다.

```powershell
.\Scripts\RunVerification.ps1
.\Scripts\RunVerification.ps1 -Mode Build
.\Scripts\RunVerification.ps1 -Mode Blueprint
.\Scripts\RunVerification.ps1 -Mode Gameplay
.\Scripts\RunVerification.ps1 -Mode HUD
.\Scripts\RunVerification.ps1 -Scenario hud-lifecycle
.\Scripts\RunVerification.ps1 -Scenario monster-dungeon,grenade-hud
.\Scripts\RunVerification.ps1 -ListScenarios
```

기본값은 전체 목록이다. 단일 시나리오와 모드는 각각 독립적으로 선택한다. 자동화 시나리오가 선택된 실행은 현재 작업 트리에서 `LostArkEditor Win64 Development` 증분 빌드를 먼저 수행한다. 별도 설치 경로는 `-EngineRoot 'D:\UE\UE_5.8'`로 지정한다. 엔진 레지스트리 엔트리와 프로젝트 `EngineAssociation`을 사용하며, 숫자형 연동 버전과 다른 설치본은 선택하지 않는다. 기본 제한 시간은 빌드 45분, Editor 실행 프로필마다 15분이며 `-BuildTimeoutMinutes`, `-EditorTimeoutMinutes`로 조정한다.

빌드가 성공하면 NullRHI와 렌더링 검증을 각각 최대 한 Editor 프로세스에 묶는다. 시나리오 사이에 PIE를 종료하고 다음 시나리오가 새 세션을 시작한다. 렌더링 프로필은 키 입력과 커서 투영을 사용하므로 실행 중 PIE 창을 방해하지 않는다. Git은 시작 시 HEAD와 staged·unstaged·untracked 목록을 읽는 데 사용한다. 빌드와 Editor는 현재 디스크의 소스·설정·저장된 애셋을 읽는다. 한 실행에서 비교할 버전을 일정하게 유지하려면 검증 중 소스와 애셋 저장을 마친 상태를 유지한다.

| 종료 코드 | 의미 |
|---|---|
| 0 | 선택한 검증 통과 또는 해당 없음 |
| 1 | 검증 실패, 실행·빌드 오류, 비정상 종료, 시간 초과 또는 결과 누락 |
| 2 | 실패는 없지만 NOT RUN, NOT VERIFIED 또는 MANUAL TEST REQUIRED 존재 |

전체 실행에는 수동 시각 항목 두 개가 포함되므로 자동 검증이 모두 통과해도 종료 코드 2가 가능하다. 대상별 판정, 실제 결과와 로그는 `Docs/Reports/YYYY-MM-DD_HHMMSS_<ID>_Local_Verification_Report.md`를 확인한다. UBT/Editor 로그, 프로세스 출력, 실행 목록, JSONL 결과와 Git 스냅샷은 `Saved/Verification/YYYY-MM-DD_HHMMSS_<ID>/`에 기록된다. 동일한 초에 실행해도 ID가 다르다.

## 시나리오와 계보

| ID | 검증 내용 | 재사용 근거 |
|---|---|---|
| blueprints | BP_HUD, BP_GameOver, BP_LostArkCharacter, BP_LostArkPlayerController, BP_WaveManager, BP_LostArkGameMode, BP_NormalMonster, BP_RareMonster, BP_Crystal. 생성 클래스, 위젯 타입, CDO 참조와 유한 기본값을 확인한다. | A2 `verify.py`, `inspect_bp.py`, 책임 분리 `verify.py`의 메모리 컴파일 및 위젯 트리 |
| player-input | 렌더링 PIE의 기본 우클릭, 좌클릭 피해, Slide, 휠, Identity 소모·홀드, T 자동 이동의 커서 추적과 재입력 해제 | `InputResponsibilityPIE.py` 및 책임 분리 후속 바닥 트레이스와 이동 샘플 |
| monster-dungeon | Normal·Named 추적/공격/피해/사망, Crystal, 웨이브 생성과 처치, HUD 진척, GameOver와 RESTART | Chaos 안정화 `verify_final.py`, A2 웨이브 검증 |
| hud-lifecycle | HUD 생성·소유권, HP 감소·회복, 아덴과 웨이브 표시, 분리 중 상태 진행 및 표시 고정, 반복 재부착·재빙의, 이전 HUD 구독 해제 | A2 `verify.py`: lifecycle 경로 |
| death-restart / gameover-quit / hud-exit | 기존 사망 포즈, GameOver, RESTART의 Chaos 이동·새 Pawn/Controller/HUD·아덴 유지, QUIT 및 Exit | B2 `pie_retry.py`, 사망·QUIT 확인 스크립트, A2 |
| bomb-hud / grenade-hud | MP 소비·표시와 쿨다운, 분리·재부착, BombGun MP 재생 및 분리 중 쿨다운 종료, Grenade 입력 유지 중 재사용 방지 | A2 `verify_bomb.py`, 렌더링 `verify_grenade.py`, 입력 검증 |
| explosion-damage | 격리된 Rare 표적에서 반경 내부/외부 피해, 중복 피해 여부를 체력으로 판정 | 책임 분리 종료 `retry.py`의 BombGun Editor 호출과 렌더링 Grenade 조준 후 표적 배치 |
| explosion-visuals / legacy-hud-layout | 수동 표시 및 레이아웃 검증 | 책임 분리 종료의 화면 확인과 A1/B1 계열 저장 위젯 및 배치 조사 |

현재 시나리오는 당시 작업의 임시 파일을 가져오거나 실행하지 않는다. A2의 T3D 내보내기, 전후 파일 해시 비교, 레거시 애셋 조사, Blueprint 작성 스크립트, 테스트 레벨 저장, 전체 재매핑, 패키징·포팅 실험은 판정 경로에서 제외했다. MP 재생은 BombGun 실제 소모로 유발하므로 A2의 현재 MP 강제 쓰기 계측은 사용하지 않는다. 웨이브 수·개수·반경·피해·비용은 런타임 설정을 사용한다. A2 반복 시험은 첫 웨이브 표적 5기가 필요하다. 표적 수나 내구도, 입력 매핑이 바뀌어 기존 전제가 맞지 않으면 해당 시나리오의 실패 또는 미확인 사유가 보고된다.

## 수동 확인과 범위

- BombGun과 Grenade 화면은 렌더링 PIE에서 따로 캡처한다. 생산 Pawn의 구름 활성 값과 GrenadeEffect 참조를 기록한다. BombGun 구름이 꺼져 있거나 전용 Grenade Niagara가 비어 있으면 격리 Blueprint에서 원하는 설정을 적용해 시각 요소를 비교한다. 구름 색·반경·지속 시간과 Grenade 대체 경로를 같은 카메라 조건에서 관찰한다.
- A1/B1 계열 시각 회귀는 HUD 모양·미니맵·처치 바와 GameOver 배치, 마스크, 해상도별 가독성을 기준 화면과 비교한다. 위젯 타입과 기본 바 구성은 자동 Blueprint 검사에도 포함된다.
- 자동화는 피해와 동일 피해의 재적용을 몬스터 HP로 판정한다. 원시 네이티브 피해 델리게이트 수, 강제 WaveManager 재진입, NaN/Inf 원시 휠 축, 그래프 T3D 전후 동일성, 임시 레벨/Blueprint 저장·재로드의 전 범위 및 Shipping/패키지 QUIT는 이 모음의 계측 범위 밖이다.
- 렌더링 환경, 저장 애셋과 입력 매핑, 몬스터 추적과 생성 위치에 따라 시나리오 전제가 달라질 수 있다. 표시된 시나리오 ID, 실제 오류와 로그를 바탕으로 구현 결함과 의도적인 계약 변경을 구분한다.

## 시나리오 추가

사용자가 요청한 시나리오만 `Scripts/Verification/scenarios.json`에 등록한다. ID, 실행 그룹, `NullRHI`·`Rendered`·`Manual` 프로필, 모듈 이름, 검증 대상과 기대 결과를 적는다. 자동 시나리오는 `Scripts/Verification/Scenarios/<module>.py`의 `run(session, scenario_id)`로 구현한다. 동기 시나리오는 관측 결과 문자열을 반환한다. PIE 시나리오는 `yield from session.begin(...)`으로 시작해 `yield` 또는 `until`로 관측을 기다리고 성공 시 구체적인 관측 문자열을 반환한다. 계측 이벤트는 `session.record`로 남긴다.

판정 실패는 예외나 `require`, 계측 전제 불충족은 `Unverified`로 표현한다. 러너가 PIE와 누른 키를 정리한다. 시나리오에서 파일 저장, 별도 Editor 콜백 등록, 에디터 종료 및 실행 결과 파일 직접 수정은 피한다. 반복 실행 중 발견한 의도적 변경은 자동으로 기대값을 변경하지 않고 보고서에 기록한다. 새 항목의 첫 검증은 `-Scenario <id>`로 실행한다.
