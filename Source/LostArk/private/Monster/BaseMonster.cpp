// Fill out your copyright notice in the Description page of Project Settings.


#include "Monster/BaseMonster.h"
#include "Animation/AnimInstance.h"
#include "GameFramework/CharacterMovementComponent.h"

#include "Kismet/GameplayStatics.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "Engine/DamageEvents.h"
#include "Engine/LocalPlayer.h"

#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"

#include "UI/DamageNumberSubsystem.h"
#include "Player/LostArkCharacter.h"
#include "Level/WaveManager.h"

// Sets default values
ABaseMonster::ABaseMonster()
{
	// 추적 대상과 공격 거리 변화를 매 프레임 확인하기 위해 Tick을 활성화한다.
	PrimaryActorTick.bCanEverTick = true;

	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();

	// Rampage 이동 애니메이션에 필요한 경로 가속도를 기본값으로 제공한다.
	if (UCharacterMovementComponent* Movement = GetCharacterMovement(); IsValid(Movement))
	{
		Movement->GetNavMovementProperties()->bUseAccelerationForPaths = true;
	}
}

// Called when the game starts or when spawned
void ABaseMonster::BeginPlay()
{
	Super::BeginPlay();

	UE_LOG(LogTemp, Log, TEXT("Monster controller: %s"), *GetNameSafe(GetController()));

	currentHP = maxHP;

	FindTarget();

	// 생성 시 서로의 캡슐 이동 검사에서만 제외해 조준과 폭발 판정은 유지한다.
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	for (TActorIterator<ABaseMonster> It(GetWorld()); It; ++It)
	{
		ABaseMonster* OtherMonster = *It;
		if (OtherMonster != this && IsValid(OtherMonster))
		{
			if (UCapsuleComponent* OtherCapsule = OtherMonster->GetCapsuleComponent(); IsValid(OtherCapsule))
			{
				Capsule->IgnoreActorWhenMoving(OtherMonster, true);
				OtherCapsule->IgnoreActorWhenMoving(this, true);
			}
		}
	}

	// 생성 몽타주가 실제로 재생될 때만 기존 AI 행동을 잠근다.
	if (USkeletalMeshComponent* MonsterMesh = GetMesh(); IsValid(MonsterMesh) && IsValid(RespawnMontage))
	{
		UAnimInstance* AnimInstance = MonsterMesh->GetAnimInstance();
		if (IsValid(AnimInstance) && PlayAnimMontage(RespawnMontage) > 0.f)
		{
			bIsRespawning = true;
			GetCharacterMovement()->StopMovementImmediately();

			FOnMontageEnded EndDelegate;
			EndDelegate.BindUObject(this, &ABaseMonster::OnRespawnMontageEnded);
			AnimInstance->Montage_SetEndDelegate(EndDelegate, RespawnMontage);
		}
	}

	UE_LOG(LogTemp, Log, TEXT("Monster initialized / Target: %s / Controller: %s"),
		targetPlayer ? TEXT("Valid") : TEXT("Null"),
		GetController() ? TEXT("Valid") : TEXT("Null"));
}

void ABaseMonster::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 사망 연출을 거치지 않고 제거되는 경우에도 공격 타이머를 정리한다.
	GetWorldTimerManager().ClearTimer(AttackTimerHandle);
	ResetAttack();

	if (UCapsuleComponent* Capsule = GetCapsuleComponent(); IsValid(Capsule))
	{
		for (AActor* IgnoredActor : Capsule->CopyArrayOfMoveIgnoreActors())
		{
			if (ABaseMonster* OtherMonster = Cast<ABaseMonster>(IgnoredActor); IsValid(OtherMonster))
			{
				if (UCapsuleComponent* OtherCapsule = OtherMonster->GetCapsuleComponent(); IsValid(OtherCapsule))
				{
					OtherCapsule->IgnoreActorWhenMoving(this, false);
				}
			}
		}
	}

	Super::EndPlay(EndPlayReason);
}

void ABaseMonster::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 생성 연출이 끝난 뒤부터 매 프레임 기존 추적과 공격 범위를 확인한다.
	if (bIsDead)
		return;

	if (IsValid(targetPlayer) && targetPlayer->IsDead())
	{
		StopForDeadTarget(targetPlayer);
		return;
	}

	bStoppedForDeadTarget = false;
	if (bIsRespawning)
		return;

	if (!IsValid(targetPlayer))
	{
		FindTarget();
		return;
	}

	if (bIsAttacking)
		return;

	if (!IsTargetInAttackRange())
	{
		MoveToTarget(DeltaTime);
	}
	else
	{
		Attack();
	}
}

void ABaseMonster::StopForDeadTarget(const ALostArkCharacter* DeadPlayer)
{
	if (bIsDead || bStoppedForDeadTarget || targetPlayer != DeadPlayer)
		return;

	bStoppedForDeadTarget = true;

	// 경로 추적과 남은 이동 입력을 함께 취소해 제자리에서 멈춘다.
	if (AAIController* MonsterController = Cast<AAIController>(GetController()); IsValid(MonsterController))
	{
		MonsterController->StopMovement();
	}
	GetCharacterMovement()->StopMovementImmediately();
	ConsumeMovementInputVector();

	// 공격 플래그가 먼저 초기화된 경우에도 재생 중인 공격 몽타주는 중단한다.
	GetWorldTimerManager().ClearTimer(AttackTimerHandle);
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
		IsValid(AnimInstance) && IsValid(AttackMontage) && AnimInstance->Montage_IsActive(AttackMontage))
	{
		AnimInstance->Montage_Stop(0.f, AttackMontage);
	}
	ResetAttack();
}

// ====================== Attack Process ==================== //

void ABaseMonster::Attack()
{
	if (bIsRespawning || bIsDead || !AttackMontage || !IsValid(targetPlayer) || targetPlayer->IsDead())
		return;

	if (bIsAttacking)
		return;

	bIsAttacking = true;

	// 공격이 시작되면 경로 추적의 이동 요청도 함께 중단한다.
	if (AAIController* MonsterController = Cast<AAIController>(GetController()); IsValid(MonsterController))
	{
		MonsterController->StopMovement();
	}
	GetCharacterMovement()->StopMovementImmediately();
	ConsumeMovementInputVector();

	if (IsValid(targetPlayer))
	{
		const FVector ToTarget = targetPlayer->GetActorLocation() - GetActorLocation();
		FRotator AttackRotation = FVector(ToTarget.X, ToTarget.Y, 0.0).Rotation();
		AttackRotation.Yaw += MonsterRotationYawOffset;
		SetActorRotation(AttackRotation);
	}

	const float MontageDuration = PlayAnimMontage(AttackMontage);

	if (MontageDuration > 0.f)
	{
		GetWorldTimerManager().SetTimer(
			AttackTimerHandle,
			this,
			&ABaseMonster::ResetAttack,
			MontageDuration,
			false
		);
	}
	else
	{
		ResetAttack();
	}
}

void ABaseMonster::AttackHit()
{
	// 사망 직후 같은 프레임에 실행되는 공격 노티파이도 무시한다.
	if (bIsRespawning || bIsDead || !IsValid(targetPlayer) || targetPlayer->IsDead())
		return;

	if (!IsTargetInAttackRange())
		return;

	float playerHP = targetPlayer->GetCurrentHP();
	playerHP -= attackPoint;
	targetPlayer->SetHP(playerHP);
}

void ABaseMonster::ResetAttack()
{
	//UE_LOG(LogTemp, Warning, TEXT("ResetAttack Called"));
	bIsAttacking = false;
}

// ==================== Death Process ==================== //

float ABaseMonster::TakeDamage(
	float DamageAmount,
	const FDamageEvent& DamageEvent,
	AController* EventInstigator,
	AActor* DamageCauser
)
{
	// 거부된 피해는 체력을 바꾸지 않고 0을 반환한다.
	if (!CanReceiveDamage(DamageAmount))
	{
		return 0.f;
	}

	// Z 스킬의 직접 피해로 처치하면 소모한 아이덴티티를 다시 충전하지 않는다.
	const bool bChargeIdentityOnDeath = DamageEvent.DamageTypeClass != UIdentitySkillDamageType::StaticClass();
	OnDamaged(DamageAmount, bChargeIdentityOnDeath);

	return DamageAmount;
}

void ABaseMonster::OnDamaged(
	float Damage,
	bool bChargeIdentityOnDeath)
{
	// 유효한 피해인지 확인한다.
	if (!CanReceiveDamage(Damage))
	{
		return;
	}

	currentHP -= Damage;

	// 몬스터 머리 위에 데미지 숫자를 표시한다.
	if (APlayerController* PlayerController =
		UGameplayStatics::GetPlayerController(this, 0))
	{
		if (ULocalPlayer* LocalPlayer =
			PlayerController->GetLocalPlayer())
		{
			if (UDamageNumberSubsystem* DamageSubsystem =
				LocalPlayer->GetSubsystem<UDamageNumberSubsystem>())
			{
				const FVector DamageLocation =
					GetActorLocation() + FVector(
						0.f,
						0.f,
						GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
						+ DamageNumberHeightOffset);

				DamageSubsystem->ShowDamageNumber(
					Damage,
					DamageLocation);
			}
		}
	}

	// 기존 사망 처리 유지.
	if (currentHP <= 0.0f)
	{
		currentHP = 0.0f;
		DieProcess(bChargeIdentityOnDeath);
	}
}

bool ABaseMonster::CanReceiveDamage(float Damage) const
{
	if (bIsDead || bIsRespawning || !FMath::IsFinite(Damage) || Damage <= 0.f)
	{
		return false;
	}

	const ALostArkCharacter* Player = IsValid(targetPlayer) ? targetPlayer
		: Cast<ALostArkCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	return !IsValid(Player) || !Player->IsDead();
}

void ABaseMonster::DieProcess(bool bChargeIdentityOnDeath)
{
	if (bIsDead)
	{
		return;
	}

	bIsDead = true;
	// 시체가 남아 있는 동안 공격 상태나 종료 타이머를 유지할 이유가 없다.
	GetWorldTimerManager().ClearTimer(AttackTimerHandle);
	ResetAttack();

	// 배치·웨이브 몬스터 모두 사망 확정 시 한 번만 아이덴티티를 충전한다.
	if (ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(
		UGameplayStatics::GetPlayerCharacter(this, 0)); bChargeIdentityOnDeath && IsValid(PlayerCharacter))
	{
		PlayerCharacter->ChargeIdentityFromMonster();
	}

	if (IsValid(WaveManager))
	{
		WaveManager->OnMonsterKilled();
	}

	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	if (AAIController* MonsterController = Cast<AAIController>(GetController()); IsValid(MonsterController))
	{
		MonsterController->StopMovement();
	}
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();

	USkeletalMeshComponent* MonsterMesh = GetMesh();
	UAnimInstance* AnimInstance = IsValid(MonsterMesh) ? MonsterMesh->GetAnimInstance() : nullptr;
	if (!IsValid(DeathMontage) || !IsValid(AnimInstance) || AnimInstance->Montage_Play(DeathMontage) <= 0.f)
	{
		// 재생을 시작하지 못하면 종료 콜백이 오지 않으므로 즉시 제거한다.
		Destroy();
		return;
	}

	FOnMontageEnded EndDelegate;
	EndDelegate.BindUObject(this, &ABaseMonster::OnDeathMontageEnded);
	AnimInstance->Montage_SetEndDelegate(EndDelegate, DeathMontage);
}

// ================= Movement Process ========================= //

ALostArkCharacter* ABaseMonster::FindTarget()
{
	targetPlayer =
		Cast<ALostArkCharacter>(
			UGameplayStatics::GetPlayerCharacter(this, 0)
		);

	if (targetPlayer == nullptr)
		return nullptr;

	return targetPlayer;
}

void ABaseMonster::MoveToTarget(float DeltaTime)
{
	if (bIsRespawning || bIsDead || !IsValid(targetPlayer))
		return;

	AAIController* MonsterController = Cast<AAIController>(GetController());
	if (!IsValid(MonsterController))
		return;

	// 이동하는 플레이어를 따라 활성 경로가 갱신되므로 경로가 없을 때만 새 요청을 보낸다.
	if (MonsterController->GetMoveStatus() == EPathFollowingStatus::Idle
		&& GetWorld()->GetTimeSeconds() >= NextChaseRequestTime)
	{
		NextChaseRequestTime = GetWorld()->GetTimeSeconds() + ChaseRequestInterval;
		MonsterController->MoveToActor(targetPlayer, 0.f, false, true, true);
	}

	// 기존 메시 방향 보정값을 유지하고 실제 이동 방향을 바라본다.
	const FVector Direction(GetVelocity().X, GetVelocity().Y, 0.0);
	if (!Direction.IsNearlyZero())
	{
		FRotator targetRotation = Direction.Rotation();
		targetRotation.Yaw += MonsterRotationYawOffset;
		SetActorRotation(targetRotation);
	}
}

bool ABaseMonster::IsTargetInAttackRange() const
{
	if (!targetPlayer)
		return false;

	float Distance = FVector::Dist(
		GetActorLocation(),
		targetPlayer->GetActorLocation()
	);

	return Distance <= attackRange;
}

void ABaseMonster::OnRespawnMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	bIsRespawning = false;
}

void ABaseMonster::OnDeathMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	// 정상 완료와 중단 모두 사망이 확정된 액터를 제거한다.
	Destroy();
}

// Called to bind functionality to input
//void ABaseMonster::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
//{
//	Super::SetupPlayerInputComponent(PlayerInputComponent);
//
//}
