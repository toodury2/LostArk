# 에디터 책임 분리 최종 통합 검증

2026-12-07 KST · Unreal Engine 5.8 · 기준 HEAD `1053b83fc092fe2e82c4cd3175b17ca564791448` 및 현재 작업 트리

**INCOMPLETE — ADDITIONAL VERIFICATION REQUIRED**

PASS 34 · FAIL 0 · NOT VERIFIED 11 · PREVIOUSLY VERIFIED 3. 안정화 커밋 준비 판정은 보류한다.

## 범위와 재사용 기준

- 기존 작업 트리의 Camera/Crystal, BaseMonster, WaveManager와 폭발 표시 메타데이터를 검증했다. 입력·HUD·GameOver 회귀 범위는 최근 변경과 연결된 동작으로 제한했다. 시작 당시부터 소스 10개, Controller BP, IMC, 엔진 설정, README가 수정 상태였고 IA 4개가 미추적 상태였다. 기존 보고서 삭제도 시작 상태에 포함됐다.
- 요청한 `2026-12-06_Editor_Programmer_Designer_Responsibility_Audit.md`, `2026-12-06_Input_Level_Responsibility_Verification.md`, `2026-12-06_Editor_Responsibility_Quick_Refactoring.md`, `2026-12-06_Camera_Crystal_Responsibility_Implementation.md`, `2026-12-06_Editor_Responsibility_Integrated_Verification.md`는 `Docs/Reports/`에 없었다. 당시 디렉터리에 후속 보고서도 없었다. Git HEAD에 있는 `2026-12-06_Chaos_Monster_Stability_Verification.md`는 읽기 전용으로 열었다. 입력과 HUD는 아래 원본 로그를 기준으로 삼았다.
- 변경된 Crystal HP와 Camera 줌 경로의 기존 런타임 판정은 재사용하지 않았다. 입력 재매핑 자체, 부분 스폰 실패와 HUD의 0 분모 방어는 코드 변경 범위와 기존 성공 증거를 대조해 재사용했다. 이전 기본 Slide 계측의 0 cm와 키 재매핑 후 137.50 cm는 서로 다른 시험 조건으로 기록했다.
- 판정 집계 단위는 아래 매트릭스의 행이다. 가시 연출 항목은 별도로 표시한다.

## 빌드, 반영 및 저장 데이터

| 번호 | 판정 | 증거 |
|---|---|---|
| B1 | PASS | 실행 중인 UnrealEditor 프로세스가 없는 것을 확인했다. 프로젝트의 `EngineAssociation=5.8`, `Source/LostArkEditor.Target.cs`, `LostArk` 모듈을 확인했다. 최초 UBT 기동은 사용자 프로필 접근 제한으로 컴파일 전에 종료됐다. 승인된 정식 `LostArkEditor Win64 Development -WaitMutex -NoHotReloadFromIDE -ForceHeaderGeneration` 1회가 42.68초에 성공했다. DLL 링크 포함 10개 작업을 처리했다. |
| B2 | PASS | Internal UHT를 `-WarningsAsErrors`로 실행해 생성 파일 9개를 기록했다. 생성 코드에 Crystal `HP/CurrentHP`, Character `CameraArmMinLength/MaxLength/ZoomStep`, Controller의 기존 WheelZoom 필드, BaseMonster `MonsterRotationYawOffset`를 확인했다. WaveManager와 폭발 설정의 공개 필드 이름 및 형식은 유지됐다. |
| B3 | PASS | 생산 `BP_NormalMonster`, `BP_RareMonster`, `BP_Crystal`, `BP_WaveManager`, `BP_LostArkCharacter`, `BP_LostArkPlayerController`, `BP_HUD`, `BP_GameOver`를 신규 DLL로 메모리 컴파일했다. 8개 모두 `BS_UP_TO_DATE`. |
| B4 | PASS | 이후 에디터 프로세스에서 생산 패키지를 디스크에서 로드했다. WaveManager의 세 클래스 참조, Monster의 공격 몽타주 및 Rampage 애님 클래스, Controller의 `IA_Slide/Grenade/Identity/AutoMove`, BombGun의 `/Game/Effects/BombCloud/BP_BombExplosionCloud`를 확인했다. |
| B5 | PASS | UHT 및 컴파일 로그에서 새 프로젝트 C++·리플렉션 오류나 컴파일 경고를 관측하지 않았다. Tripo3DUEBridge의 Interchange 의존성 선언과 Unreal5_6 include order 안내는 기존 Chaos 빌드에도 있었다. |

[빌드 로그](../../Saved/EditorResponsibilityFinalBuild.log) · [Blueprint 및 PIE 로그](../../Saved/EditorResponsibilityFinal/PIE.log)

## 검증 매트릭스

| 번호 | 판정 | 기대 동작과 관측 결과 |
|---|---|---|
| M1 | PASS | `ABaseMonster::ABaseMonster`에서 이동 컴포넌트 경로 가속 기본값 true. `BeginPlay`의 강제 쓰기는 제거됐다. 두 생산 BP CDO와 추적 중 PIE 인스턴스 모두 true였다. |
| M2 | PASS | Normal/Rare의 기존 true 설정 외에 격리 BP 스폰 계측과 배치 인스턴스에서 false를 확인했다. 두 종류가 false 상태에서도 추적 이동 및 공격 몽타주를 실행했다. |
| M3 | NOT VERIFIED | Chaos 메모리에 임시 배치한 두 몬스터의 인스턴스 false가 PIE 초기화 후에도 유지됐다. 레벨 파일 저장·재로드는 미실행. |
| M4 | PASS | Normal/Rare의 `MonsterRotationYawOffset` 각각 180°. `MoveToTarget` 계열 이동 방향 샘플과 `Attack` 계열 공격 방향 샘플에서 두 클래스 모두 측정 각도 오차 0°. |
| M5 | PASS | Normal/Rare의 임시 배치 인스턴스 Yaw 47°를 사용했다. 첫 속도 발생 프레임의 단일 샘플은 47° 오차였으나 연속 이동 프레임을 계측한 재실행에서 추적과 공격 방향 모두 오차 0°였다. |
| M6 | PASS | 두 클래스가 실제로 이동해 접근하고 공격 몽타주를 실행했다. 시험 중 플레이어 HP 회복을 0으로 격리했을 때 Normal 50, Rare 150 피해. 생성 중 피해 거부, 사망 몽타주, 중복 피해 및 처치 방지, 사체 캡슐 비활성화와 이동 종료를 관측했다. |
| M7 | NOT VERIFIED | 두 종류의 생존 중 상호 통과와 플레이어 접촉 시 캡슐 응답 및 이동 애니메이션의 시각적 동등성은 미실행. `BeginPlay`의 양방향 `IgnoreActorWhenMoving`과 몽타주 연결은 소스/로드로 확인했다. |
| W1 | PASS | `FinalWave / MaxNormalMonsterCount / NamedNormalMonsterCount / MonsterSpawnRadius` C++ 값은 `3 / 5 / 1 / 500 cm`. 생산 BP CDO, Chaos 배치 인스턴스, PIE 인스턴스는 모두 `3 / 5 / 1 / 300 cm`. 초기화 후에도 BP 반경 300을 유지했다. |
| W2 | PASS | 생산 Chaos에서 Crystal을 파괴해 `5+0 → 5+0 → 5+1` 생성. 진행 HUD `5/16=0.3125 → 10/16=0.625 → 16/16=1.0`. 중간 웨이브마다 다음 Crystal 하나, 최종 결과 위젯 하나를 확인했다. |
| W3 | PASS | 테스트 PIE의 두 번째 웨이브에서만 `NormalMonsterClass=None`을 주입했다. 전체 스폰 실패가 기록됐고, 처치 5와 HUD 0.3125 유지, 추가 Crystal과 생존 몬스터 없음, 결과 위젯 하나였다. |
| W4 | PREVIOUSLY VERIFIED | 최종 웨이브에만 Named 클래스 누락을 주입한 기존 결과 15/16 및 위젯 하나 유지. `WaveManager.cpp`의 부분 스폰 실패 정책과 소스 경로는 이번 변경 범위에서 동일하다. [기존 PIE](../../Saved/ChaosStabilityVerification_20261206/PIE.log#L2226) |
| W5 | PREVIOUSLY VERIFIED | 기존 0마리 설정의 HUD 분모 방어는 `total=0`, 이전 표시 0.75를 0으로 초기화했다. 현 설정의 비음수 에디터 메타데이터와 기존 스폰 정책을 확인했다. [0 설정 PIE](../../Saved/HUDProgress/progress_asset_zero.log#L1975) |
| W6 | NOT VERIFIED | 스폰 반경의 경계 좌표 실측, 레벨 파일 저장·재로드, 현재 빌드에서 0마리의 전체 종료 흐름은 미실행. |
| W7 | PASS | 생산 경로에서 Crystal 파괴 후 웨이브별 스폰과 다음 Crystal은 각 1회였다. 중복 사체 피해로 처치 수가 증가하지 않았다. 최종 GameOver 요청과 활성 위젯 각 1회. |
| W8 | NOT VERIFIED | WaveManager 콜백을 직접 두 번 호출하거나 스폰 중에 재진입하는 강제 주입은 미실행. |
| W9 | PASS | Chaos 에디터 인스턴스에 임시 입력한 1/2/1/200 cm가 PIE 시작 후 유지됐고, 첫 Crystal 파괴 시 Normal 2와 Rare 1이 생성됐다. |
| A1 | PASS | `ALostArkCharacter` CDO, 캐릭터 BP CDO, Chaos PIE Pawn의 줌 범위 및 간격 모두 `500 / 1200 / 100 cm`. PIE 초기 암 길이 1000 cm, Pitch −60°, Yaw/Roll 0°, 절대 회전 활성, 카메라가 암의 `SpringEndpoint` 소켓에 연결됐다. |
| A2 | PASS | 실제 Enhanced Input 휠 축에 두 부호를 주입해 500과 1200 cm에 도달했다. PIE 값 `650 / 850 / 37`에서 양쪽 한계 650/850 cm, Step 0에서 현재 길이 850 유지, 범위 `900 / 850`에서 900으로 고정됐다. 소스상 `ALostArkPlayerController::Zoom → ALostArkCharacter::ApplyCameraZoomInput → SetCameraArmLength`. |
| A3 | NOT VERIFIED | 독립 1단계 기본값 100 cm, 음수 Step, NaN·Inf 축과 경계의 런타임 주입은 미실행. 임시 Step 37 cm를 적용한 단일 프레임에서는 1000→963 cm를 확인했다. `IsFinite`와 `<=0` 분기를 소스에서 확인했다. |
| A4 | PASS | 생산 Controller BP와 Chaos PIE에서 레거시 `WheelZoomMinLength / WheelZoomMaxLength / WheelZoomStep`이 C++ 기본값 `500 / 1200 / 100`과 일치했다. 확인한 생산 경로의 이전 대상은 발견되지 않았다. 다른 레벨의 별도 Controller 클래스나 미사용 자산은 적용 전 조사 대상이다. |
| C1 | PASS | `ACrystal::HP`의 직렬화 이름·소유 클래스·`int32`를 유지하고 `Max HP`로 표시한다. `CurrentHP`는 `VisibleInstanceOnly, BlueprintReadOnly, Transient`. 생산 BP CDO는 HP 3, 현재 HP 0. Chaos PIE 시작 시 3/3이 됐다. |
| C2 | PASS | 생산 Crystal에서 1·2번째 피해 후 `CurrentHP=2,1`, `HP=3` 유지. 마지막 피해로 파괴 및 첫 웨이브 1회 생성. |
| C3 | PASS | Chaos 메모리에 임시 배치한 BP_Crystal의 Max HP=6이 BeginPlay 이후 HP/CurrentHP 6/6으로 유지됐다. HP 6을 보존한 채 현재 HP만 5→1로 감소했고 6번째 피해에 제거됐다. |
| C4 | PASS | 첫 NullRHI 단일 샘플에는 움직임이 잡히지 않았다. 렌더링 PIE 생산 Crystal에서 ShakeDuration 0.15 s, Strength 10 cm, 다중 위치 샘플의 최대 편차 7.126 cm, 종료 후 0 cm를 확인했다. |
| C5 | PASS | 격리 Crystal에서 0과 −0.15 s를 각각 읽고 피해 직후 위치 불변을 확인했다. 두 비양수 입력 후 ListTimers에 해당 흔들림 콜백이 없었고 같은 틱 내 양수 흔들림을 반복 시작한 뒤 마지막 피해로 파괴했다. 파괴 직후 목록의 두 항목은 델리게이트 해제 상태였으며 다음 틱의 항목 제거는 미계측이다. |
| C6 | NOT VERIFIED | 레벨에 배치한 Crystal의 HP 직접 오버라이드를 저장하고 재로드하는 작업과 파괴 객체에 대한 반복 피해·Destroy 직접 주입은 미실행. |
| E1 | PASS | 생산 Character BP의 BombGun `BombDamage=100`, `BombRadius=300 cm`, `BombExplosionCloudRange=200 cm`, `BombEffectDuration=1 s`, RGBA 바깥 `(1,.18,.015,1)`, 중심 `(1,.85,.035,1)`. BP가 C++ 피해 반경 500 cm 및 표시 반경 500 cm를 덮어쓴다. |
| E2 | PASS | 생산 Character BP의 Grenade `GrenadeDamage=125`, `GrenadeRadius=350 cm`, `GrenadeEffect=None`. 현재 생산 설정이 공유 구름 fallback 분기를 선택하는 조건임을 확인했다. Character의 BombGun과 Grenade 폭발 처리 함수와 애셋 연결은 별도 경로다. |
| E3 | NOT VERIFIED | 현 빌드에서 폭발 2종의 타깃별 피해량, 반경 안팎과 동일 폭발의 중복 피해 건수, 이동·행동 잠금 상태 계측은 미실행. |
| E4 | NOT VERIFIED | 렌더링된 BombGun 색상·반경·지속시간과 Grenade 전용 Niagara 및 fallback 화면 비교는 미실행. `-NullRHI`의 가시 검증 한계이며 수치·상태 합격과 별도다. |
| G1 | PASS | 렌더링 PIE에서 좌클릭 기본 공격이 Crystal의 CurrentHP를 2→1로 줄였다. 피해 콜백 1회. |
| G2 | NOT VERIFIED | 기존 기준 37.57 cm. 렌더링 후속 PIE에서는 이동 요청이 수락되고 6.90 cm 움직였으나 기존 최소 이동 단언에 미달했다. 실제 경로 완료는 확인하지 못했다. |
| G3 | PASS | 기본 입력 1로 MP 100→80, 쿨다운 HUD 1.000. 타깃 피해와 이펙트는 E3/E4 범위. |
| G4 | PASS | 기본 입력 2로 MP 80→50, 쿨다운 HUD 0.978. 쿨다운 이후까지 키 유지 시 MP 추가 소모 없음. |
| G5 | PASS | 신규 PIE에서 기본 SpaceBar 입력 후 0.2초에 189.39 cm 이동했다. 키를 계속 눌러도 슬라이드 종료 후 추가 이동이 없었다. |
| G6 | PASS | 기본 Z 1회로 게이지를 소모했고 키를 누른 상태에서 다시 채워도 추가 소모가 없었다. |
| G7 | PASS | 기본 T로 82.45 cm 이동했고, 좌클릭으로 취소한 뒤 0 cm 이동했다. T 재입력과 다른 키의 전체 취소 조합은 기존 입력 로그를 참조했다. |
| G8 | PASS | 몬스터의 치명타로 플레이어 사망 후 GameOver 하나. RESTART 후 Chaos의 새 Pawn·Controller·HUD와 기존 GameOver 해제를 확인했다. 활성 HUD 1개. |
| G9 | PASS | 던전 완료 GameOver와 RESTART에서 새 Pawn 및 결과 위젯 제거, 진행 0 초기화, 아덴 1.0 유지, 재시작 후 다시 5마리 생성 및 처치를 확인했다. |
| G10 | PREVIOUSLY VERIFIED | 입력 리매핑 매트릭스 전체는 반복하지 않았다. 현재 수정의 줌/Crystal과 독립인 Slide·Grenade·Identity·AutoMove의 리매핑 및 원복은 기존 로그에 기록됐다. [기존 입력 로그](../../Saved/InputResponsibilityPIE_Full.log#L2311) |
| G11 | NOT VERIFIED | 사망 후 RESTART의 활성 HUD는 1개였다. 미니맵 화면 갱신, HP·MP 재생 및 나머지 HUD 항목의 시각 갱신은 미실행. 기존 HUD 기준 로그의 리스타트와 자원 표시 기록은 비교 근거로 사용했다. |
| P1 | PASS | UHT 메타데이터 및 프로퍼티 조회에서 편집 가능한 캐릭터 Camera/폭발 설정, 몬스터 Yaw, Crystal HP/Shake, Wave Spawn과 런타임 전용 Crystal `CurrentHP` 분리를 확인했다. 기존 생산 BP 및 맵 파일을 로드해 반경 등 저장된 값과 참조를 확인했다. |
| P2 | NOT VERIFIED | 에디터 UI의 Class Defaults와 Details 패널에서 수정한 시험 값을 임시 레벨/애셋에 저장한 뒤 에디터 재실행에서 복원하는 왕복 시험은 미실행. |

## 관련 파일 및 경고

- `Source/LostArk/private/Monster/BaseMonster.cpp`와 `public/Monster/BaseMonster.h`의 `BeginPlay`, 경로 이동 컴포넌트, `MonsterRotationYawOffset`. `private/Level/WaveManager.cpp`와 `public/Level/WaveManager.h`의 `SpawnMonsterWave`, `OnCrystalDestroyed`, `AllMonsterKilled` 게이트, GameOver 표시 및 HUD 연결. `private/Level/Crystal.cpp`와 `public/Level/Crystal.h`의 `BeginPlay`, `TakeDamage`, `StartShake/UpdateShake/EndShake`, `Destroyed`.
- `Source/LostArk/private/Player/LostArkCharacter.cpp`, `public/Player/LostArkCharacter.h`의 줌과 Bomb/Grenade 실행 경로. `private/Player/LostArkPlayerController.cpp`와 `public/Player/LostArkPlayerController.h`의 Enhanced Input, Zoom, 레거시 속성. `public/Combat/BombExplosionCloud.h`의 구름 표시 설정. Chaos의 진행과 결과 UI는 `/Game/Blueprints/UI/BP_HUD`, `BP_GameOver`를 사용한다.
- 첫 PIE 로그의 SpawnActor 클래스 누락, Wave 2 스폰 실패 경고 및 Dungeon stopped 메시지는 W3에서 의도적으로 유발했다. 기존 Chaos PIE에도 RecastNavMesh 초기화 경고, Paragon Rig 로드 경고, 포커스를 받을 수 없는 결과 위젯 요청, 엔진 시작 시 Condition failed, 0으로 나누는 Blueprint 경고가 있었다. 이번에도 관측됐다. 이번 로그에는 Rampage Respawn의 중복 float 커브 경고도 있다. 이전 로그에서 동일 한국어 커브 경고를 확인할 수 없었으므로 발생 시점의 신규 여부는 보류했다.
- 검증 전용 파일을 `Saved/EditorResponsibilityFinal/`에 생성했다. 첫 `verify.py`는 기존 Chaos 스크립트를 메모리에서 불러와 HP 루프를 `CurrentHP`로 교체하고 생산 Chaos 하나를 사용했다. 후속 `targeted.py`는 기존 입력 스크립트를 메모리에서 수정해 기본 키만 시험하고 Crystal 판독을 `CurrentHP`로 바꿨다. 배치 인스턴스 계측 `instances.py`는 값을 PIE 이전에 입력하고 PIE 종료 후 임시 액터를 에디터 메모리에서 제거했다. 원본 스크립트는 보존했다. 검증 스크립트는 생산 패키지를 저장하지 않았다. 패키징·쿠킹 및 Git 커밋·푸시는 미실행.

[신규 PIE](../../Saved/EditorResponsibilityFinal/PIE.log) · [후속 NullRHI PIE](../../Saved/EditorResponsibilityFinal/Targeted.log) · [렌더링 후속 PIE](../../Saved/EditorResponsibilityFinal/TargetedRendered.log) · [초기 배치 계측](../../Saved/EditorResponsibilityFinal/InstancesInitial.log) · [배치 인스턴스 PIE](../../Saved/EditorResponsibilityFinal/Instances.log) · [이전 Chaos 최종 PIE](../../Saved/ChaosStabilityVerification_20261206/PIE-final.log) · [이전 HUD 재시작 PIE](../../Saved/HUDRestartVerification/20261206_095102/retry/verify.log) · [이전 Bomb HUD PIE](../../Saved/HUDA2/Implementation_20261206_174411/Bomb.log) · [이전 Grenade HUD PIE](../../Saved/HUDA2/Implementation_20261206_174411/Grenade-rendered.log)

## 미실행 항목과 에디터 재현 절차

1. 별도 시험 레벨에 `BP_NormalMonster`와 `BP_RareMonster`를 배치한다. Character Movement의 Nav Movement Properties에서 각 클래스별로 가속 true/false 인스턴스를 만들고, Monster Rotation의 Yaw를 47°로 각각 지정한다. PIE에서 추적·공격 방향, 이동/공격 애니메이션, 두 몬스터가 교차할 때와 플레이어에게 접촉할 때 캡슐 동작을 확인한다. 저장 후 에디터를 재실행해 값과 참조를 비교한다.
2. Chaos 복제 레벨에 WaveManager 인스턴스 오버라이드 `FinalWave=1`, `MaxNormalMonsterCount=2`, `NamedNormalMonsterCount=1`, `MonsterSpawnRadius=200`을 저장한다. 재로드 후 Crystal을 파괴해 2+1 생성과 스폰 오프셋을 확인한다. 별도 사례에서 카운트 둘을 0으로 설정해 기존 중단 정책과 HUD 0, 결과 위젯 개수를 확인한다.
3. 시험 Character의 `Camera|Zoom`을 `650/850/37`로 저장하고 재로드한다. 시작 암 800에서 단일 축 입력 +1/-1로 763/800을 확인한다. 음수와 비유한 입력은 디버거 또는 테스트 전용 호출 경로에서 암 길이가 유지되는지 계측한다. 생산 레거시 필드에서 일치하는 기본값을 확인했으므로 조사 대상 생산 경로의 데이터 이전은 필요하지 않다.
4. 시험 Crystal을 레벨에 배치하고 Details의 Max HP=6을 저장한다. 재로드 후 5회까지 생존, 6회 시 파괴, 지연 없는 중복 요청 시 스폰 1회, ListTimers에서 흔들림 종료 및 파괴 후 콜백 소멸을 확인한다. `Transient` Current HP가 저장되지 않는 것도 함께 비교한다.
5. 렌더링을 켠 PIE에서 BombGun 기본 구름과 Grenade 전용 Niagara를 사용하는 시험 BP, 그리고 Grenade fallback을 각각 촬영한다. 동일 중심의 안팎에 내구도가 충분한 표적을 두고 양쪽 폭발에서 피해와 표시 반경을 각각 측정한다. 타깃별 알림 횟수, 입력 연타 중 행동 잠금, 중복 HUD 수, HP/MP 재생과 미니맵 갱신을 기록한다.

## 재현 조건과 후속 판정

- 첫 후속 NullRHI 실행에서는 월드 포인트를 화면 안의 NavMesh 표적으로 조준하는 준비 단계가 실패했다. 렌더링 실행으로 재시험했다. 우클릭은 같은 원본 시험의 0.24초 창에서 6.90 cm로 8 cm 단언에 미달했다. 로그에서 이동·행동 잠금이 모두 꺼져 있고 목적지 요청이 생성된 것을 확인했다. 깨끗한 PIE에서 NavMesh 내 대상 좌표를 멀리 지정한 뒤 최종 목적지 도달 또는 1초 이상 이동 추적을 확인해야 한다.
- 초기 Summon 방식에서는 Crystal과 몬스터에 런타임 CDO 스칼라 설정이 적용되지 않았다. 해당 Crystal은 BeginPlay 이후에 옮겼기 때문에 흔들림 복귀 지점도 배치 시험과 달랐다. 정식 시험은 임시 배치 인스턴스에서 BeginPlay 이전에 Max HP와 Yaw를 입력했다. 생산 Crystal의 정상 복귀와 배치 Crystal의 6회 파괴를 각각 확인했다.
- 필수 미확인 항목은 저장·재로드 왕복, 기본 우클릭 이동의 충분한 런타임 증거, 생존 몬스터의 충돌 응답, 폭발 반경·피해와 행동 제한 계측이다. 별도의 BombGun/Grenade 화면 비교는 가시 연출 확인 항목이다.
- 관측으로 확정된 생산 코드·애셋 수정은 없다. 미확인 항목의 재현과 판정이 끝날 때까지 이번 검증 완료를 근거로 한 안정화 커밋은 보류한다.





