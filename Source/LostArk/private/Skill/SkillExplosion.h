// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "Player/LostArkCharacter.h"
#include "Combat/BombExplosionCloud.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

namespace LostArkCharacterSkills
{
	// 피해 중심 위에 구름을 지연 생성하고, BeginPlay 전에 이번 폭발의 연출값을 적용한다.
	inline ABombExplosionCloud* SpawnExplosionCloud(UWorld& World, ALostArkCharacter& Owner,
		TSubclassOf<ABombExplosionCloud> CloudClass, const FVector& Location, float Radius, float Duration,
		const FLinearColor& OuterColor, const FLinearColor& InnerColor, ESpawnActorScaleMethod FinishScaleMethod)
	{
		const FTransform EffectTransform(FRotator::ZeroRotator, Location + FVector(0.f, 0.f, 2.f));
		ABombExplosionCloud* Explosion = World.SpawnActorDeferred<ABombExplosionCloud>(
			CloudClass, EffectTransform, &Owner, &Owner, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (IsValid(Explosion))
		{
			Explosion->InitializeExplosion(Radius, Duration, OuterColor, InnerColor);
			UGameplayStatics::FinishSpawningActor(Explosion, EffectTransform, FinishScaleMethod);
		}
		return Explosion;
	}
}
