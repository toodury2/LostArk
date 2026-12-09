# LostArk Clone

## 1. 프로젝트 소개

Unreal Engine 5.8과 C++을 기반으로 제작한 로스트아크 카오스 던전 모작 프로젝트입니다.

탑다운 방식의 캐릭터 조작, 스킬 전투, 몬스터 AI, 웨이브 기반 던전 진행 및 HUD 시스템을 구현한 개인 게임 개발 프로젝트입니다.

C++ 중심의 게임플레이 로직과 Blueprint 기반의 콘텐츠 설정을 분리하여 유지보수성과 확장성을 고려한 구조로 개발하고 있습니다.

## 2. 개발 환경

| 항목 | 기술 |
|---|---|
| Game Engine | Unreal Engine 5.8 |
| IDE | Visual Studio 2026 |
| Language | C++ |
| Scripting | Blueprint |
| UI | UMG |
| AI | AIController, NavMesh |
| Animation | Animation Blueprint, Montage, Notify |
| Visual Effects | Niagara, Particle System |
| Version Control | Git, GitHub, Git LFS |
| Platform | Windows PC |

## 3. 조작 방법

| 입력 | 기능 |
|---|---|
| Mouse Right Button | 커서 위치로 이동 |
| Mouse Left Button | 일반 공격 |
| Mouse Wheel | 카메라 확대 및 축소 |
| Space Bar | 슬라이딩 |
| 1 | BombGun |
| 2 | Grenade |
| Z | Identity Skill |
| T | 커서 추적 자동 이동 켜기/끄기 |

## 4. 주요 구현 기능

### 4.1. 플레이어 시스템

- 탑다운 카메라
- 마우스 기반 캐릭터 조작
- NavMesh 기반 이동
- 커서 방향 회전
- T로 커서 추적 자동 이동을 켜고, T를 다시 눌러 해제
- 슬라이딩
- HP 및 MP 관리
- HP 및 MP 자동 회복
- 스킬 사용에 따른 MP 소모
- 공격 및 스킬 사용 중 행동 제한
- 플레이어 사망 및 조작 제한
- Animation Blueprint 기반 캐릭터 애니메이션
- Animation Montage 기반 공격 및 스킬 실행

### 4.2. 전투 및 스킬 시스템

#### Normal Attack

- 마우스 커서 기반 공격 위치 결정
- 공격 몽타주 재생
- 범위 기반 피해 처리
- 공격 이펙트 생성

#### BombGun

- 커서 위치 기반 범위 공격
- Animation Notify를 통한 공격 실행
- 폭발 및 구름 이펙트
- 스킬 쿨다운 관리
- 스킬 사용 중 행동 및 이동 제한

#### Grenade

- 수류탄 투척 애니메이션
- 수류탄 투척 및 비행 시간 처리
- 폭발 시 범위 피해 적용
- 독립적인 폭발 이펙트
- 독립적인 쿨다운 관리

#### Identity Skill

- 몬스터 처치 시 아덴 게이지 충전
- 게이지 완충 시 스킬 사용 가능
- 커서 위치 중심의 범위 공격
- 스킬 사용 시 게이지 초기화
- GameInstance Subsystem을 통한 아덴 충전 비율 관리
- 레벨 재시작 시 기존 아덴 충전 비율 유지

## 5. 몬스터 시스템

### 5.1. 클래스 구조

ABaseMonster를 기반으로 일반 몬스터와 희귀 몬스터의 공통 기능을 구현했습니다.

    ACharacter
        └── ABaseMonster
            ├── ANormalMonster
            └── ARareMonster

- ABaseMonster: 몬스터 공통 게임플레이 로직
- ANormalMonster: 일반 몬스터
- ARareMonster: 희귀 몬스터 및 Chaos 던전의 NamedMonster

몬스터의 외형, 애니메이션, 공격력 및 HP 등의 설정은 Blueprint에서 관리합니다.

### 5.2. 몬스터 AI

- AIController 기반 몬스터 제어
- NavMesh 기반 플레이어 추적
- 공격 범위에 따른 이동 및 공격 결정
- 이동 방향에 따른 몬스터 회전
- 공격 중 이동 제한
- 몬스터 간 이동 충돌 무시
- 플레이어와의 충돌 유지
- 플레이어 사망 시 추적 및 공격 중단

### 5.3. 몬스터 전투

- HP 및 공격력 관리
- Animation Montage 기반 공격
- Animation Notify 기반 실제 적중 처리
- 적중 시 공격 범위 재확인
- 생성 애니메이션
- 생성 애니메이션 재생 중 피해 방어
- 사망 애니메이션
- 사망 시 이동 및 충돌 비활성화
- 사망 애니메이션 종료 후 액터 제거

### 5.4. 몬스터 안정성

- 중복 사망 처리 방지
- 중복 처치 집계 방지
- 사망 시 공격 타이머 정리
- 사망한 몬스터에 대한 추가 피해 방어
- 음수 및 유효하지 않은 피해 입력 방어
- 사망 몽타주 재생 실패 시 안전한 액터 제거
- 사망 몽타주 중단 시 액터 제거
- 플레이어 사망 이후 몬스터 공격 중단

몬스터의 공통 기능은 WaveManager에 의존하지 않도록 구성했습니다.

따라서 WaveManager에 연결되지 않은 몬스터도 독립적으로 이동, 공격, 피해 처리 및 사망이 가능합니다.

## 6. Chaos Dungeon 시스템

### 6.1. 던전 진행 구조

WaveManager를 통해 카오스 던전의 Crystal과 몬스터 웨이브를 관리합니다.

    Dungeon Start
          ↓
    Spawn Crystal
          ↓
    Destroy Crystal
          ↓
    Spawn Monster Wave
          ↓
    Kill All Monsters
          ↓
    Remaining Wave?
       ├── Yes → Spawn Next Crystal
       └── No  → Dungeon Clear
                       ↓
                  Result UI

### 6.2. 웨이브 구성

현재 Chaos 레벨은 총 3개의 웨이브로 구성되어 있습니다.

| Wave | NormalMonster | NamedMonster | Total |
|---|---:|---:|---:|
| Wave 1 | 5 | 0 | 5 |
| Wave 2 | 5 | 0 | 5 |
| Wave 3 | 5 | 1 | 6 |
| Total | 15 | 1 | 16 |

몬스터의 생성 수, 생성 클래스, 생성 범위 및 Crystal 생성 위치는 Blueprint와 레벨 인스턴스에서 설정할 수 있습니다.

### 6.3. Crystal 시스템

- Crystal 생성 및 상태 관리
- 플레이어 공격에 따른 HP 감소
- 피격 시 흔들림 효과
- Crystal 파괴 처리
- Crystal 파괴 시 몬스터 웨이브 생성
- 현재 웨이브 완료 시 다음 Crystal 생성

### 6.4. WaveManager

WaveManager는 웨이브 기반 던전 콘텐츠의 진행을 담당합니다.

- Crystal 생성 및 파괴 연동
- NormalMonster 생성
- 최종 웨이브 NamedMonster 생성
- AliveMonsterCount 관리
- 몬스터 사망 및 처치 수 집계
- 다음 웨이브 진행
- 던전 완료 처리
- 던전 진행률 전달
- 결과 화면 표시 요청

WaveManager는 범용 몬스터 관리 시스템이 아닌 특정 던전 콘텐츠의 진행 관리자로 사용합니다.

### 6.5. 웨이브 안정성

- 실제 생성에 성공한 몬스터만 AliveMonsterCount에 포함
- 몬스터 사망 확정 시 AliveMonsterCount 감소
- AliveMonsterCount 음수 방지
- 동일 웨이브의 중복 생성 방지
- 몬스터 생성 완료 이전의 웨이브 종료 방지
- 중복 웨이브 전환 방지
- 일부 몬스터 생성 실패 시 남은 몬스터를 기준으로 진행
- 전체 몬스터 생성 실패 시 기존 결과 화면을 통한 종료
- 실패한 몬스터를 처치 수에 포함하지 않음

실제 웨이브 진행 여부는 AliveMonsterCount를 기준으로 판단하며, HUD는 전체 계획 몬스터 수와 실제 처치 수를 표시합니다.

## 7. HUD 및 UI 시스템

Unreal Motion Graphics(UMG)를 사용하여 게임 UI를 구성했습니다.

### 7.1. Main HUD

| UI | 기능 |
|---|---|
| HP Bar | 플레이어 현재 HP 표시 |
| MP Bar | 플레이어 현재 MP 표시 |
| BombGun Cooldown | BombGun 쿨다운 표시 |
| Grenade Cooldown | Grenade 쿨다운 표시 |
| Identity Gauge | 아덴 충전 상태 표시 |
| Dungeon Progress | 던전 몬스터 처치 진행률 표시 |
| Minimap | 플레이어 주변 환경 표시 |

### 7.2. Identity Gauge

- 몬스터 처치에 따른 게이지 충전
- Bottom-to-Top 방식의 게이지 표시
- 불꽃 머티리얼 기반 시각 표현
- 완충 상태 표시
- 스킬 사용 시 게이지 초기화

게이지 충전 상태는 C++에서 관리하며, 게이지의 텍스처, 머티리얼 및 레이아웃은 Widget Blueprint에서 관리합니다.

### 7.3. Minimap

- SceneCaptureComponent2D
- Orthographic Projection
- Render Target
- UMG 기반 미니맵 표시

플레이어 주변 환경을 실시간으로 캡처하여 HUD에 표시합니다.

### 7.4. Result UI

- 플레이어 사망 시 결과 화면 표시
- 최종 웨이브 완료 시 결과 화면 표시
- 중복 결과 위젯 생성 방지
- UI 입력 및 마우스 포커스 처리
- RESTART 버튼
- QUIT 버튼

### 7.5. HUD 아키텍처

Player Character, Player Controller, WaveManager 및 HUD의 책임을 분리했습니다.

    ALostArkCharacter
        └── ULostArkHUD
            └── BP_HUD

    AWaveManager
        ├── Delegate → ULostArkHUD
        └── Result Request
                ↓
    ALostArkPlayerController
        └── BP_GameOver

- Player Character가 메인 HUD의 생성 및 수명 관리 담당
- Player Controller가 결과 위젯 및 UI 입력 처리 담당
- WaveManager가 던전 진행 상태 관리
- Delegate 기반 던전 진행률 전달
- HUD 최초 부착 및 재부착 시 게임 상태 동기화
- HUD 제거 시 구독 및 참조 정리
- HUD 분리 상태에서 불필요한 표시 갱신 방지
- 중복 HUD 및 결과 위젯 생성 방지

게임플레이 데이터와 UI 표시의 책임을 분리하여 HUD가 게임플레이 상태의 원본을 직접 관리하지 않도록 구성했습니다.

## 8. 프로젝트 아키텍처

### 8.1. 주요 클래스

| 클래스 | 주요 역할 |
|---|---|
| ALostArkCharacter | 플레이어 상태, 이동, 전투, 스킬 및 메인 HUD 관리 |
| ALostArkPlayerController | 플레이어 입력, 이동 요청 및 결과 UI 관리 |
| UCombatComponent | 공통 공격 및 피해 처리 |
| ABaseMonster | 몬스터 공통 상태, AI, 공격 및 사망 처리 |
| ANormalMonster | 일반 몬스터 |
| ARareMonster | 희귀 몬스터 |
| UMonsterAnimNotify | 몬스터 공격 적중 및 공격 상태 처리 |
| USorceressAnimInstance | 플레이어 애니메이션 연동 |
| AWaveManager | Crystal, 몬스터 생성 및 던전 진행 관리 |
| ACrystal | Crystal 상태 및 파괴 처리 |
| ASpawnPoint | 생성 위치 관리 |
| ULostArkHUD | 플레이어 및 던전 상태 표시 |
| UIdentityGaugeSubsystem | 아덴 게이지 충전 비율 관리 |

### 8.2. C++과 Blueprint 역할 분리

#### C++

- 게임플레이 로직
- 캐릭터 및 몬스터 상태 관리
- AI 행동 결정
- 공격 및 피해 처리
- 타이머 및 쿨다운 관리
- 몬스터 생성 및 사망 처리
- 던전 진행 관리
- Delegate 기반 이벤트 전달
- 객체 수명 관리
- 안전한 기본값 및 예외 상황 처리

#### Blueprint

- Skeletal Mesh 설정
- Animation Blueprint 설정
- Animation Montage 연결
- Niagara 및 Particle System 설정
- Material 및 Texture 설정
- UI 레이아웃 및 디자인
- 캐릭터 및 몬스터 밸런스
- 클래스 및 애셋 연결
- 레벨 인스턴스 설정

Blueprint 및 레벨 인스턴스에서 편집할 수 있는 값을 존중하며, 저장된 설정값을 C++에서 불필요하게 덮어쓰지 않는 구조를 지향합니다.

## 9. 프로젝트 폴더 구조

주요 디렉터리 및 파일 구성입니다.

    LostArk/
    ├── Source/
    │   └── LostArk/
    │       ├── public/
    │       ├── private/
    │       │   ├── Player/
    │       │   ├── Monster/
    │       │   ├── Combat/
    │       │   └── Level/
    │       └── LostArk.Build.cs
    │
    ├── Content/
    │   ├── Blueprints/
    │   │   ├── Player/
    │   │   ├── Monster/
    │   │   ├── Level/
    │   │   ├── Map/
    │   │   └── UI/
    │   ├── Characters/
    │   ├── Cursor/
    │   ├── Effects/
    │   ├── FBX/
    │   ├── FinalCharacter/
    │   ├── Input/
    │   ├── LevelPrototyping/
    │   ├── Map/
    │   ├── ParagonMurdock/
    │   ├── ParagonRampage/
    │   ├── PlayerCharacter/
    │   ├── Props/
    │   ├── TemplesOfCambodia/
    │   ├── TopDown/
    │   └── UI/
    │
    ├── Config/
    ├── Docs/
    │   └── Reports/
    ├── Plugins/
    ├── AGENTS.md
    ├── README.md
    └── LostArk.uproject

일부 외부 콘텐츠 디렉터리는 Git 관리 대상에서 제외되어 있으므로 실제 로컬 프로젝트의 구조와 GitHub 저장소의 구조가 다를 수 있습니다.

## 10. 리팩터링 및 안정화

기존 게임플레이를 유지하면서 코드의 책임 분리, 유지보수성 및 안정성 개선을 진행했습니다.

### 10.1. 코드 구조 개선

- 사용하지 않는 함수 및 변수 정리
- 중복 코드 정리
- 불필요한 하드코딩 개선
- Blueprint 및 레벨 인스턴스 기반 설정 개선
- C++과 Blueprint의 책임 분리
- 기존 Blueprint 참조 및 리플렉션 계약 유지
- 코드 주석 및 로그 정리

### 10.2. 전투 시스템 개선

- BombGun과 Grenade의 독립적인 쿨다운 관리
- 스킬별 이펙트 처리 분리
- 공격 및 스킬 상태 관리
- 몬스터 피해 처리 안정화
- 유효하지 않은 피해 입력 방어

### 10.3. HUD 개선

- 메인 HUD 및 결과 UI 소유권 분리
- Delegate 기반 던전 진행률 갱신
- HUD 부착 및 재부착 시 상태 동기화
- HUD 제거 시 구독 및 참조 정리
- 게임플레이 상태와 시각적 표현 분리

### 10.4. 몬스터 및 웨이브 개선

- 몬스터 스폰 결과 검증
- AliveMonsterCount 기반 웨이브 진행
- 중복 웨이브 생성 방지
- 중복 사망 처리 방지
- 사망 시 공격 타이머 정리
- 사망 몽타주 실패 및 중단 처리
- WaveManager와 몬스터의 독립성 유지

## 11. 검증 결과

최근 검증 기준: 2026년 12월 6일

Unreal Engine 5.8의 Development Editor 빌드와 Standalone PIE 환경에서 주요 기능 및 예외 상황을 검증했습니다.

### 11.1. 빌드 및 Blueprint 검증

| 검증 항목 | 결과 |
|---|---|
| LostArkEditor Win64 Development Build | PASS |
| Unreal Header Tool | PASS |
| C++ 컴파일 및 링크 | PASS |
| BP_NormalMonster | PASS |
| BP_RareMonster | PASS |
| BP_Crystal | PASS |
| BP_WaveManager | PASS |
| BP_HUD | PASS |
| BP_GameOver | PASS |

### 11.2. 게임플레이 검증

| 검증 항목 | 결과 |
|---|---|
| NormalMonster 추적 및 공격 | PASS |
| NamedMonster 추적 및 공격 | PASS |
| 몬스터 공격 몽타주 및 피해 처리 | PASS |
| 몬스터 생성 중 피해 방어 | PASS |
| 몬스터 사망 및 제거 | PASS |
| 사망 몽타주 중단 및 재생 실패 처리 | PASS |
| 사망 시 공격 타이머 정리 | PASS |
| 비정상 피해 입력 방어 | PASS |
| WaveManager 없는 몬스터 제거 | PASS |
| 플레이어 사망 시 몬스터 정지 | PASS |
| 아덴 충전 및 재시작 시 상태 유지 | PASS |

### 11.3. 던전 및 HUD 검증

| 검증 항목 | 결과 |
|---|---|
| 첫 번째 웨이브 완료 | PASS |
| 두 번째 웨이브 완료 | PASS |
| 세 번째 웨이브 완료 | PASS |
| 최종 몬스터 16/16 처치 | PASS |
| AliveMonsterCount 감소 및 웨이브 완료 | PASS |
| 일부 몬스터 생성 실패 처리 | PASS |
| 전체 몬스터 생성 실패 처리 | PASS |
| GameOver 위젯 생성 | PASS |
| RESTART | PASS |
| QUIT | PASS |
| 재시작 후 던전 진행 | PASS |

### 11.4. 검증 방식

- Unreal Engine Editor Build
- Unreal Header Tool
- Blueprint Compilation
- Standalone PIE
- Unreal Python 기반 테스트
- 로그 기반 실행 결과 분석
- 정상 및 예외 상황 검증
- Git Diff 기반 변경 범위 확인

테스트용 예외 입력은 임시 PIE 인스턴스 또는 메모리 내 클래스 기본값을 이용하여 구성했으며, 생산 Blueprint와 레벨 애셋에는 저장하지 않았습니다.

스폰 도중 강제 재진입, 일부 내부 상태의 직접 계측 및 공격 Notify의 정확한 호출 횟수는 추가 검증 대상으로 남아 있습니다.

최신 변경 사항에 대한 패키징 및 쿠킹 검증은 수행하지 않았습니다.

## 12. 실행 방법

### 12.1. 요구사항

- Unreal Engine 5.8
- Visual Studio 2026
- C++ 게임 개발 워크로드
- Git
- Git LFS
- 프로젝트에서 사용하는 외부 콘텐츠 팩

### 12.2. 저장소 다운로드

    git clone https://github.com/toodury2/LostArk.git
    cd LostArk
    git lfs install
    git lfs pull

### 12.3. 외부 콘텐츠 복원

다음 외부 콘텐츠를 프로젝트에 추가합니다.

| 외부 콘텐츠 | 설치 경로 |
|---|---|
| Paragon: Rampage | Content/ParagonRampage/ |
| Paragon: Murdock | Content/ParagonMurdock/ |
| [VP] Temples of Cambodia - Ruins exterior and interior | Content/TemplesOfCambodia/ |

기존 Blueprint 및 레벨의 애셋 참조를 유지하기 위해 원래 콘텐츠 경로를 보존해야 합니다.

### 12.4. 프로젝트 실행

1. LostArk.uproject를 실행합니다.
2. 필요한 경우 프로젝트 파일을 생성합니다.
3. Development Editor 구성으로 C++ 프로젝트를 빌드합니다.
4. Unreal Editor에서 Chaos 레벨을 엽니다.
5. Play 버튼을 눌러 게임을 실행합니다.

Chaos Level:

`/Game/Blueprints/Map/Chaos`

## 13. 사용 애셋 및 외부 콘텐츠

### Paragon: Rampage

- 제공: Epic Games
- 몬스터 Skeletal Mesh
- 몬스터 Animation Blueprint
- 몬스터 공격 및 사망 애니메이션
- 일반 및 희귀 몬스터 콘텐츠

### Paragon: Murdock

- 제공: Epic Games
- 프로젝트 실행에 필요한 외부 콘텐츠

### [VP] Temples of Cambodia - Ruins exterior and interior

- 던전 환경 및 배경 구성
- 건축물 및 환경 애셋

### 외부 콘텐츠 관리

일부 Fab 및 Marketplace 콘텐츠는 저장소 용량과 애셋 배포 조건을 고려하여 Git 관리 대상에서 제외했습니다.

외부 콘텐츠는 프로젝트 실행에 필요한 애셋이므로 저장소를 Clone한 이후 별도로 복원해야 합니다.

외부 애셋의 저작권은 각 원저작권자에게 있으며, 해당 콘텐츠의 라이선스 및 이용 조건을 준수합니다.

## 14. 개발 진행 현황

### 구현 완료

- [x] 탑다운 카메라
- [x] 마우스 기반 캐릭터 이동
- [x] 플레이어 HP 및 MP 관리
- [x] HP 및 MP 자동 회복
- [x] 일반 공격
- [x] BombGun
- [x] Grenade
- [x] Identity Skill
- [x] 자동 이동
- [x] 슬라이딩
- [x] 스킬 쿨다운
- [x] 몬스터 AI
- [x] NavMesh 기반 몬스터 추적
- [x] 몬스터 공격 및 피해 처리
- [x] 몬스터 생성 및 사망 애니메이션
- [x] 일반 및 Named 몬스터
- [x] Crystal 시스템
- [x] Chaos Dungeon 웨이브
- [x] HP 및 MP HUD
- [x] 스킬 쿨다운 HUD
- [x] Identity Gauge
- [x] Dungeon Progress
- [x] Minimap
- [x] GameOver UI
- [x] RESTART 및 QUIT
- [x] C++과 Blueprint 책임 분리
- [x] 전투 시스템 리팩터링
- [x] HUD 리팩터링
- [x] 몬스터 시스템 안정화
- [x] 주요 기능 실행 검증

### 향후 개발 방향

- [ ] 전투 타격감 개선
- [ ] 몬스터 피격 애니메이션 개선
- [ ] 공격 및 피격 이펙트 개선
- [ ] 공격 및 피격 사운드 추가
- [ ] 데미지 표시 UI
- [ ] 플레이어 및 몬스터 밸런스 조정
- [ ] Crystal 파괴 연출 개선
- [ ] 던전 시작 및 완료 연출 개선
- [ ] 환경 및 맵 디자인 개선
- [ ] HUD 시각적 완성도 향상
- [ ] 최종 패키징
- [ ] 게임플레이 영상 제작

현재 개발 범위는 Chaos Dungeon의 기능 안정화 및 게임플레이 완성도 향상에 집중하고 있습니다.

## 15. 프로젝트 목적

본 프로젝트는 Unreal Engine과 C++을 활용한 게임플레이 프로그래밍 역량 향상 및 게임 개발자 포트폴리오 제작을 목적으로 진행하고 있습니다.

주요 개발 목표는 다음과 같습니다.

- Unreal Engine 기반 게임플레이 프로그래밍
- C++ 객체지향 프로그래밍
- 게임 시스템 설계
- AI 및 NavMesh 활용
- 애니메이션과 게임플레이 로직 연동
- 이벤트 기반 데이터 전달
- 게임플레이 상태 및 객체 수명 관리
- C++과 Blueprint의 책임 분리
- 코드 리팩터링 및 유지보수
- 게임플레이 테스트 및 디버깅

본 프로젝트는 로스트아크의 카오스 던전에서 영감을 받은 비상업적 학습용 모작 프로젝트이며, 원작 게임의 공식 프로젝트가 아닙니다.