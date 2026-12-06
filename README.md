# LostArk Clone

## 프로젝트 소개

Unreal Engine 5.8과 C++을 기반으로 제작한 로스트아크 카오스 던전 모작 프로젝트입니다.

탑다운 방식의 캐릭터 조작, 스킬 전투, 몬스터 AI, 웨이브 기반 던전 진행 및 HUD 시스템을 구현한 개인 게임 개발 프로젝트입니다.

C++ 중심의 게임플레이 로직 구현과 Blueprint 기반의 콘텐츠 설정을 분리하여 유지보수성과 확장성을 고려한 구조로 개발하고 있습니다.

## 개발 환경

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

## 조작 방법

| 입력 | 기능 |
|---|---|
| 마우스 우클릭 | 커서 위치로 이동 |
| 마우스 좌클릭 | 일반 공격 |
| 마우스 휠 | 카메라 확대 및 축소 |
| Space Bar | 슬라이딩 |
| 1 | BombGun |
| 2 | Grenade |
| Z | Identity Skill |
| T | 자동 이동 |

## 주요 시스템

### 1. 플레이어 시스템

- 탑다운 카메라 및 마우스 기반 캐릭터 조작
- NavMesh 기반 이동
- 커서 방향 회전
- 자동 이동 및 다른 입력에 따른 자동 이동 해제
- 슬라이딩
- HP 및 MP 관리
- HP 및 MP 자동 회복
- 스킬 사용에 따른 MP 소모
- 공격 및 스킬 사용 중 행동 제한
- 플레이어 사망 및 조작 제한
- Animation Blueprint와 Animation Montage를 활용한 캐릭터 애니메이션

### 2. 전투 및 스킬 시스템

#### 일반 공격

- 마우스 커서 기반 공격 위치 결정
- 공격 몽타주 재생
- 범위 기반 피해 처리
- 공격 이펙트 생성

#### BombGun

- 커서 위치 기반 범위 공격
- Animation Notify를 통한 공격 실행
- 폭발 및 구름 이펙트
- 스킬 쿨다운 관리
- 행동 및 이동 제한

#### Grenade

- 수류탄 투척 애니메이션
- 투척 및 비행 시간 처리
- 폭발 시 범위 피해 적용
- 독립적인 폭발 이펙트
- 독립적인 쿨다운 관리

#### Identity Skill

- 몬스터 처치 시 아덴 게이지 충전
- 게이지 완충 시 스킬 사용 가능
- 커서 위치 중심의 범위 공격
- 스킬 사용 시 게이지 초기화
- GameInstance Subsystem을 통한 레벨 재시작 시 게이지 충전 비율 유지

### 3. 몬스터 시스템

ABaseMonster를 기반으로 일반 몬스터와 희귀 몬스터의 공통 기능을 구현했습니다.

- ANormalMonster
- ARareMonster

#### 몬스터 AI

- AIController 기반 몬스터 제어
- NavMesh를 활용한 플레이어 추적
- 공격 범위에 따른 이동 및 공격 결정
- 이동 방향에 따른 몬스터 회전
- 공격 중 이동 제한
- 몬스터 간 이동 충돌 무시
- 플레이어와의 충돌 유지
- 플레이어 사망 시 추적 및 공격 중단

#### 몬스터 전투

- HP 및 공격력 관리
- Animation Montage 기반 공격
- Animation Notify 기반 실제 적중 처리
- 공격 범위 재확인
- 생성 애니메이션 및 생성 중 피해 방어
- 사망 애니메이션 및 액터 제거
- 사망 시 이동 및 충돌 비활성화
- 사망 시 공격 타이머 정리
- 중복 사망 처리 방지
- 유효하지 않은 피해 입력 방어
- 사망 몽타주 중단 및 재생 실패 시 안전한 제거

몬스터의 공통 기능은 WaveManager에 의존하지 않도록 구성하여 독립적으로 배치된 몬스터도 동작할 수 있도록 구현했습니다.

### 4. Chaos Dungeon 시스템

WaveManager를 통해 카오스 던전의 Crystal과 몬스터 웨이브를 관리합니다.

#### 던전 진행 순서

1. Crystal 생성
2. 플레이어의 Crystal 공격 및 파괴
3. 몬스터 웨이브 생성
4. 생성된 몬스터 처치
5. 다음 Crystal 생성
6. 최종 웨이브에서 NamedMonster 추가 생성
7. 모든 몬스터 처치 시 던전 완료
8. 결과 화면 표시

현재 Chaos 레벨은 다음과 같이 구성되어 있습니다.

| Wave | NormalMonster | NamedMonster | Total |
|---|---:|---:|---:|
| Wave 1 | 5 | 0 | 5 |
| Wave 2 | 5 | 0 | 5 |
| Wave 3 | 5 | 1 | 6 |
| Total | 15 | 1 | 16 |

몬스터 수와 생성 위치는 Blueprint 및 레벨 인스턴스에서 설정할 수 있습니다.

#### 웨이브 안정성

- AliveMonsterCount 기반 웨이브 진행 관리
- 실제 생성에 성공한 몬스터만 생존 수에 포함
- 몬스터 사망 확정 시 생존 수 감소
- 중복 웨이브 생성 및 전환 방지
- 스폰 완료 이전의 웨이브 종료 방지
- 일부 몬스터 생성 실패 처리
- 전체 몬스터 생성 실패 시 결과 화면 표시

WaveManager는 웨이브 기반 콘텐츠의 진행을 담당하며, 범용 몬스터 관리 시스템으로 사용하지 않습니다.

### 5. HUD 및 UI 시스템

Unreal Motion Graphics(UMG)를 사용하여 게임 UI를 구성했습니다.

- HP Bar
- MP Bar
- BombGun Cooldown
- Grenade Cooldown
- Identity Gauge
- Dungeon Progress
- Minimap
- GameOver UI
- Restart
- Quit

#### HUD 아키텍처

- Player Character가 메인 HUD의 생성 및 수명 관리 담당
- Player Controller가 GameOver 위젯 및 UI 입력 처리 담당
- WaveManager가 던전 진행 상태 관리
- Delegate 기반 던전 진행률 전달
- HUD 부착 및 재부착 시 현재 게임 상태 동기화
- 위젯 제거 시 구독 및 참조 정리
- 중복 HUD 및 결과 위젯 생성 방지

게임플레이 상태와 UI 표시의 책임을 분리하여 UI가 게임플레이 데이터의 원본을 직접 관리하지 않도록 구현했습니다.

#### Minimap

- SceneCaptureComponent2D
- Render Target
- UMG 기반 미니맵 표시

## 프로젝트 아키텍처

### 주요 클래스

| 클래스 | 주요 역할 |
|---|---|
| ALostArkCharacter | 플레이어 상태, 전투, 스킬 및 메인 HUD 관리 |
| ALostArkPlayerController | 플레이어 입력, 이동 요청 및 결과 UI 관리 |
| UCombatComponent | 공통 공격 및 피해 처리 |
| ABaseMonster | 몬스터 공통 상태, AI, 공격 및 사망 처리 |
| ANormalMonster | 일반 몬스터 |
| ARareMonster | 희귀 몬스터 |
| UMonsterAnimNotify | 몬스터 공격 적중 및 상태 처리 |
| AWaveManager | Crystal, 몬스터 생성 및 던전 진행 관리 |
| ACrystal | Crystal 상태 및 파괴 처리 |
| ASpawnPoint | 생성 위치 관리 |
| ULostArkHUD | 플레이어 및 던전 상태 표시 |
| UIdentityGaugeSubsystem | 아덴 게이지 충전 비율 유지 |

### C++ 및 Blueprint 역할 분리

#### C++

- 게임플레이 로직
- 캐릭터 및 몬스터 상태 관리
- AI 행동 결정
- 공격 및 피해 처리
- 타이머 및 쿨다운
- 던전 진행 관리
- Delegate 및 객체 수명 관리
- 안전한 기본값과 예외 상황 처리

#### Blueprint

- Skeletal Mesh
- Animation Blueprint
- Animation Montage
- Niagara 및 Particle System
- UI 레이아웃 및 디자인
- 캐릭터와 몬스터 밸런스 설정
- 클래스 및 애셋 연결
- 레벨 인스턴스 설정

Blueprint 및 레벨 인스턴스에 저장된 설정값을 존중하고, C++에서 불필요하게 덮어쓰지 않는 구조를 지향합니다.

## 폴더 구조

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
    │   ├── Effects/
    │   ├── Input/
    │   └── UI/
    │
    ├── Config/
    ├── Docs/
    │   └── Reports/
    ├── Plugins/
    ├── RawAssets/
    ├── Tools/
    ├── AGENTS.md
    ├── README.md
    └── LostArk.uproject

## 리팩터링 및 안정화

기존 게임플레이를 유지하면서 코드의 책임 분리 및 안정성 개선을 진행했습니다.

- 불필요한 함수 및 변수 제거
- C++과 Blueprint의 책임 분리
- 에디터 기반 밸런스 설정 개선
- HUD 소유권 및 수명 관리 개선
- Delegate 기반 던전 진행률 전달
- 스킬 쿨다운 및 이펙트 처리 분리
- 몬스터 사망 및 공격 타이머 안정화
- 유효하지 않은 피해 입력 방어
- 몬스터 스폰 및 웨이브 집계 안정화
- 중복 처리 및 잘못된 참조 방지

## 검증 결과

최근 검증 기준: 2026년 12월 6일

| 검증 항목 | 결과 |
|---|---|
| Unreal Engine 5.8 Editor Build | PASS |
| Unreal Header Tool | PASS |
| 관련 Blueprint 6종 컴파일 | PASS |
| NormalMonster 추적 및 공격 | PASS |
| NamedMonster 추적 및 공격 | PASS |
| Chaos Dungeon 3개 웨이브 | PASS |
| 전체 몬스터 16/16 처치 | PASS |
| 일부 및 전체 몬스터 생성 실패 처리 | PASS |
| 몬스터 사망 및 제거 | PASS |
| 사망 몽타주 재생 실패 처리 | PASS |
| 비정상 피해 입력 처리 | PASS |
| 플레이어 사망 및 몬스터 정지 | PASS |
| GameOver UI | PASS |
| Restart 및 Quit | PASS |

Standalone PIE 환경에서 정상 게임플레이 및 주요 예외 상황을 검증했습니다.

스폰 도중 강제 재진입 등 일부 내부 상태의 예외 상황과 최신 패키징 결과는 검증 범위에 포함되지 않았습니다.

## 실행 방법

### 요구사항

- Unreal Engine 5.8
- Visual Studio 2026
- C++ 게임 개발 워크로드
- Git 및 Git LFS
- 프로젝트에서 사용하는 외부 콘텐츠 팩

### 실행 순서

1. 저장소를 Clone합니다.
2. Git LFS로 관리되는 파일을 다운로드합니다.
3. 필요한 외부 콘텐츠 팩을 복원합니다.
4. LostArk.uproject를 실행합니다.
5. 필요한 경우 Development Editor 구성으로 빌드합니다.
6. Unreal Editor에서 Chaos 레벨을 실행합니다.

Chaos Level:

`/Game/Blueprints/Map/Chaos`

## 사용 애셋 및 외부 콘텐츠

- Paragon: Rampage
- [VP] Temples of Cambodia - Ruins exterior and interior

일부 Fab 및 Marketplace 콘텐츠는 저장소 용량과 애셋 배포 조건을 고려하여 Git 관리 대상에서 제외했습니다.

따라서 저장소를 Clone한 이후 프로젝트 실행에 필요한 외부 콘텐츠를 별도로 복원해야 할 수 있습니다.

외부 애셋의 저작권은 각 원저작권자에게 있습니다.

## 개발 진행 현황

### 구현 완료

- [x] 플레이어 이동 및 카메라
- [x] 플레이어 HP 및 MP 시스템
- [x] 일반 공격
- [x] BombGun
- [x] Grenade
- [x] Identity Skill
- [x] 자동 이동 및 슬라이딩
- [x] 몬스터 AI
- [x] 몬스터 공격 및 사망
- [x] Crystal 시스템
- [x] Chaos Dungeon 웨이브
- [x] HUD 및 Minimap
- [x] GameOver 및 Restart
- [x] C++과 Blueprint 책임 분리
- [x] HUD 리팩터링
- [x] 몬스터 시스템 안정화
- [x] 주요 기능 실행 검증

### 향후 개발 방향

- [ ] 전투 타격감 개선
- [ ] 몬스터 피격 연출 개선
- [ ] 공격 및 피격 사운드 개선
- [ ] 데미지 표시 UI
- [ ] 스킬 및 몬스터 밸런스 조정
- [ ] Crystal 및 던전 완료 연출 개선
- [ ] 환경 및 UI 디자인 개선
- [ ] 최종 패키징 및 플레이 영상 제작

현재 개발 범위는 Chaos Dungeon의 완성도 향상에 집중하고 있습니다.

## 프로젝트 목적

본 프로젝트는 Unreal Engine과 C++을 활용한 게임플레이 프로그래밍 역량 향상 및 개발자 포트폴리오 제작을 목적으로 진행하고 있습니다.

로스트아크의 카오스 던전에서 영감을 받은 비상업적 학습용 모작 프로젝트이며, 원작 게임의 공식 프로젝트가 아닙니다.
