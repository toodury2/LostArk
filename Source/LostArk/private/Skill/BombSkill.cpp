// Copyright Epic Games, Inc. All Rights Reserved.

#include "Skill/BombSkill.h"
#include "Player/LostArkCharacter.h"
#include "SkillExplosion.h"
#include "Animation/AnimMontage.h"
#include "Combat/CombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Player/LostArkHUD.h"
#include "TimerManager.h"

float UBombSkill::GetCooldownPercent() const
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return 0.f; }

	return !bCanBomb && FMath::IsFinite(Character->BombCoolTime) && Character->BombCoolTime > 0.f
		? FMath::Clamp(Character->GetWorldTimerManager().GetTimerRemaining(BombCoolTimeTimerHandle) / Character->BombCoolTime, 0.f, 1.f)
		: 0.f;
}

// ============================================================
// Bomb
// ============================================================

bool UBombSkill::CanExecute() const
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return false; }

	return Super::CanExecute() && !Character->IsActionLocked() && !Character->IsMovementLocked() && !bBombAttackActive
		&& !(Character->GetCurrentMP() < Character->BombMPCost);
}

bool UBombSkill::Execute(const FVector& ImpactPoint)
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return false; }

	if (!CanExecute()) { return false; }

	// 마나 소모 및 HUD 갱신
	Character->SetMP(Character->GetCurrentMP() - Character->BombMPCost);

	bCanBomb = false;
	bBombAttackActive = true;

	UE_LOG(
		LogTemp,
		Log,
		TEXT("Bomb started / Cooldown=%f / LockDuration=%f / CanBomb=%d"),
		Character->BombCoolTime,
		Character->BombLockDuration,
		bCanBomb
	);

	// Bomb 사용 중 모든 행동 입력 잠금
	// 이동 잠금과 독립된 행동 기한을 설정한다.
	const float ActionDuration = FMath::IsFinite(Character->BombLockDuration)
		? FMath::Max(Character->BombLockDuration, KINDA_SMALL_NUMBER) : KINDA_SMALL_NUMBER;
	Character->LockActionForDuration(ActionDuration);

	UE_LOG(LogTemp, Log, TEXT("Bomb action lock enabled."));


	Character->GetWorldTimerManager().SetTimer(
		BombCoolTimeTimerHandle,
		this,
		&UBombSkill::ResetBombCoolTime,
		FMath::IsFinite(Character->BombCoolTime) ? FMath::Max(Character->BombCoolTime, KINDA_SMALL_NUMBER) : KINDA_SMALL_NUMBER,
		false
	);

	BombLocation = ImpactPoint;
	// 폭발 중심을 조준 지점에서 플레이어 쪽으로 설정된 거리까지 당긴다.
	const FVector TowardPlayer = Character->GetActorLocation() - BombLocation;
	BombLocation += TowardPlayer.GetSafeNormal2D()
		* FMath::Min(TowardPlayer.Size2D(), Character->BombCenterBackOffset);

	// 기존 AttackBomb 알림 시점을 유지하되, 다른 스켈레톤/애님 클래스에서도 피해는 보장한다.
	float DamageDelay = 0.f;
	if (IsValid(Character->BombMontage))
	{
		for (const FAnimNotifyEvent& Notify : Character->BombMontage->Notifies)
		{
			if (Notify.NotifyName == TEXT("AttackBomb"))
			{
				DamageDelay = FMath::IsFinite(Notify.GetTriggerTime())
					? FMath::Max(0.f, Notify.GetTriggerTime()) : 0.f;
				break;
			}
		}
	}
	if (DamageDelay > 0.f)
	{
		Character->GetWorldTimerManager().SetTimer(BombDamageTimerHandle, this,
			&UBombSkill::BombHit, DamageDelay, false);
	}
	else
	{
		BombDamageTimerHandle = Character->GetWorldTimerManager().SetTimerForNextTick(this, &UBombSkill::BombHit);
	}

	// 폭발 구름이 활성화되어 있으면 피해 중심에서 위로 2cm 떨어진 곳에 즉시 표시한다.
	const ABombExplosionCloud* CloudDefaults = Character->BombCloudEffectClass
		? Character->BombCloudEffectClass->GetDefaultObject<ABombExplosionCloud>() : nullptr;
	if (Character->bEnableBombExplosionCloud && IsValid(CloudDefaults) && IsValid(CloudDefaults->CloudSystem) && CloudDefaults->CloudMaterial != nullptr)
	{
		LostArkCharacterSkills::SpawnExplosionCloud(*GetWorld(), *Character, Character->BombCloudEffectClass, BombLocation,
			Character->BombExplosionCloudRange, Character->BombEffectDuration, Character->BombOuterColor, Character->BombInnerColor,
			ESpawnActorScaleMethod::MultiplyWithRoot);
	}

	Character->LockMovement(Character->BombLockDuration);

	FVector Direction =
		ImpactPoint - Character->GetActorLocation();

	Direction.Z = 0.f;

	if (!Direction.IsNearlyZero())
	{
		Character->SetActorRotation(Direction.Rotation());
	}
	StartBombRecoil();

	// 기존 Blueprint의 모션·Notify·데미지 시점과 독립적으로 실제 사용에만 총구 효과를 표시한다.
	if (IsValid(Character->BombMuzzleEffect) && IsValid(Character->GunProp) && IsValid(Character->GunProp->GetStaticMesh()))
	{
		UGameplayStatics::SpawnEmitterAttached(Character->BombMuzzleEffect, Character->GunProp, NAME_None,
			Character->BombMuzzleTransform.GetLocation(), Character->BombMuzzleTransform.Rotator(), Character->BombMuzzleTransform.GetScale3D(),
			EAttachLocation::KeepRelativeOffset, true);
	}
	// 기존 블루프린트와 애님 블루프린트가 몽타주 재생을 담당한다.
	return true;
}


void UBombSkill::ResetBombCoolTime()
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }

	bCanBomb = true;

	if (IsValid(Character->LostArkHUD))
	{
		Character->LostArkHUD->UpdateBombCooldown(0.0f);
	}

	UE_LOG(LogTemp, Log, TEXT("Bomb cooldown ended."));
}

void UBombSkill::StartBombRecoil()
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }

	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	if (!IsValid(Movement) || !IsValid(Capsule) || !IsValid(Character->GetMesh()) ||
		!FMath::IsFinite(Character->MoveBackwardDistance) || Character->MoveBackwardDistance <= 0.f) { return; }

	// 이동 잠금으로 MovementMode가 None이어도 실제 바닥에 서 있는지 직접 확인한다.
	FFindFloorResult Floor;
	Movement->ComputeFloorDist(Character->GetActorLocation(), Movement->MaxStepHeight + 5.f,
		Movement->MaxStepHeight + 5.f, Floor, Capsule->GetScaledCapsuleRadius());
	if (!Floor.IsWalkableFloor() || Floor.GetDistanceToFloor() < 0.f ||
		Floor.GetDistanceToFloor() > UCharacterMovementComponent::MAX_FLOOR_DIST) { return; }

	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation StartNav;
	const FVector Feet = Character->GetActorLocation() - FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight());
	if (!IsValid(Navigation) || !Navigation->ProjectPointToNavigation(Feet, StartNav,
		FVector(10.f, 10.f, Movement->MaxStepHeight + 10.f), &Movement->GetNavAgentPropertiesRef())) { return; }

	BombRecoilDirection = -Character->GetActorForwardVector().GetSafeNormal2D();
	BombRecoilNavLocation = StartNav.Location;
	// 반동 기준 위치에는 이미 적용된 피격 흔들림을 저장하지 않는다.
	BombRecoilMeshLocation = Character->GetMesh()->GetRelativeLocation() - FVector(0.0, Character->GetDamageShakeOffset(), 0.0);
	BombRecoilDistance = Character->MoveBackwardDistance;
	BombRecoilElapsed = 0.f;
	bBombRecoiling = true;
}


void UBombSkill::UpdateBombRecoil(float DeltaSeconds)
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }

	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	if (!IsValid(Movement) || !IsValid(Capsule) || !IsValid(Character->GetMesh())) { StopBombRecoil(); return; }

	const float Duration = Character->GetBombRecoilDuration();
	const float OldAlpha = FMath::Clamp(BombRecoilElapsed / Duration, 0.f, 1.f);
	BombRecoilElapsed = FMath::Min(BombRecoilElapsed + DeltaSeconds, Duration);
	const float Alpha = BombRecoilElapsed / Duration;
	// 프레임률과 관계없이 지정한 거리에서 부드럽게 출발·정지한다.
	const auto Ease = [](float T) { return T * T * (3.f - 2.f * T); };
	const float StepDistance = BombRecoilDistance * (Ease(Alpha) - Ease(OldAlpha));
	const FVector NavEnd = BombRecoilNavLocation + BombRecoilDirection * StepDistance;
	FVector NavHit = BombRecoilNavLocation;
	const bool bNavBlocked = UNavigationSystemV1::NavigationRaycast(
		Character, BombRecoilNavLocation, NavEnd, NavHit, nullptr, Character->GetController());
	const float SafeDistance = bNavBlocked
		? FMath::Clamp(FVector::Dist2D(BombRecoilNavLocation, NavHit) - 2.f, 0.f, StepDistance)
		: StepDistance;

	const FVector Before = Character->GetActorLocation();
	FVector Proposed = Before + BombRecoilDirection * SafeDistance;
	FFindFloorResult Floor;
	Movement->ComputeFloorDist(Proposed, Movement->MaxStepHeight + 5.f,
		Movement->MaxStepHeight + 5.f, Floor, Capsule->GetScaledCapsuleRadius());
	if (!Floor.IsWalkableFloor() || Floor.GetDistanceToFloor() < 0.f) { StopBombRecoil(); return; }
	const float FloorGap = (UCharacterMovementComponent::MIN_FLOOR_DIST +
		UCharacterMovementComponent::MAX_FLOOR_DIST) * 0.5f;
	Proposed.Z += FloorGap - Floor.GetDistanceToFloor();
	FHitResult Hit;
	Character->AddActorWorldOffset(Proposed - Before, true, &Hit);
	BombRecoilNavLocation += Character->GetActorLocation() - Before;
	if (bNavBlocked || Hit.bBlockingHit || Alpha >= 1.f) { StopBombRecoil(); return; }

	// 캡슐은 접지 상태를 유지하고 메시만 올려 충돌·카메라·미니맵의 높이는 바꾸지 않는다.
	Character->GetMesh()->SetRelativeLocation(BombRecoilMeshLocation
		+ FVector(0.0, Character->GetDamageShakeOffset(), Character->BombRecoilMeshHeight * FMath::Sin(PI * Alpha)));
}


void UBombSkill::StopBombRecoil()
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }

	if (bBombRecoiling && IsValid(Character->GetMesh()))
	{
		Character->GetMesh()->SetRelativeLocation(BombRecoilMeshLocation + FVector(0.0, Character->GetDamageShakeOffset(), 0.0));
	}
	bBombRecoiling = false;
}


// ============================================================
// Bomb Notify
// ============================================================

void UBombSkill::BombHit()
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }

	// 실제로 시작해 아직 피해를 적용하지 않은 폭탄 공격만 처리한다.
	if (!bBombAttackActive)
	{
		return;
	}

	// 한 번만 공격 가능
	bBombAttackActive = false;
	// 기존 Blueprint 알림이 먼저 호출해도 예약된 피해와 중복 적용하지 않는다.
	Character->GetWorldTimerManager().ClearTimer(BombDamageTimerHandle);

	UE_LOG(
		LogTemp,
		Log,
		TEXT("Applying bomb area damage.")
	);

	//DrawDebugSphere(
	//	GetWorld(),
	//	BombLocation,
	//	BombRadius,
	//	32,
	//	FColor::Red,
	//	false,
	//	2.f
	//);

	UCombatComponent::ApplyRadialDamage(GetWorld(), *Character, BombLocation, Character->BombDamage, Character->BombRadius);
}

float UBombSkill::GetRecoilProgress() const
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return 0.f; }

	return FMath::Clamp(BombRecoilElapsed / Character->GetBombRecoilDuration(), 0.f, 1.f);
}

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
// 공격과 무관한 대기 타이머만 지우고 정상 만료와 같은 HUD 처리를 수행한다.
void UBombSkill::ResetCooldownForTesting()
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }

	FTimerManager& Timers = Character->GetWorldTimerManager();
	if (Timers.TimerExists(BombCoolTimeTimerHandle))
	{
		Timers.ClearTimer(BombCoolTimeTimerHandle);
		ResetBombCoolTime();
	}
}
#endif

void UBombSkill::Cleanup()
{
	StopBombRecoil();
	bBombAttackActive = false;
	Super::Cleanup();
}
