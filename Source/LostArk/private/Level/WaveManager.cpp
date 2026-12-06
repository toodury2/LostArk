// Fill out your copyright notice in the Description page of Project Settings.


#include "Level/WaveManager.h"
#include "Level/Crystal.h"
#include "Level/SpawnPoint.h"

#include "Player/LostArkPlayerController.h"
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
	BroadcastDungeonProgress();

	SpawnNextCrystal();
}

void AWaveManager::OnMonsterKilled()
{
	if (AliveMonsterCount <= 0)
	{
		return;
	}

	AliveMonsterCount--;
	CurrentKillCount++;

	UE_LOG(LogTemp, Log,
		TEXT("Monster killed / Wave: %d / Alive in wave: %d"),
		CurrentWave,
		AliveMonsterCount);

	BroadcastDungeonProgress();

	if (AliveMonsterCount == 0)
	{
		AllMonsterKilled();
	}
}

void AWaveManager::AllMonsterKilled()
{
	if (!bCanFinishWave || AliveMonsterCount != 0)
	{
		return;
	}

	bCanFinishWave = false;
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
	if (LastSpawnedWave == CurrentWave || CurrentWave > FinalWave || bGameOverShown)
	{
		return;
	}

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

	LastSpawnedWave = CurrentWave;
	int32 SpawnedMonsterCount = 0;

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

			if (IsValid(SpawnedMonster) && !SpawnedMonster->bIsDead)
			{
				SpawnedMonster->SetWaveManager(this);
				AliveMonsterCount++;
				SpawnedMonsterCount++;
				if (bRare)
				{
					UE_LOG(LogTemp, Log, TEXT("Rare monster spawned."));
				}
			}
			else
			{
				UE_LOG(LogTemp, Warning,
					TEXT("Monster failed to enter wave / Wave: %d / Class: %s / Spawn: %d of %d"),
					CurrentWave, *GetNameSafe(MonsterClass.Get()), i + 1, MonsterCount);
			}
		}
	};

	SpawnMonsters(NormalMonsterClass, MaxNormalMonsterCount, false);
	if (CurrentWave == FinalWave)
	{
		SpawnMonsters(NamedMonsterClass, NamedNormalMonsterCount, true);
	}

	if (SpawnedMonsterCount == 0)
	{
		// 실패한 웨이브는 처치나 클리어로 집계하지 않고 기존 결과 화면에서 재시작할 수 있게 한다.
		UE_LOG(LogTemp, Error,
			TEXT("Dungeon stopped: no monsters spawned / Wave: %d / Normal class: %s / Named class: %s"),
			CurrentWave, *GetNameSafe(NormalMonsterClass.Get()), *GetNameSafe(NamedMonsterClass.Get()));
		GameOver();
		return;
	}

	// 스폰 도중 처리된 사망은 집계하고, 웨이브 전환은 스폰이 끝난 후에만 허용한다.
	bCanFinishWave = true;
	if (AliveMonsterCount == 0)
	{
		AllMonsterKilled();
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

	// 프로젝트 컨트롤러가 결과 화면의 소유권과 정리를 맡는다.
	if (ALostArkPlayerController* LocalController = Cast<ALostArkPlayerController>(PC))
	{
		bGameOverShown = LocalController->ShowGameOver(GameOverWidgetClass);
		return;
	}

	// 다른 컨트롤러를 사용하는 기존 레벨의 표시 경로다.
	if (IsValid(PC) && GameOverWidgetClass)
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

float AWaveManager::GetDungeonProgress() const
{
	return TotalMonsterCount > 0
		? FMath::Clamp(static_cast<float>(CurrentKillCount) / TotalMonsterCount, 0.f, 1.f)
		: 0.f;
}

void AWaveManager::BroadcastDungeonProgress()
{
	OnDungeonProgressChanged.Broadcast(CurrentKillCount, TotalMonsterCount, GetDungeonProgress());
}

void AWaveManager::SetLostArkHUD(ULostArkHUD* HUD)
{
	// 기존 블루프린트 호출을 진행도 구독에 연결한다.
	if (IsValid(LostArkHUD) && LostArkHUD != HUD)
	{
		LostArkHUD->UnbindWaveProgress();
	}
	LostArkHUD = HUD;
	if (IsValid(HUD))
	{
		HUD->BindWaveProgress(this);
	}
}
