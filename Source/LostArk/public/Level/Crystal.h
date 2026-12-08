// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "Crystal.generated.h"

class AWaveManager;

UCLASS()
class LOSTARK_API ACrystal : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	ACrystal();

	void SetWaveManager(AWaveManager* InWaveManager)
	{
		WaveManager = InWaveManager;
	}
private:
	UPROPERTY()
	AWaveManager* WaveManager = nullptr;

	// 초기 체력 설정은 유지하고 피격 시 현재 체력만 감소시킨다.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Crystal|Stats", meta = (AllowPrivateAccess = "true", ToolTip = "플레이 중 Crystal의 남은 피격 횟수입니다."))
	int32 CurrentHP = 0;

	// Shake
	FVector OriginalMeshLocation;

	FTimerHandle ShakeTimerHandle;
	FTimerHandle ShakeEndTimerHandle;

	void StartShake();
	void UpdateShake();
	void EndShake();

	UPROPERTY(EditAnywhere, Category = "Shake", meta = (ClampMin = "0.0", Units = "s", ToolTip = "피격 후 흔들림을 끝내고 원래 위치로 복귀하기까지의 시간입니다. 0이면 흔들지 않습니다."))
	float ShakeDuration = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Shake", meta = (ClampMin = "0.0", Units = "cm", ToolTip = "흔들릴 때 원래 위치에서 X축과 Y축 각각에 적용할 최대 이동 거리입니다."))
	float ShakeStrength = 10.f;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, Category = "Crystal|Stats", meta = (ClampMin = "1", DisplayName = "Max HP", ToolTip = "시작 시 현재 체력에 적용할 초기 피격 허용 횟수입니다."))
	int32 HP = 3;

	UPROPERTY(VisibleAnywhere)
	class UStaticMeshComponent* CrystalMesh;

public:
	virtual float TakeDamage(
		float DamageAmount,
		const FDamageEvent& DamageEvent,
		AController* EventInstigator,
		AActor* DamageCauser
	) override;

	virtual void Destroyed() override;
};
