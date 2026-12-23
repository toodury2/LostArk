# RapidFire 스킬 구현 보고서

2026-12-23 · LostArk / UE 5.8 · 소스 구현 및 최소 정적 검토

## 결과와 제한

연사 상태, MP, 타이머, 범위 피해와 연출 선택을 C++에 추가했다. 입력 애셋과 바인딩, BP, 몽타주, 시퀀스 및 파티클 패키지는 편집하지 않았다. RadipFire_Effect는 사용하거나 삭제하지 않았다. 기존 BombGun 총구 파티클이 로컬 콘텐츠에 없어 현재 상태에서 동일한 총구 효과가 표시된다고 보장할 수 없다. 새 참조 필드에 BP 값을 저장하지 않았으며, 미지정 시 원본 프로퍼티를 발사 시점에 조회한다.

## 변경 파일과 책임

|경로|변경|
|---|---|
|Source/LostArk/private/Player/LostArkPlayerController.cpp|OnRapidFireStarted와 OnRapidFireStopped의 임시 로그를 현재 유효한 폰의 시작·종료 요청으로 교체했다. 기존 Started, Completed, Canceled 연결은 유지했다.|
|Source/LostArk/public/Player/LostArkCharacter.h|RapidFire 카테고리 설정 9개, 시작·발사·판정·종료·자세 조회 함수, 발사 방향과 종료 시각, 몽타주 약한 참조 및 인스턴스 ID, 타이머 3개를 선언했다.|
|Source/LostArk/private/Player/LostArkCharacter.cpp|StartRapidFire, ExecuteRapidFire, GetRapidFirePoseTime, ApplyRapidFireDamage, StopRapidFireMontage, StopRapidFire 추가. EnableMovement, DieProcess, EndPlay에 연사 중 잠금 및 정리 처리를 추가했다.|
|Source/LostArk/private/Player/SorceressAnimInstance.cpp|FSorceressAnimInstanceProxy::PreUpdate에서 기존 RecoilPose 평가기에 연사 발사 시간을 전달한다. 기존 BombGun 진행률 경로는 유지한다.|

## 실행 흐름

1. Started에서만 시작한다. 캐릭터 사망, 행동·이동 잠금, 슬라이드, 미처리 폭탄 공격과 반동, 기존 연사, 쿨다운, MP 부족, 지상 이동 불가, 잘못된 시간 설정을 검사한다. 지상 전용은 종료 시 기존 EnableMovement가 걷기로 복구하는 구조를 고려한 선택이다.
2. bRapidFireActive, bActionLocked, bMovementLocked를 설정하고 RapidFireDirection에 현재 수평 정면을 보관한다. 컨트롤러 경로와 속도를 중단하고 DisableMovement를 적용한다. 기존 캐릭터는 컨트롤러 회전 추종이 꺼져 있고 이동 방향으로 회전한다. 기본 공격의 조준 회전과 다른 스킬은 기존 잠금 검사를 따른다. 외부 강제 텔레포트까지 차단하지 않는다.
3. SetMP로 RapidFireMPCost를 한 번만 차감하고 기존 UpdateVitalsHUD를 사용한다. 이후 MP 재검사나 환불은 없다. 기존 자연 회복은 유지한다. RapidFireDurationTimer와 RapidFireShotTimer를 등록하고 즉시 첫 발을 처리한다. 기본 발사 예정 시점은 0, 0.5, 1, 1.5, 2, 2.5초이며 3초 경계는 제외한다. 프레임 지연에 따라 콜백 시점은 달라질 수 있다.
4. 매 발 TActorIterator<ABaseMonster>로 월드의 몬스터를 한 번씩 확인한다. 무효·파괴 중·사망 대상은 제외한다. XY 거리 제곱과 정면 내적을 전체 각도의 절반에 대한 코사인과 비교한다. 동일 수평 위치도 포함한다. 높이 및 벽 차폐 검사는 없다. 기존 UGameplayStatics::ApplyDamage → ABaseMonster::TakeDamage와 CanReceiveDamage를 거치므로 생성 중 무적 등은 유지된다. 한 대상의 기본 예정 피해 합은 6 × 20 = 120이며 실제 적용은 대상 상태에 따른다.
5. 입력 완료·취소·최대 시간·사망·EndPlay에서 StopRapidFire를 공유한다. 활성 플래그로 중복 종료를 방지하고 두 타이머를 지운 뒤 RapidFireCooldownTimer를 설정한다. 0초 설정은 대기를 생략한다. 별도 HUD 아이콘은 추가하지 않았다. 외부 경직 타이머가 남아 있으면 해당 타이머에 이동 복구를 맡긴다. 비치명적 피격은 기존 SetHP의 잠금 검사로 피격 몽타주를 건너뛰며 연사가 유지된다. 사망 시 걷기로 복구하지 않는다. EndPlay에서는 쿨다운 타이머도 정리한다. 키 유지 중 자동 재시작하는 경로는 없다.

## 애니메이션 및 효과

- BP의 BombMontage 참조는 /Game/PlayerCharacter/Animations/SorceressSmooth/AM_Player_BombSmooth이다. 패키지에 Murdock_Skeleton, ShotGun_FireHolster, AttackBomb 참조가 있으며 현재 플레이어용 시퀀스와 골격이 다르다. 기존 BombAttack은 몽타주의 알림 시각을 읽어 BombHit를 예약하고 실제 발사 자세는 BombRecoilAnimation으로 평가한다.
- 연사는 BombAttack, BombHit, StartBombRecoil을 호출하지 않는다. 기본 몽타주는 호환성 및 알림 검사에서 제외되므로 /Game/PlayerCharacter/Animations/SorceressSmooth/AS_Sorceress_BombRecoil을 발사마다 처음부터 평가한다. 기존 SetTeleportToExplicitTime(true) 설정으로 자세만 사용한다. 이동 반동은 없다. 종료 시 연사 시간 전달을 중단하고 기존 블렌딩으로 돌아간다.
- 독립 몽타주는 같은 스켈레톤, 몽타주 Notify 없음, 루트 이동 없음 조건을 적용한다. 다음 발과 종료 시 약한 참조와 인스턴스 ID가 모두 일치하는 몽타주만 정지한다. 교체 애셋의 하위 시퀀스에도 게임플레이 Notify가 없는지 확인해야 한다. 다른 슬롯의 연출은 현재 그래프에 보이지 않을 수 있다.
- 기존 BombMuzzleEffect 및 BombMuzzleTransform을 사용하며 GunProp에 SpawnEmitterAttached로 일회성 Cascade 효과를 붙인다. 재생이 끝나면 자동 제거한다. 무한 반복 파티클은 지정하지 않는다. BP 패키지 참조 경로와 Docs/Reports/2026-12-10_Gameplay_VFX_Audit.md를 대조했다. Content/ParagonMurdock/FX/Particles/Abilities/SpreadShot/FX/P_Murdock_Spreadshot.uasset 파일이 없다. 원본 효과가 비어 있으면 효과만 생략한다. 다른 스킬의 효과로 임의 대체하지 않았다.

## 에디터에서 확인할 사항

1. 에디터 종료 후 LostArkEditor Win64 Development 정식 빌드를 진행한다. /Game/Blueprints/Player/BP_LostArkCharacter의 Class Defaults → RapidFire 또는 해당 레벨 인스턴스에서 설정한다. 입력 IMC와 컨트롤러 BP는 재설정하지 않는다.
2. Damage 20, FireInterval 0.5초, AttackRange 800 cm, ConeAngle 60도(좌우 30도), MaxDuration 3초, MPCost 30, Cooldown 8초가 C++ 기본값이다. 각각 RapidFireDamage, RapidFireInterval, RapidFireAttackRange, RapidFireConeAngle, RapidFireMaxDuration, RapidFireMPCost, RapidFireCooldown에 대응한다.
3. AttackMontage와 AttackEffect는 None이면 각각 BombMontage와 BombMuzzleEffect를 조회한다. 기본 반동 자세는 Animation → Bomb → Bomb Recoil Animation에 AS_Sorceress_BombRecoil이 연결돼 있어야 한다. 몽타주를 교체하려면 플레이어 스켈레톤의 DefaultSlot 연출 전용 애셋을 RapidFireAttackMontage에 지정한다.
4. 동일한 총구 효과를 사용하려면 위 원본 P_Murdock_Spreadshot과 의존 리소스를 복구한 뒤 RapidFire → AttackEffect에 지정한다. 독립 대체가 필요하면 유효한 일회성 UParticleSystem을 RapidFireAttackEffect에 지정한다. 기존 BombGun 설정을 변경할 필요는 없다.
5. PIE에서 MP 29/30, 짧게 누름, 3초 이상 유지, 종료 후 8초 재입력, 강제 종료 후 계속 누름, 피격·사망, 방향 고정과 이동 복귀를 확인한다. 반경 800과 각도 ±30도 경계, 복수 몬스터와 사망 대상, BombGun 재사용 대기 및 피해 독립성도 확인한다.

## 검증 상태

소스와 애셋 경로만 정적으로 검토했다. git diff --check에서 기존 컨트롤러 작업 영역의 82~83행 공백과 파일 끝 빈 줄이 보고됐다. 입력 설정과 사용자 변경을 보존했다. 다른 수정 파일에서는 공백 오류가 없었다. 요청에 따라 빌드, UHT, BP 컴파일, PIE, 패키징, 자동화 테스트 모두 **미실행**이다. 실제 연출, 스킬 동작, 컴파일 성공은 미확인이다. 커밋과 푸시는 하지 않았다.