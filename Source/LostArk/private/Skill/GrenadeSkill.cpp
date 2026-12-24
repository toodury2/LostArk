// Copyright Epic Games, Inc. All Rights Reserved.

#include "Skill/GrenadeSkill.h"
#include "Player/LostArkCharacter.h"
#include "SkillExplosion.h"
#include "Animation/AnimMontage.h"
#include "Combat/CombatComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraSystem.h"
#include "Player/LostArkHUD.h"
#include "TimerManager.h"

float UGrenadeSkill::GetCooldownPercent() const
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return 0.f; }

	return ActiveGrenadeCooldown > 0.f
		? FMath::Clamp(Character->GetWorldTimerManager().GetTimerRemaining(GrenadeCooldownTimer) / ActiveGrenadeCooldown, 0.f, 1.f)
		: 0.f;
}

bool UGrenadeSkill::CanExecute() const
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return false; }

	return Super::CanExecute() && Character->GetCurrentHP() > 0.f
		&& Character->GetCurrentMP() >= Character->GrenadeMPCost
		&& !Character->IsActionLocked()
		&& !Character->IsMovementLocked()
		&& !bGrenadeInFlight
		&& !Character->GetWorldTimerManager()
			.IsTimerActive(GrenadeReleaseTimer);
}

bool UGrenadeSkill::Execute(const FVector& ImpactPoint)
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return false; }
	UStaticMeshComponent* GrenadeProp = Character->GetGrenadeProp();

	if (!CanExecute()
		|| !IsValid(Character->CombatComponent))
	{
		return false;
	}

	// 마나 소모
	Character->SetMP(Character->GetCurrentMP() - Character->GrenadeMPCost);

	const FVector Direction = (ImpactPoint - Character->GetActorLocation()).GetSafeNormal2D();
	if (!Direction.IsNearlyZero())
	{
		Character->SetActorRotation(Direction.Rotation());
	}

	// AM_Grenade의 오른손 릴리스 키에 맞춰 손에서 소품을 놓는다.
	const float ReleaseDelay = IsValid(Character->GrenadeMontage) && Character->PlayAnimMontage(Character->GrenadeMontage) > 0.f
		? Character->GrenadeReleaseDelay : Character->GrenadeFallbackReleaseDelay;
	Character->LockActionForDuration(ReleaseDelay);
	Character->LockMovement(ReleaseDelay);

	GrenadeTarget = ImpactPoint;
	// 손을 떠난 뒤의 비행 시간에 설정된 배율을 적용한다.
	const float FlightDuration = FMath::IsFinite(Character->GrenadeFuse) ? Character->GrenadeFuse : 0.65f;
	ActiveGrenadeFlightDuration = FMath::Max(FlightDuration * Character->GrenadeFlightDurationScale, 0.05f);
	const float Cooldown = FMath::IsFinite(Character->GrenadeCooldown) ? Character->GrenadeCooldown : 5.f;
	ActiveGrenadeCooldown = FMath::Max(Cooldown, ReleaseDelay + ActiveGrenadeFlightDuration);

	if (IsValid(GrenadeProp) && IsValid(Character->GrenadeMesh))
	{
		const FVector Extent = Character->GrenadeMesh->GetBounds().BoxExtent;
		const double Diameter = 2.0 * Extent.GetMax();
		if (Diameter > UE_KINDA_SMALL_NUMBER)
		{
			GrenadeProp->SetStaticMesh(Character->GrenadeMesh);
			GrenadeProp->SetMaterial(0, Character->GrenadeMaterial);
			GrenadeProp->SetWorldScale3D(FVector(Character->GrenadeVisualDiameter / Diameter));
			GrenadeProp->SetWorldLocation(GetGrenadeHandLocation());
			GrenadeProp->SetHiddenInGame(false);
		}
	}

	// 오른손으로 수류탄을 쥔 동안 총 소품이 겹치지 않게 한다.
	bRestoreGrenadeGun = IsValid(Character->GunProp) && !Character->GunProp->bHiddenInGame;
	if (bRestoreGrenadeGun)
	{
		Character->GunProp->SetHiddenInGame(true);
	}

	Character->GetWorldTimerManager().SetTimer(GrenadeReleaseTimer, this, &UGrenadeSkill::ReleaseGrenade,
		ReleaseDelay, false);
	Character->GetWorldTimerManager().SetTimer(GrenadeCooldownTimer, this, &UGrenadeSkill::ResetGrenadeCooldown,
		ActiveGrenadeCooldown, false);
	if (IsValid(Character->LostArkHUD))
	{
		Character->LostArkHUD->UpdateGrenadeCooldown(1.f);
	}
	return true;
}

FVector UGrenadeSkill::GetGrenadeHandLocation() const
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return FVector::ZeroVector; }

	const USkeletalMeshComponent* CharacterMesh = Character->GetMesh();
	if (IsValid(CharacterMesh) && CharacterMesh->GetBoneIndex(TEXT("hand_r")) != INDEX_NONE)
	{
		const FVector Hand = CharacterMesh->GetSocketLocation(TEXT("hand_r"));
		const FVector Knuckle = CharacterMesh->DoesSocketExist(TEXT("middle_01_r"))
			? CharacterMesh->GetSocketLocation(TEXT("middle_01_r")) : Hand;
		return FMath::Lerp(Hand, Knuckle, 0.65f) + Character->GetActorForwardVector() * 3.f;
	}

	return Character->GetActorLocation() + Character->GetActorForwardVector() * 35.f;
}

void UGrenadeSkill::ReleaseGrenade()
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }

	GrenadeFlightStart = GetGrenadeHandLocation();
	GrenadeFlightElapsed = 0.f;
	GrenadeArcHeight = FMath::Clamp(FVector::Dist2D(GrenadeFlightStart, GrenadeTarget) * Character->GrenadeArcHeightScale,
		Character->GrenadeArcMinHeight, FMath::Max(Character->GrenadeArcMinHeight, Character->GrenadeArcMaxHeight));
	bGrenadeInFlight = true;
}

void UGrenadeSkill::UpdateGrenadeFlight(float DeltaSeconds)
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }
	UStaticMeshComponent* GrenadeProp = Character->GetGrenadeProp();

	if (Character->GetWorldTimerManager().IsTimerActive(GrenadeReleaseTimer))
	{
		if (IsValid(GrenadeProp))
		{
			GrenadeProp->SetWorldLocation(GetGrenadeHandLocation());
		}
		return;
	}

	if (!bGrenadeInFlight)
	{
		return;
	}

	GrenadeFlightElapsed += DeltaSeconds;
	const float Alpha = FMath::Clamp(GrenadeFlightElapsed / ActiveGrenadeFlightDuration, 0.f, 1.f);
	if (IsValid(GrenadeProp))
	{
		// 두 끝점을 잇는 직선 위에 포물선 높이를 더한다.
		const FVector LandingCenter = GrenadeTarget + FVector(0.f, 0.f, 6.f);
		FVector Position = FMath::Lerp(GrenadeFlightStart, LandingCenter, Alpha);
		Position.Z += 4.f * GrenadeArcHeight * Alpha * (1.f - Alpha);
		GrenadeProp->SetWorldLocationAndRotation(Position, FRotator(360.f * Alpha, 0.f, 0.f));
	}
	if (Alpha >= 1.f)
	{
		bGrenadeInFlight = false;
		if (IsValid(GrenadeProp))
		{
			GrenadeProp->SetHiddenInGame(true);
		}
		if (bRestoreGrenadeGun && IsValid(Character->GunProp))
		{
			Character->GunProp->SetHiddenInGame(false);
		}
		bRestoreGrenadeGun = false;
		DetonateGrenade(GrenadeTarget);
	}
}

void UGrenadeSkill::DetonateGrenade(FVector Location)
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }

	UWorld* World = GetWorld();
	if (!IsValid(World) || !IsValid(Character->CombatComponent))
	{
		return;
	}

	UNiagaraSystem* Effect = Character->GrenadeEffect.Get();
	if (!IsValid(Effect))
	{
		// 전용 Niagara가 없으면 기존 폭발 구름을 Grenade 반경과 색으로 재사용한다.
		const ABombExplosionCloud* CloudDefaults = Character->BombCloudEffectClass
			? Character->BombCloudEffectClass->GetDefaultObject<ABombExplosionCloud>() : nullptr;
		ABombExplosionCloud* Explosion = nullptr;
		if (IsValid(CloudDefaults) && IsValid(CloudDefaults->CloudSystem) && IsValid(CloudDefaults->CloudMaterial))
		{
			Explosion = LostArkCharacterSkills::SpawnExplosionCloud(*World, *Character, Character->BombCloudEffectClass, Location,
				Character->GrenadeRadius, Character->GrenadeExplosionCloudDuration,
				FLinearColor(1.f, 0.14f, 0.012f), FLinearColor(1.f, 0.65f, 0.03f),
				ESpawnActorScaleMethod::OverrideRootScale);
		}

		Effect = IsValid(Explosion) ? nullptr : Character->AttackEffect;
	}

	Character->CombatComponent->ExecuteBasicAttack(Location, Character->GrenadeDamage, Character->GrenadeRadius, Effect);
}

void UGrenadeSkill::ResetGrenadeCooldown()
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }

	ActiveGrenadeCooldown = 0.f;
	if (IsValid(Character->LostArkHUD))
	{
		Character->LostArkHUD->UpdateGrenadeCooldown(0.f);
	}
}

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
// 공격과 무관한 대기 타이머만 지우고 정상 만료와 같은 HUD 처리를 수행한다.
void UGrenadeSkill::ResetCooldownForTesting()
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }

	FTimerManager& Timers = Character->GetWorldTimerManager();
	if (Timers.TimerExists(GrenadeCooldownTimer))
	{
		Timers.ClearTimer(GrenadeCooldownTimer);
		ResetGrenadeCooldown();
	}
}
#endif

void UGrenadeSkill::Cleanup()
{
	if (ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor()))
	{
		if (auto* Prop = Character->GetGrenadeProp(); IsValid(Prop)) { Prop->SetHiddenInGame(true); }
		if (bRestoreGrenadeGun && IsValid(Character->GunProp)) { Character->GunProp->SetHiddenInGame(false); }
	}
	bGrenadeInFlight = false;
	bRestoreGrenadeGun = false;
	Super::Cleanup();
}
