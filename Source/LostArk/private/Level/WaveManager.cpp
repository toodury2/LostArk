// Fill out your copyright notice in the Description page of Project Settings.


#include "Level/WaveManager.h"
#include "Level/Crystal.h"
#include "Level/SpawnPoint.h"

#include "Player/LostArkCharacter.h"
#include "Player/LostArkHUD.h"

#include "Monster/BaseMonster.h"

#include "Kismet/GameplayStatics.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"

// Sets default values
AWaveManager::AWaveManager()
{
	// Crystal 파괴와 몬스터 사망 콜백으로 진행하므로 Tick을 사용하지 않는다.
	PrimaryActorTick.bCanEverTick = false;

}

void AWaveManager::BeginPlay()
{
	Super::BeginPlay();

	TotalMonsterCount =
		(MaxNormalMonsterCount * FinalWave)
		+ NamedNormalMonsterCount;

	CurrentKillCount = 0;

	SpawnNextCrystal();
}

void AWaveManager::OnMonsterKilled()
{
	AliveMonsterCount--;
	CurrentKillCount++;

	UE_LOG(LogTemp, Log,
		TEXT("Monster killed / Wave: %d / Alive in wave: %d"),
		CurrentWave,
		AliveMonsterCount);

	if (LostArkHUD)
	{
		LostArkHUD->UpdateMonsterCount(CurrentKillCount);
	}

	if (AliveMonsterCount <= 0)
	{
		AllMonsterKilled();
	}
}

void AWaveManager::AllMonsterKilled()
{
	CurrentWave++;

	if (CurrentWave > FinalWave)
	{
		GameOver();
		return;
	}

	SpawnNextCrystal();
}


void AWaveManager::SpawnMonsterWave()
{
	// ---------- Crystal Setup ----------
	const int32 CrystalIndex = CurrentWave - 1;

	UE_LOG(LogTemp, Log,
		TEXT("Spawning wave %d of %d."),
		CurrentWave,
		FinalWave);

	if (!Crystals.IsValidIndex(CrystalIndex) || !Crystals[CrystalIndex])
	{
		return;
	}

	ACrystal* CurrentCrystal = Crystals[CrystalIndex];


	// ---------- Spawn Settings ----------
	const FVector CrystalLocation = CurrentCrystal->GetActorLocation();

	AliveMonsterCount = 0;

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	// 스폰 중에도 웨이브 매니저의 클래스와 수량 설정을 사용한다.
	const auto SpawnMonsters = [&](const TSubclassOf<ABaseMonster>& MonsterClass, const int32& MonsterCount, bool bRare)
	{
		for (int32 i = 0; i < MonsterCount; ++i)
		{
			const FVector SpawnLocation = CrystalLocation + FVector(
				FMath::RandRange(-MonsterSpawnRadius, MonsterSpawnRadius),
				FMath::RandRange(-MonsterSpawnRadius, MonsterSpawnRadius),
				0.f
			);

			const FRotator SpawnRotation(
				0.f,
				FMath::RandRange(0.f, 360.f),
				0.f
			);

			ABaseMonster* SpawnedMonster = GetWorld()->SpawnActor<ABaseMonster>(
				MonsterClass,
				SpawnLocation,
				SpawnRotation,
				SpawnParams
			);

			if (SpawnedMonster)
			{
				if (bRare)
				{
					UE_LOG(LogTemp, Log, TEXT("Rare monster spawned."));
				}
				SpawnedMonster->SetWaveManager(this);
				AliveMonsterCount++;
			}
		}
	};

	SpawnMonsters(NormalMonsterClass, MaxNormalMonsterCount, false);
	if (CurrentWave == FinalWave)
	{
		SpawnMonsters(NamedMonsterClass, NamedNormalMonsterCount, true);
	}
}

void AWaveManager::SpawnNextCrystal()
{
	UE_LOG(LogTemp, Log,
		TEXT("Crystal spawn requested / Wave: %d / Final wave: %d / Spawn points: %d"),
		CurrentWave,
		FinalWave,
		CrystalSpawnPoints.Num());

	if (CurrentWave > FinalWave)
	{
		UE_LOG(LogTemp, Error, TEXT("Cannot spawn a Crystal beyond the final wave."));
		return;
	}
	const int32 SpawnPointIndex = CurrentWave - 1;

	if (!CrystalSpawnPoints.IsValidIndex(SpawnPointIndex))
	{
		UE_LOG(LogTemp, Error,
			TEXT("No Crystal spawn point at index %d."),
			SpawnPointIndex);
		return;
	}

	ASpawnPoint* SpawnPoint = CrystalSpawnPoints[SpawnPointIndex];

	if (!SpawnPoint)
	{
		UE_LOG(LogTemp, Error, TEXT("The selected Crystal spawn point is null."));
		return;
	}

	if (!CrystalFactory)
	{
		UE_LOG(LogTemp, Error, TEXT("No Crystal class is configured."));
		return;
	}

	UE_LOG(LogTemp, Log,
		TEXT("Using Crystal spawn point %s at %s."),
		*GetNameSafe(SpawnPoint),
		*SpawnPoint->GetActorLocation().ToString());

	ACrystal* Crystal = GetWorld()->SpawnActor<ACrystal>(
		CrystalFactory,
		SpawnPoint->GetActorLocation(),
		SpawnPoint->GetActorRotation()
	);

	if (!Crystal)
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to spawn the Crystal."));
		return;
	}

	UE_LOG(LogTemp, Log,
		TEXT("Crystal spawned: %s."),
		*GetNameSafe(Crystal));

	AliveMonsterCount = 0;

	if (Crystal)
	{
		Crystal->SetWaveManager(this);
		Crystals.Add(Crystal);
	}
}

void AWaveManager::OnCrystalDestroyed()
{
	SpawnMonsterWave();

	UE_LOG(LogTemp, Log, TEXT("Crystal destroyed; wave spawn requested."));
}


void AWaveManager::GameOver()
{
	if (bGameOverShown)
	{
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("Game over requested."));

	APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);

	UE_LOG(LogTemp, Log,
		TEXT("Game over setup / Player controller: %s / Widget class: %s"),
		*GetNameSafe(PC),
		*GetNameSafe(GameOverWidgetClass));

	if (PC && GameOverWidgetClass)
	{
		UUserWidget* Widget =
			CreateWidget<UUserWidget>(PC, GameOverWidgetClass);

		if (Widget)
		{
			bGameOverShown = true;
			UE_LOG(LogTemp, Log, TEXT("Game over widget created."));
			Widget->AddToViewport(100);

			PC->SetShowMouseCursor(true);

			FInputModeUIOnly InputMode;
			InputMode.SetWidgetToFocus(Widget->TakeWidget());
			PC->SetInputMode(InputMode);

			//UGameplayStatics::SetGamePaused(GetWorld(), true);
		}
	}
}

void AWaveManager::SetLostArkHUD(ULostArkHUD* HUD)
{
	LostArkHUD = HUD;

	if (LostArkHUD)
	{
		LostArkHUD->Init();
		LostArkHUD->UpdateMonsterCount(CurrentKillCount);
	}
}
