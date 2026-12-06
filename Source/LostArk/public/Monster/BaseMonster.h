// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"

#include "BaseMonster.generated.h"

class ALostArkCharacter;
class AWaveManager;
class UAnimMontage;

UCLASS(Abstract)
class LOSTARK_API ABaseMonster : public ACharacter
{
	GENERATED_BODY()

private:
	UPROPERTY();
	AWaveManager* WaveManager = nullptr;

public:
	// Sets default values for this character's properties
	ABaseMonster();

	void SetWaveManager(AWaveManager* InWaveManager)
	{
		WaveManager = InWaveManager;
	}

// Property
	FTimerHandle AttackTimerHandle;

	// 스폰 시 적용할 최대 체력이다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monster|Stats", meta = (ClampMin = "1.0"))
	float maxHP = 100.0f;

	// 현재 체력은 피해 처리에서 갱신한다.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Monster|Stats")
	float currentHP = 100.0f;

	// 대상과의 거리가 이 범위 안에 들어오면 공격한다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monster|Attack", meta = (ClampMin = "0.0", Units = "cm"))
	float attackRange = 150.0f;

	// 공격 적중 노티파이가 실행될 때 적용하는 피해량이다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monster|Attack", meta = (ClampMin = "0.0"))
	float attackPoint = 150.0f;

	// 활성 경로가 없을 때 새 추적 요청을 보내는 최소 간격이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster|Movement", meta = (ClampMin = "0.0", Units = "s"))
	double ChaseRequestInterval = 0.25;

	UFUNCTION(BlueprintCallable)
	void ResetAttack();

	virtual void Attack();
	virtual void AttackHit();

	// 추적하던 플레이어의 사망 통지를 받으면 이동과 공격을 즉시 끝낸다.
	void StopForDeadTarget(const ALostArkCharacter* DeadPlayer);

	UPROPERTY()
	ALostArkCharacter* targetPlayer = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Monster")
	UAnimMontage* AttackMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Monster")
	UAnimMontage* DeathMontage;

	// 생성 직후 기존 AI 행동에 앞서 재생할 몽타주다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Monster")
	TObjectPtr<UAnimMontage> RespawnMontage;

// Bool
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Monster")
	bool bIsDead = false;

	// 공격을 시작하면 설정하고 공격 종료 처리에서 해제한다.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Monster|Attack")
	bool bIsAttacking = false;

	//virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation) override;

public:

	virtual float TakeDamage(
		float DamageAmount,
		const FDamageEvent& DamageEvent,
		AController* EventInstigator,
		AActor* DamageCauser
	) override;


	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	// 제거될 때 다른 몬스터의 이동 무시 목록에서 이 몬스터를 정리한다.
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 치명타일 때 전달받은 처치 보상 여부를 사망 처리에 사용한다.
	virtual void OnDamaged(float Damage, bool bChargeIdentityOnDeath = true);
	// 사망을 한 번만 처리하고, 보상 대상인 경우 아이덴티티를 충전한다.
	virtual void DieProcess(bool bChargeIdentityOnDeath = true);

	virtual ALostArkCharacter* FindTarget();
	virtual void MoveToTarget(float DeltaTime);
	virtual bool IsTargetInAttackRange() const;

private:
	// 경로를 찾지 못해도 매 프레임 경로 탐색을 다시 요청하지 않는다.
	double NextChaseRequestTime = 0.0;

	// 플레이어 사망 시 활성 이동 요청과 공격을 한 번만 정리한다.
	bool bStoppedForDeadTarget = false;

	// 생존·생성 상태와 피해량을 확인하고 플레이어 사망 이후 도착한 피해를 차단한다.
	bool CanReceiveDamage(float Damage) const;

	// 생성 몽타주가 재생되는 동안 이동과 공격 진입을 막는다.
	bool bIsRespawning = false;

	// 생성 몽타주의 블렌드 아웃까지 끝나면 기존 AI 행동을 재개한다.
	void OnRespawnMontageEnded(UAnimMontage* Montage, bool bInterrupted);

	void OnDeathMontageEnded(UAnimMontage* Montage, bool bInterrupted);

	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
};
