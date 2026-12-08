// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WaveManager.generated.h"

class ACrystal;
class ABaseMonster;
class ASpawnPoint;
class UUserWidget;
class ALostArkCharacter;
class ULostArkHUD;

// 초기화와 처치 시점에 현재 던전 진행도를 전달한다.
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnDungeonProgressChanged, int32, int32, float);

UCLASS()
class LOSTARK_API AWaveManager : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AWaveManager();

	void OnMonsterKilled();
	void AllMonsterKilled();

protected:
	virtual void BeginPlay() override;

private:
	// 플레이어 사망과 웨이브 완료가 겹쳐도 결과 화면은 한 번만 표시한다.
	bool bGameOverShown = false;

	int32 CurrentWave = 1;
	int32 AliveMonsterCount = 0;

	// 같은 웨이브의 스폰 요청을 한 번만 처리한다.
	int32 LastSpawnedWave = 0;
	// 스폰이 끝나고 생존 집계로 웨이브를 완료할 수 있을 때만 활성화한다.
	bool bCanFinishWave = false;

	// 웨이브마다 레벨에 CrystalSpawnPoints 항목이 필요하다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (AllowPrivateAccess = "true", ClampMin = "1", ToolTip = "던전의 전체 웨이브 수입니다. 웨이브마다 Crystal Spawn Points 항목이 필요합니다."))
	int32 FinalWave = 3;

public:
	void SpawnMonsterWave();
	void SpawnNextCrystal();

public:
	UPROPERTY(EditAnywhere, Category = "UI")
	TSubclassOf<UUserWidget> GameOverWidgetClass;

public:
	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = "0", ToolTip = "각 웨이브에서 생성할 일반 몬스터 수입니다. 0이면 일반 몬스터를 생성하지 않습니다."))
	int32 MaxNormalMonsterCount = 5;

	UPROPERTY()
	ALostArkCharacter* Player = nullptr;

	UPROPERTY()
	ULostArkHUD* LostArkHUD = nullptr;

	// 최종 웨이브에서 생성하는 희귀 몬스터 수다.
	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = "0", ToolTip = "최종 웨이브에 추가하는 희귀 몬스터 수입니다. 0이면 추가하지 않습니다."))
	int32 NamedNormalMonsterCount = 1;

	UPROPERTY(EditAnywhere, Category = "Chaos")
	TSubclassOf<class ACrystal> CrystalFactory;

	UPROPERTY(EditAnywhere, Category = "Chaos")
	TArray<ACrystal*> Crystals;

	UPROPERTY(EditAnywhere, Category = "Chaos")
	TArray<ASpawnPoint*> CrystalSpawnPoints;

	UFUNCTION(BlueprintCallable)
	void SetLostArkHUD(ULostArkHUD* HUD);

public:
	UPROPERTY(EditAnywhere, Category = "Spawn")
	TSubclassOf<ABaseMonster> NormalMonsterClass;

	UPROPERTY(EditAnywhere, Category = "Spawn")
	TSubclassOf<ABaseMonster> NamedMonsterClass;

	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = "0.0", Units = "cm", ToolTip = "Crystal 위치를 기준으로 X축과 Y축 각각에 적용하는 최대 스폰 오프셋입니다."))
	float MonsterSpawnRadius = 500.f;

	// 플레이 중 집계한 처치 수이며 HUD가 이 값을 표시한다.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Spawn")
	int32 CurrentKillCount = 0;

	int32 TotalMonsterCount = 0;

	int32 GetTotalMonsterCount() const { return TotalMonsterCount; }
	float GetDungeonProgress() const;
	FOnDungeonProgressChanged OnDungeonProgressChanged;

	void OnCrystalDestroyed();
	
	void GameOver();

private:
	void BroadcastDungeonProgress();
};
