# 에디터 책임 분리 잔여 11항목 검증

2026-12-07 KST · UE 5.8 · HEAD `1053b83fc092fe2e82c4cd3175b17ca564791448` 및 기존 작업 트리

**INCOMPLETE — ADDITIONAL VERIFICATION REQUIRED**

잔여 11개 판정은 PASS 8 · FAIL 0 · NOT VERIFIED 3. 이전 판정을 포함한 누계는 PASS 42 · FAIL 0 · NOT VERIFIED 3 · PREVIOUSLY VERIFIED 3. 안정화 커밋 준비 판정은 보류한다.

## 범위와 증거 재사용

이전 48개 판정 중 미확인 11개만 검증했다. 시작 작업 트리의 C++·Blueprint·입력·설정 변경 및 기존 보고서 삭제 상태는 이전 기록과 일치했다. `Binaries/Win64/UnrealEditor-LostArk.dll`의 기록 시각은 14:15:47 KST였다. 프로젝트 소스·빌드 설정·플러그인 입력에서 이후 수정된 파일이 발견되지 않아 이전 Editor 빌드와 UHT를 재사용했다. 이번 빌드와 UHT 재실행은 미실행이다. 기존 입력 및 Chaos 스크립트의 PIE 실행·키 입력·위젯 조회·피해 계측 방식을 사용했다. [이전 통합 보고서](2026-12-07_Editor_Responsibility_Final_Verification.md) · [이전 UBT 로그](../../Saved/EditorResponsibilityFinalBuild.log)

이전 보고서가 언급한 책임 분리 감사·입력·간이 리팩터링·Camera/Crystal·통합 보고서 다섯 개는 `Docs/`, `Saved/`, Git의 도달 가능한 전체 히스토리 및 현재 등록된 worktree에서 찾지 못했다. `2026-12-06_Chaos_Monster_Stability_Verification.md`는 HEAD에 있으며 작업 트리에서 기존 삭제 상태다. `2026-12-06_HUD_Final_Legacy_Architecture_Audit.md`는 과거 Git 히스토리에 있다. 복원·삭제·덮어쓰기는 수행하지 않았다.

## 분리된 검증 자산

- 패키지 루트는 `/Game/Verification/EditorResponsibilityClosure_20261207`이다. 파일은 `Content/Verification/EditorResponsibilityClosure_20261207/`의 `BP_Normal`, `BP_Rare`, `BP_Crystal`, `BP_Pawn`, `BP_Wave`, `Fixture.umap`, `Zero.umap` 및 레벨 BuiltData 2개다. BuiltData는 각각 약 240 MB이며, 이 임시 검증 자산은 작업 트리에 미추적 상태로 남겼다.
- 생산 Blueprint를 복제하고 각 시험용 클래스 기본값을 설정했다. Chaos는 레벨 템플릿으로 사용했다. 일반 자산 복제 API로 맵을 복제한 첫 실행은 엔진 `EditorServer.cpp:2544`에서 종료됐다. `LevelEditorSubsystem.new_level_from_template`로 복구했다.
- Normal/Rare Blueprint 경로 가속은 false, Yaw는 47°. 동일 시험 레벨의 인스턴스는 true, Yaw 52°로 구분했다. Wave Blueprint는 `1/2/1/200 cm`, Fixture 인스턴스 반경은 175 cm, Zero 인스턴스의 두 수량은 0이다. 캐릭터 Blueprint 줌 `650/850/37 cm`와 Fixture 인스턴스 41 cm 간격을 구분했다. Crystal Blueprint의 Max HP는 6이며 Fixture 배치는 7이다. `CurrentHP`의 템플릿 및 에디터 인스턴스 쓰기는 각각 거부됐다.
- 검증 스크립트와 로그는 `Saved/EditorResponsibilityClosure/`에 있다. `author.py`는 임시 패키지만 저장하며 `verify.py`는 새 프로세스에서 저장값 및 PIE를 계측한다. 시험용 패키지는 재현할 수 있도록 유지한다. [저장 로그](../../Saved/EditorResponsibilityClosure/Author.log) · [초기 맵 복제 로그](../../Saved/EditorResponsibilityClosure/AuthorInitial.log) · [렌더링 PIE 로그](../../Saved/EditorResponsibilityClosure/Rendered.log) · [이동 후속 로그](../../Saved/EditorResponsibilityClosure/RetryTargetSetup.log) · [BombGun 및 애니메이션 계측](../../Saved/EditorResponsibilityClosure/Combat.log) · [Grenade·HP 추가 계측](../../Saved/EditorResponsibilityClosure/Retry.log)

## 미확인 항목의 현재 판정

| 항목 | 결과 | 기대 동작과 관측 결과 |
|---|---|---|
| M3 | PASS | 새 프로세스의 두 Blueprint CDO는 가속 false·47°였다. 저장한 배치 인스턴스는 에디터 재로드와 PIE 모두 true·52°였다. Wave에서 생성한 Normal 2기와 Rare 1기도 런타임에서 false·47°를 유지했다. |
| M7 | PASS | Normal과 Rare 캡슐을 각각 서로를 가로질러 스윕했을 때 두 방향 모두 통과했다. 같은 스윕을 플레이어에게 적용했을 때 양쪽 모두 중심 전방 205.75 cm에서 정지했고 Pawn 응답은 Block이었다. 두 몬스터가 189.28 cm/s로 이동하는 동안 Rampage AnimBlueprint 인스턴스를 확인했다. 후속 실측에서 이동 중 왼발 소켓이 컴포넌트 공간에서 Normal 5.15 cm, Rare 6.93 cm 움직였다. 발 디딤의 시각적 비교는 선택 점검이다. |
| W6 | PASS | Blueprint CDO 1/2/1/200 cm와 레벨 반경 175 cm가 각각 재로드되고, PIE에서 2+1 생성됐다. 생성 직후 XY 실측은 (−137.75, −17.09), (125.25, −28.09), (−67.48, −115.88) cm로 각 축 175 cm 이내였다. 충돌 조정이 가능한 생성 방식이므로 실제 위치를 즉시 취득했다. Z는 최대 141.17 cm 차이가 났다. Zero 레벨의 1/0/0/200 설정에서 생성·처치 0, Crystal 제거, GameOver 1개를 확인했다. |
| W8 | NOT VERIFIED | `AWaveManager::OnCrystalDestroyed/OnMonsterKilled/SpawnMonsterWave/AllMonsterKilled`는 Python에서 직접 호출할 UFUNCTION이 없다. 정상 Crystal 파괴와 스폰 집계를 관측했다. 동일 스택 재진입과 콜백 중복의 직접 주입은 미실행이다. 잘못된 UObject 포인터 호출을 회피했다. |
| A3 | NOT VERIFIED | 기본 휠 한 프레임은 암 1000→900 cm였다. Step −20과 NaN 설정에서는 휠을 입력해도 1000 cm를 유지했다. 원시 NaN/Inf 축은 Enhanced Input의 PIE 로컬 플레이어 서브시스템을 Python에서 식별할 수 없어 직접 주입하지 못했다. 축·길이의 유한값 검사는 소스에서 확인했다. |
| C6 | PASS | 새 프로세스의 Crystal CDO는 6/0(Max/Current), 저장 배치 인스턴스는 7/0이고 PIE에서 7/7로 초기화됐다. 생산 생성 경로의 시험 Crystal은 6/6으로 시작해 5회 피격 뒤 6/1, 6회째 한 번만 웨이브를 열었다. 파괴 전에 활성 콜백 2개를 확인했고 0.7초 뒤 둘 다 사라졌다. 파괴된 포인터 호출은 수행하지 않았다. 중복 콜백 직접 주입은 W8에 남겼다. |
| E3 | PASS | 생산 BP BombGun 100/300 cm, 표시 200 cm와 Grenade 125/350 cm를 확인했다. HP 300인 Rare 표적의 체력 변화는 BombGun 내부 [100]·외부 0, Grenade의 실착탄 중심에서 128.8/451.4 cm인 표적의 경우 내부 [125]·외부 0이었다. 같은 전체 피해의 중복 적용은 없었다. Python의 Actor sparse 피해 델리게이트 접근 오류로 네이티브 콜백 대신 프레임별 체력 변화와 누적 피해를 계측했다. BombGun의 즉시 재사용은 거절됐고, Grenade는 쿨다운 종료 이후까지 키를 유지해도 추가 피해가 없었다. 양쪽 이동·행동 잠금 중 이동 0 cm와 쿨다운 HUD가 양수에서 0으로 복귀하는 것을 관측했다. |
| E4 | NOT VERIFIED | 생산 Pawn에서 BombGun 구름 활성값 false, GrenadeEffect=None을 읽었다. BombGun 구름은 생성되지 않았고 표시 반경 200 cm는 설정으로 확인했다. Grenade 대체 구름 한 개가 생성됐다. 반경 350 cm, 설정 지속 0.85초, 외곽 RGBA (1,.14,.012,1), 중심 (1,.65,.03,1) 및 정리를 로그에서 확인했다. 벽시계 1.516초에는 렌더링·캡처 지연이 포함됐다. 스크린샷에서 구름 색·면적을 확정할 수 없었다. 프로젝트에서 호환성이 확인된 Grenade 전용 Niagara 애셋을 찾지 못해 전용 분기 시험은 미실행이다. |
| G2 | PASS | 깨끗한 렌더링 PIE에서 바닥 트레이스로 지정한 460 cm 전방을 우클릭하고 1.75초 계측했다. 753.11 cm 이동했고 최초 표적과 최종 위치의 평면 거리는 293.11 cm였다. 우클릭을 유지하는 동안 따라오는 카메라 때문에 커서의 월드 목적지가 계속 앞으로 이동했고 실제 요청 좌표도 함께 갱신됐다. Controller의 PathFollowingComponent 생성, 이동 요청 로그 및 모든 해당 요청 시 MovementLocked/ActionLocked=0을 확인했다. 요청 상태 열거형 Getter는 Python에 노출되지 않았다. |
| G11 | PASS | 이동하며 MinimapCapture가 753.11 cm 따라갔고 Capture Every Frame, RT_Minimap 및 BD_Minimap을 확인했다. 몬스터 피격 뒤 HP 257.86→300, HPBar 0.8595→1.0. 두 스킬 MP 소모 후 MP와 MPBar가 최대치에 복귀했고 쿨다운 표시가 양수→0으로 복귀했다. Identity를 가득 채운 상태에서 사망 및 RESTART를 실행하니 1.0→1.0이었다. 새 Pawn·Controller·HUD, HP/MP 비율 1.0/1.0, 활성 HUD 1개와 GameOver 제거를 확인했다. |
| P2 | PASS | 저장한 Blueprint 5개와 레벨 2개를 별도 에디터 프로세스에서 로드했다. CDO/배치 인스턴스와 PIE 값을 비교했다. 줌 650/850/37과 인스턴스 650/850/41, Wave의 참조와 몬스터 공격 몽타주, Crystal Max/Current HP 분리 및 오버라이드 우선순위를 확인했다. |

## 관련 소스와 실행 제한

- `Source/LostArk/private/Monster/BaseMonster.cpp`의 `BeginPlay`, `MoveToTarget`, `Attack`과 `public/Monster/BaseMonster.h`의 `MonsterRotationYawOffset`. `private/Level/WaveManager.cpp`의 `SpawnMonsterWave`, `AllMonsterKilled`, `GameOver`와 `public/Level/WaveManager.h`의 `LastSpawnedWave`, `bCanFinishWave`, `bGameOverShown`.
- `private/Level/Crystal.cpp`의 `BeginPlay`, `TakeDamage`, `StartShake`, `Destroyed`. `public/Level/Crystal.h`의 `HP`와 Transient `CurrentHP`. `private/Player/LostArkCharacter.cpp`의 `ApplyCameraZoomInput`, `SetCameraArmLength`, `BombAttack`, `BombHit`, `DetonateGrenade`. `private/Player/LostArkPlayerController.cpp`의 이동 입력과 `Zoom`. `private/Combat/CombatComponent.cpp`의 `ApplyRadialDamage`와 `public/Combat/BombExplosionCloud.h`의 Radius, Duration 및 색상.
- 설치 엔진, 생산 코드·Blueprint·레벨·설정, 기존 보고서와 로그를 직접 수정하지 않았다. 패키징·쿠킹과 Git 커밋·푸시는 미실행이다.

## 제한 사항과 후속 확인

- **확정된 생산 결함**은 없다. 초기 도구 실패에는 맵 복제 후 로드 시 엔진의 World Memory Leaks 종료, Python 경로·로컬 플레이어 서브시스템 조회 실패, sparse 피해 델리게이트 구독 오류가 있었다. Grenade 초기 표적은 실착탄점 기준으로 안팎이 의도와 달랐다. 조준점을 확정한 뒤 표적을 재배치해 피해를 다시 계측했다. 일반 ApplyDamage 준비로 플레이어 HP가 감소하지 않아 실제 몬스터의 공격으로 HP 재생을 확인했다.
- **안정화 판정을 막는 미확인 항목**은 W8과 A3의 직접 주입이다. 디버거 또는 생산 코드 수정 없이 로드할 수 있는 검증 전용 네이티브 하네스에서 유효한 WaveManager에 중복 콜백을 호출해 웨이브·처치·결과 화면 변화를 기록한다. 이미 파괴된 Crystal의 포인터는 호출하지 않는다. Camera는 정상 Step 상태에서 NaN/Inf 축 값을 Character 호출 경계에 전달하고 암 길이가 유지되는지 관찰한다.
- **별도 시각 확인**은 E4다. 격리 BP_Pawn에서만 BombGun 구름을 활성화하고 반경 200 cm, 지속 1초, 두 색상 설정을 적용해 고정 카메라에서 연속 프레임을 캡처한다. Grenade는 생산 None 설정과 같은 fallback 350 cm 및 0.85초를 별도로 관찰한다. 호환 전용 Grenade Niagara가 제공되면 시험 Blueprint에만 지정해 전용 분기를 비교한다.
- 화면 캡처는 [우클릭 이동과 미니맵](../../Saved/EditorResponsibilityClosure/HUD_Movement.png), [Grenade 착탄과 HUD](../../Saved/EditorResponsibilityClosure/Grenade_Cloud.png), [HP 재생](../../Saved/EditorResponsibilityClosure/HUD_HP_Regeneration.png), [RESTART 장면](../../Saved/EditorResponsibilityClosure/HUD_Restart.png)이다. RESTART의 HUD 상태는 위젯 계측 로그를 근거로 판정했다.




