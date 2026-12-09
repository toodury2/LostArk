# LostArk 포트폴리오 자동 시연 프롬프트

프로젝트 루트를 연 Codex에 아래 코드 블록을 붙여넣거나, 이 파일을 첨부하고 “이 프롬프트대로 실행해 줘”라고 요청한다.

```text
이 저장소의 Windows용 UE 5.8 C++ 게임플레이 포트폴리오 시연을 실행해 줘. 저장된 Chaos 레벨을 렌더링 환경에서 플레이하고, 실제 화면에서 확인한 기능을 캡처해 한국어 시연 자료로 정리해 줘. 실행 준비부터 캡처 확인과 결과 저장까지 진행해. 게임플레이를 새로 구현하거나 공개 업로드하는 작업은 범위 밖이야.

1. 실행 준비
   - AGENTS.md, LostArk.uproject, Config/DefaultEngine.ini, README.md, Docs/Verification/README.md를 읽고 현재 Git HEAD와 작업 상태를 기록해. UE 5.8 설치, LostArkEditor 타깃, /Game/Blueprints/Map/Chaos, 게임 모드·캐릭터·HUD 및 필요한 애셋의 로드 가능 여부를 확인해. 조작은 README를 출발점으로 삼고 현재 Enhanced Input 매핑 또는 실제 입력 반응으로 확인해.
   - 실행 중인 에디터가 있으면 진행 중인 작업을 보존하고 충돌 없는 실행 방법을 사용해. 실행 파일이 없거나 현재 소스와 맞지 않으면 기존 검증 스크립트의 Build 모드로 LostArkEditor Win64 Development를 빌드해. 실행 중인 에디터 때문에 빌드가 막히면 사용자 작업을 종료하지 말고 가능한 점검을 계속해.
   - Chaos를 렌더링 PIE 또는 렌더링 Standalone으로 실행해. 가능하면 1920×1080 게임 화면을 사용해. 로딩 후 HUD가 뜨고 게임 창에 입력이 전달되는 것을 확인해. 매 실행마다 Saved/PortfolioDemo/<날짜_시각>/ 아래에 새 경로를 만들어 로그와 캡처를 모아.

2. 실제 플레이와 촬영
   - 입력이 가능한 도구로 화면을 확인하며 조작해. 고정 화면 좌표나 대기 시간만으로 성공을 판정하지 말고 각 입력 뒤 위치, 애니메이션, HUD, 적 상태를 확인해. 키와 버튼은 동작이 끝나면 해제해. 체력, 게이지나 처치 수를 강제로 쓰거나 적을 직접 제거한 장면은 정상 플레이 증거로 사용하지 마.
   - 00:00~00:15 이동과 시야. 우클릭 이동, 휠 줌, Space 슬라이딩을 보여줘. T 자동 이동 및 입력에 따른 해제도 확인하고, 이동을 따라가는 미니맵을 화면에 담아.
   - 00:15~00:30 전투 개시. 좌클릭 기본 공격으로 Crystal의 피격 반응과 파괴를 보여주고, 뒤이어 생성된 몬스터가 플레이어를 추적하고 공격하는 장면을 담아. 피격 전후 HP 표시와 회복은 관측 가능하면 별도 컷을 남겨.
   - 00:30~00:55 스킬 비교. 1 BombGun과 2 Grenade를 각각 적에게 조준해 시전과 적중을 보여줘. Grenade는 투척부터 착탄까지, 두 스킬 공통으로 MP 소모와 각 쿨다운 HUD를 담아. 구름이나 Niagara는 현재 설정에서 실제 보이는 것만 설명해.
   - 00:55~01:25 던전 진행. 처치에 따른 아덴 충전과 진행률 증가, 다음 Crystal 등장, 마지막 웨이브의 NamedMonster를 보여줘. 아덴 완충 후 Z를 써서 적중과 게이지 초기화를 확인해. 현재 레벨 설정 및 관측 결과로 웨이브·몬스터 수를 기록해. README의 3웨이브·16기는 비교 기준이야.
   - 01:25~01:40 결과. 마지막 적 처치 후 결과 화면과 RESTART 후 새 플레이를 담아. 별도 실행에서 플레이어 사망, 결과 화면, QUIT를 확인하고, 아덴 재시작 유지가 관측되면 그 전후를 기록해. 위 시간은 편집용 목표이며 실제 플레이는 필요한 만큼 이어가.
   - 기존 녹화 도구를 사용할 수 있으면 로컬 영상으로 저장해. 녹화가 불가능하면 장면별 PNG와 편집 타임라인을 저장해. 캡처 파일을 열어 가시성과 내용이 맞는지 확인해. 플레이 자동화가 막히면 해당 장면의 입력·화면 상태를 기록하고 가능한 다른 장면을 이어서 실행해.

3. 기능 근거 확인
   - 부분 확인이나 재현이 필요하면 기존 .\Scripts\RunVerification.ps1의 -Scenario를 사용해. 우선 player-input, monster-dungeon, bomb-hud, grenade-hud, death-restart, gameover-quit 중 필요한 항목을 실행해. 시각 확인이 필요하면 explosion-visuals와 legacy-hud-layout의 수동 기준을 참고해. NullRHI·런타임 계측 결과는 로그 근거로만 인용해.
   - 기술 설명은 현재 소스에서 확인한 연결을 토대로 짧게 써. ALostArkPlayerController의 입력, ALostArkCharacter와 UCombatComponent의 전투, ABaseMonster의 추적·공격·사망, ACrystal 파괴에서 AWaveManager의 웨이브 진행, 델리게이트에서 ULostArkHUD의 진행률 표시, MinimapCapture의 렌더 타깃, PlayerController의 결과 위젯 및 아덴 상태의 UIdentityGaugeSubsystem을 확인해. C++로 구현한 책임과 Blueprint에서 설정한 애셋·수치를 구체적으로 밝혀.

4. 포트폴리오 자료 저장
   - Docs/Reports/<날짜_시각>_Portfolio_Demo_Run.md를 UTF-8로 저장해. 실행 버전과 모드, 조작표, 장면별 한 줄 자막과 캡처 경로, 재현에 사용한 명령, 실제 관측값, 기술 설명, 필요한 외부 애셋과 기존 출처를 포함해. 파일명 충돌 시 새 경로를 써.
   - 기능별로 화면 확인, 로그 확인, 미실행 또는 재현 실패를 기록해. 실행하지 못한 경우 이유와 재현 절차를 적어. 전체 시연이 막혀도 확보한 결과와 정확한 차단 원인을 저장해.
   - 소스, Config, Blueprint, 레벨, 기존 보고서와 사용자 작업을 보존해. 새 캡처·로그·보고서의 존재를 확인한 후 실제로 확보한 장면과 저장 경로, 미실행 항목을 최종 요약해.
```

## 작성 근거

- [프로젝트 README](../../README.md)와 [Chaos 기본 맵 설정](../../Config/DefaultEngine.ini)
- [로컬 검증 실행 방법](../Verification/README.md)과 [검증 시나리오](../../Scripts/Verification/scenarios.json)
- [기존 에디터 및 PIE 검증 기록](2026-12-07_Editor_Responsibility_Verification_Closure.md)
