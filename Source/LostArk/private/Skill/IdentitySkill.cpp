// Copyright Epic Games, Inc. All Rights Reserved.

#include "Skill/IdentitySkill.h"
#include "Player/LostArkCharacter.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/BaseMonster.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Engine/World.h"

bool UIdentitySkill::CanExecute() const
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return false; }

	return Super::CanExecute() && Character->IsIdentityGaugeFull() && !Character->IsDead() && !Character->IsActionLocked() && !Character->IsMovementLocked();
}

bool UIdentitySkill::Execute(const FVector& ImpactPoint)
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return false; }

	if (ImpactPoint.ContainsNaN() || !CanExecute())
	{
		return false;
	}

	// 비용을 먼저 소비하고 범위 안 살아 있는 몬스터에 기존 피해 경로를 사용한다.
	Character->ResetIdentityGauge();

	if (IsValid(Character->GetIdentitySkillEffect()))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(Character, Character->GetIdentitySkillEffect(), ImpactPoint);
	}

	if (Character->GetIdentitySkillRadius() > 0.f && Character->GetIdentitySkillDamage() > 0.f)
	{
		const double RadiusSquared = FMath::Square(static_cast<double>(Character->GetIdentitySkillRadius()));
		AController* DamageInstigator = Character->GetController();
		for (TActorIterator<ABaseMonster> Monster(GetWorld()); Monster; ++Monster)
		{
			// 캡슐 하단을 기준으로 지면 충격파의 피해 반경을 판단한다.
			const float FootOffset = Monster->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			const FVector MonsterFeet = Monster->GetActorLocation() - FVector(0.f, 0.f, FootOffset);
			if (!Monster->bIsDead && FVector::DistSquared(ImpactPoint, MonsterFeet) <= RadiusSquared)
			{
				UGameplayStatics::ApplyDamage(*Monster, Character->GetIdentitySkillDamage(), DamageInstigator, Character,
					UIdentitySkillDamageType::StaticClass());
			}
		}
	}
	return true;
}
