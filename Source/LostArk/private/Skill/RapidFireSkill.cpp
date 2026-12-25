// Copyright Epic Games, Inc. All Rights Reserved.

#include "Skill/RapidFireSkill.h"
#include "Player/LostArkCharacter.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/BaseMonster.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Player/LostArkHUD.h"
#include "Player/LostArkPlayerController.h"
#include "TimerManager.h"

// ============================================================
// RapidFire
// ============================================================

// 시작 가능 여부와 실제 발사에 같은 회차 비용 기준을 적용한다.
static bool CanAffordRapidFireShot(const ALostArkCharacter& Character)
{
	const float Cost = Character.RapidFireMPCost;
	return FMath::IsFinite(Cost) && Cost >= 0.f && Character.GetCurrentMP() >= Cost;
}

// 이동 상태와 첫 발에 필요한 MP를 잠금 전에 확인한다.
bool URapidFireSkill::CanExecute() const
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return false; }

	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	if (!Super::CanExecute() || bRapidFireActive || !Character->CanStartChannel() ||
		!IsValid(Movement) || !Movement->IsMovingOnGround() || !IsValid(Character->GetController()) ||
		!CanAffordRapidFireShot(*Character) ||
		!FMath::IsFinite(Character->RapidFireInterval) || Character->RapidFireInterval <= 0.f ||
		!FMath::IsFinite(Character->RapidFireMaxDuration) || Character->RapidFireMaxDuration <= 0.f)
	{
		return false;
	}
	return true;
}

// 방향을 고정하고 즉시 발사와 반복 발사를 같은 경로로 처리한다.
bool URapidFireSkill::Execute(const FVector&)
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return false; }

	if (!CanExecute()) { return false; }
	FTimerManager& Timers = Character->GetWorldTimerManager();

	// BombGun과 같은 지점을 한 번만 조준한다. 커서가 지면을 벗어나면 기존 전방을 유지한다.
	const FVector Forward = Character->GetActorForwardVector().GetSafeNormal2D();
	RapidFireDirection = Forward;
	const ALostArkPlayerController* Player = Cast<ALostArkPlayerController>(Character->GetController());
	FHitResult Aim;
	if (IsValid(Player) && Player->GetBombHitUnderCursor(Aim) && Aim.bBlockingHit)
	{
		const FVector CursorDirection = (Aim.ImpactPoint - Character->GetActorLocation()).GetSafeNormal2D();
		if (!CursorDirection.IsNearlyZero()) { RapidFireDirection = CursorDirection; }
	}
#if UE_BUILD_DEVELOPMENT
	if (Character->bShowRapidFireDebug)
	{
		UE_LOG(LogTemp, Log, TEXT("RapidFire 시작 전방=%s 커서충돌=%d 고정방향=%s 간격=%.3f"),
			*Forward.ToString(), Aim.bBlockingHit, *RapidFireDirection.ToString(), Character->RapidFireInterval);
	}
#endif
	if (RapidFireDirection.IsNearlyZero() || RapidFireDirection.ContainsNaN())
	{
#if UE_BUILD_DEVELOPMENT
		if (Character->bShowRapidFireDebug)
		{
			UE_LOG(LogTemp, Warning, TEXT("RapidFire 시작 거절: 수평 조준 방향이 유효하지 않습니다."));
		}
#endif
		return false;
	}
	Character->SetActorRotation(RapidFireDirection.Rotation());

	bRapidFireActive = true;
	Character->BeginChannelLock();

	// 첫 발은 즉시 실행하고 이후 발사와 최대 시간 종료는 별도 타이머에 맡긴다.
	RapidFireStartTime = GetWorld()->GetTimeSeconds();
	RapidFireCycleCount = 0;
	Timers.SetTimer(RapidFireDurationTimer, this, &URapidFireSkill::Cancel, Character->RapidFireMaxDuration, false);
	Timers.SetTimer(RapidFireShotTimer, this, &URapidFireSkill::ExecuteRapidFire, Character->RapidFireInterval, true);
#if UE_BUILD_DEVELOPMENT
	if (Character->bShowRapidFireDebug)
	{
		UE_LOG(LogTemp, Log, TEXT("RapidFire 활성화 반복타이머=%d 간격=%.3f 최대시간=%.3f"),
			Timers.IsTimerActive(RapidFireShotTimer), Character->RapidFireInterval, Character->RapidFireMaxDuration);
	}
#endif
	StartRapidFireEffect();
	ExecuteRapidFire();
	return true;
}

// 예광탄은 피해 주기와 독립적으로 방출한다. 월드에 생성해 소유자 소멸 후에도 잔여 입자를 유지한다.
void URapidFireSkill::StartRapidFireEffect()
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }

	if (!bRapidFireActive || IsValid(Character->GetActiveRapidFireEffect()) ||
		!FMath::IsFinite(Character->RapidFireAttackRange) || Character->RapidFireAttackRange <= 0.f || !FMath::IsFinite(Character->RapidFireConeAngle))
	{
		return;
	}
	if (!IsValid(Character->RapidFireNiagaraSystem))
	{
#if UE_BUILD_DEVELOPMENT
		if (Character->bShowRapidFireDebug)
		{
			UE_LOG(LogTemp, Log, TEXT("RapidFire 연사 효과 미지정: 캐릭터의 연사 효과 (Niagara) 설정을 확인하세요."));
		}
#endif
		return;
	}

	// 탄속은 나이아가라 에디터의 값을 그대로 사용하고 판정 범위는 캐릭터 설정을 따른다.
	const FNiagaraVariableBase SpeedParameter(FNiagaraTypeDefinition::GetFloatDef(), TEXT("User.BulletSpeed"));
	const float Speed = Character->RapidFireNiagaraSystem->GetExposedParameters().GetParameterValueOrDefault<float>(SpeedParameter, 0.f);
	if (!FMath::IsFinite(Speed) || Speed <= 0.f) { return; }

	// 캐릭터 전방으로 설정된 거리만큼 이펙트 생성 위치를 이동한다.
	const FVector SpawnLocation = Character->GetActorLocation() + RapidFireDirection * Character->GetRapidFireEffectForwardOffset();

	UNiagaraComponent* Effect = UNiagaraFunctionLibrary::SpawnSystemAtLocation(Character, Character->RapidFireNiagaraSystem.Get(),
		SpawnLocation, RapidFireDirection.Rotation(), FVector::OneVector, true, false, ENCPoolMethod::None, false);
	if (!IsValid(Effect)) { return; }

	Character->SetActiveRapidFireEffect(Effect);
	Effect->SetVariableFloat(TEXT("User.FireRange"), Character->RapidFireAttackRange);
	Effect->SetVariableFloat(TEXT("User.ConeAngle"), FMath::Clamp(Character->RapidFireConeAngle, 0.f, 360.f));
	Effect->SetVariableFloat(TEXT("User.BulletSpeed"), Speed);
	Effect->Activate(true);
}

// 지연된 프레임에 여러 회차가 호출되어도 종료 시각보다 앞서 예정된 발만 처리한다.
void URapidFireSkill::ExecuteRapidFire()
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }

	if (!bRapidFireActive) { return; }
	const FTimerManager& Timers = Character->GetWorldTimerManager();
	const float Interval = Timers.GetTimerRate(RapidFireShotTimer);
	const float Duration = Timers.GetTimerRate(RapidFireDurationTimer);
	const float ScheduledTime = RapidFireCycleCount * Interval;
	if (Character->IsDead() || !IsValid(Character->GetController()) || Interval <= 0.f || ScheduledTime >= Duration)
	{
		Cancel();
		return;
	}

	// 첫 발을 포함해 유효한 회차마다 한 번만 차감하고 부족하면 즉시 쿨다운에 진입한다.
	if (!CanAffordRapidFireShot(*Character))
	{
		Cancel();
		return;
	}
	Character->SetMP(Character->GetCurrentMP() - Character->RapidFireMPCost);
	if (!bRapidFireActive) { return; }

	++RapidFireCycleCount;
	RapidFireShotTime = GetWorld()->GetTimeSeconds();
#if UE_BUILD_DEVELOPMENT
	if (Character->bShowRapidFireDebug)
	{
		UE_LOG(LogTemp, Log, TEXT("RapidFire 회차=%d 경과=%.3f초 예정=%.3f초"),
			RapidFireCycleCount, RapidFireShotTime - RapidFireStartTime, ScheduledTime);
	}
#endif
	// 연속 효과는 시작 시 이미 활성화했으므로 회차마다 발사 자세와 피해만 처리한다.
	StopRapidFireMontage();
	if (!bRapidFireActive) { return; }
	UAnimMontage* Montage = IsValid(Character->RapidFireAttackMontage) ? Character->RapidFireAttackMontage.Get() : Character->BombMontage;
	UAnimInstance* Anim = IsValid(Character->GetMesh()) ? Character->GetMesh()->GetAnimInstance() : nullptr;
	// BombGun의 AttackBomb 알림과 루트 이동을 재생하지 않는다. 원본 애셋은 수정하지 않는다.
	if (IsValid(Anim) && IsValid(Montage) && IsValid(Character->GetMesh()->GetSkeletalMeshAsset()) &&
		Montage->GetSkeleton() == Character->GetMesh()->GetSkeletalMeshAsset()->GetSkeleton() &&
		Montage->Notifies.IsEmpty() && !Montage->HasRootMotion() &&
		Anim->Montage_Play(Montage, 1.f, EMontagePlayReturnType::MontageLength, 0.f, false) > 0.f)
	{
		if (FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(Montage))
		{
			ActiveRapidFireMontage = Montage;
			RapidFireMontageId = Instance->GetInstanceID();
		}
	}

	if (bRapidFireActive)
	{
		ApplyRapidFireDamage();
	}
}

// 실제 반동 이동 없이 기존 시퀀스 평가기에 마지막 발사 이후 경과 시간을 전달한다.
float URapidFireSkill::GetRapidFirePoseTime() const
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return -1.f; }

	if (!bRapidFireActive || RapidFireMontageId != INDEX_NONE || !IsValid(Character->BombRecoilAnimation))
	{
		return -1.f;
	}
	const float Elapsed = static_cast<float>(GetWorld()->GetTimeSeconds() - RapidFireShotTime);
	return Elapsed < Character->BombRecoilAnimation->GetPlayLength() ? Elapsed : -1.f;
}

// 월드의 몬스터를 한 번씩 순회해 여러 충돌 컴포넌트에 의한 중복 피해를 방지한다.
void URapidFireSkill::ApplyRapidFireDamage()
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }

	const bool bDamageValid = FMath::IsFinite(Character->RapidFireDamage) && Character->RapidFireDamage > 0.f;
	const bool bRangeValid = FMath::IsFinite(Character->RapidFireAttackRange) && Character->RapidFireAttackRange > 0.f;
	const bool bAngleValid = FMath::IsFinite(Character->RapidFireConeAngle);
	const bool bDirectionValid = !RapidFireDirection.ContainsNaN() && !RapidFireDirection.IsNearlyZero();
#if UE_BUILD_DEVELOPMENT
	if (Character->bShowRapidFireDebug)
	{
		UE_LOG(LogTemp, Log, TEXT("RapidFire 피해=%.2f 사거리=%.2f 전체각=%.2f 방향=%s"),
			Character->RapidFireDamage, Character->RapidFireAttackRange, Character->RapidFireConeAngle, *RapidFireDirection.ToString());
		if (!bDamageValid || !bRangeValid || !bAngleValid || !bDirectionValid)
		{
			UE_LOG(LogTemp, Warning, TEXT("RapidFire 판정 중단: 피해 양수=%d 사거리 양수=%d 각도 유한=%d 방향 유효=%d 유효=0 피해적용=0"),
				bDamageValid, bRangeValid, bAngleValid, bDirectionValid);
		}
	}
#endif
	if (!bDamageValid || !bRangeValid || !bAngleValid || !bDirectionValid) { return; }

	const FVector Origin = Character->GetActorLocation();
	const double RangeSquared = FMath::Square(static_cast<double>(Character->RapidFireAttackRange));
	const double HalfAngle = FMath::Clamp(Character->RapidFireConeAngle, 0.f, 360.f) * 0.5;
	const double MinDot = FMath::Cos(FMath::DegreesToRadians(HalfAngle));
#if UE_BUILD_DEVELOPMENT
	int32 ValidTargets = 0;
	int32 DamagedTargets = 0;
	const float Lifetime = FMath::Min(Character->RapidFireInterval, 0.5f);
	if (Character->bShowRapidFireDebug)
	{
		// 실제 수평 판정과 같은 반지름의 원호와 두 경계선을 그린다.
		FVector Previous = Origin;
		for (int32 Index = 0; Index <= 64; ++Index)
		{
			const double Yaw = HalfAngle * (Index / 32.0 - 1.0);
			const FVector Point = Origin + RapidFireDirection.RotateAngleAxis(Yaw, FVector::UpVector) * Character->RapidFireAttackRange;
			DrawDebugLine(GetWorld(), Previous, Point, FColor::Yellow, false, Lifetime, 0, 2.f);
			Previous = Point;
		}
		DrawDebugLine(GetWorld(), Previous, Origin, FColor::Yellow, false, Lifetime, 0, 2.f);
		DrawDebugDirectionalArrow(GetWorld(), Origin, Origin + RapidFireDirection * Character->RapidFireAttackRange,
			40.f, FColor::Cyan, false, Lifetime, 0, 3.f);
	}
#endif
	// 매 회차 액터 단위로 한 번씩 순회하므로 여러 충돌 컴포넌트가 있어도 중복 적중하지 않는다.
	for (TActorIterator<ABaseMonster> Monster(GetWorld()); Monster && bRapidFireActive; ++Monster)
	{
		ABaseMonster* Target = *Monster;
		if (!IsValid(Target) || Target->IsActorBeingDestroyed() || Target->bIsDead) { continue; }
		const FVector Position = Target->GetActorLocation();
		const FVector Offset = Position - Origin;
		const double DistanceSquared = Offset.SizeSquared2D();
		const double Dot = FVector::DotProduct(RapidFireDirection, Offset.GetSafeNormal2D());
		const bool bInside = DistanceSquared <= RangeSquared &&
			(DistanceSquared <= UE_SMALL_NUMBER || Dot >= MinDot - UE_DOUBLE_SMALL_NUMBER);
#if UE_BUILD_DEVELOPMENT
		if (Character->bShowRapidFireDebug)
		{
			DrawDebugSphere(GetWorld(), Position, 28.f, 12, bInside ? FColor::Green : FColor::Red, false, Lifetime, 0, 2.f);
			if (!bInside)
			{
				UE_LOG(LogTemp, Log, TEXT("RapidFire 제외 %s 사유=%s 거리=%.1f 내적=%.4f 기준=%.4f"),
					*GetNameSafe(Target), DistanceSquared > RangeSquared ? TEXT("사거리") : TEXT("각도"),
					Offset.Size2D(), Dot, MinDot);
			}
		}
#endif
		if (!bInside) { continue; }

		// 생성 보호와 사망 처리는 몬스터의 TakeDamage에 맡기고 반환값으로 실제 적용을 구분한다.
		const float Applied = UGameplayStatics::ApplyDamage(Target, Character->RapidFireDamage, Character->GetController(), Character, UDamageType::StaticClass());
#if UE_BUILD_DEVELOPMENT
		if (Character->bShowRapidFireDebug)
		{
			++ValidTargets;
			UE_LOG(LogTemp, Log, TEXT("RapidFire 회차=%d 대상=%s 요청피해=%.2f 적용피해=%.2f"),
				RapidFireCycleCount, *GetNameSafe(Target), Character->RapidFireDamage, Applied);
			if (Applied > 0.f) { ++DamagedTargets; }
			else
			{
				const TCHAR* Reason = !IsValid(Target) ? TEXT("대상 소멸") :
					Target->IsRespawningForDebug() ? TEXT("생성 보호") :
					Target->bIsDead ? TEXT("몬스터 사망") :
					IsValid(Target->targetPlayer) && Target->targetPlayer->IsDead() ? TEXT("추적 플레이어 사망") :
					TEXT("TakeDamage 반환값 0, 대체 플레이어 상태와 피해 재정의 확인");
				UE_LOG(LogTemp, Log, TEXT("RapidFire 회차=%d 피해 거절 %s 사유=%s"),
					RapidFireCycleCount, *GetNameSafe(Target), Reason);
			}
		}
#else
		(void)Applied;
#endif
	}
#if UE_BUILD_DEVELOPMENT
	if (Character->bShowRapidFireDebug)
	{
		UE_LOG(LogTemp, Log, TEXT("RapidFire 회차=%d 범위 내 유효 대상=%d 피해 적용=%d"),
			RapidFireCycleCount, ValidTargets, DamagedTargets);
	}
#endif
}

// 다른 스킬이 같은 몽타주를 재생한 경우에는 중단하지 않는다.
void URapidFireSkill::StopRapidFireMontage()
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }

	UAnimInstance* Anim = IsValid(Character->GetMesh()) ? Character->GetMesh()->GetAnimInstance() : nullptr;
	if (IsValid(Anim) && ActiveRapidFireMontage.IsValid())
	{
		FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(ActiveRapidFireMontage.Get());
		if (Instance && Instance->GetInstanceID() == RapidFireMontageId)
		{
			Anim->Montage_Stop(0.f, ActiveRapidFireMontage.Get());
		}
	}
	ActiveRapidFireMontage.Reset();
	RapidFireMontageId = INDEX_NONE;
}

// 해제와 강제 종료가 겹쳐도 잠금 복원과 쿨다운은 최초 한 번만 수행한다.
void URapidFireSkill::Cancel()
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }

	if (!bRapidFireActive) { return; }
	bRapidFireActive = false;
	// 재진입 시 같은 효과를 다시 종료하지 않도록 참조를 먼저 해제한다.
	UNiagaraComponent* Effect = Character->GetActiveRapidFireEffect();
	Character->SetActiveRapidFireEffect(nullptr);
	if (IsValid(Effect))
	{
		Effect->Deactivate();
	}
	FTimerManager& Timers = Character->GetWorldTimerManager();
	Timers.ClearTimer(RapidFireShotTimer);
	Timers.ClearTimer(RapidFireDurationTimer);
#if UE_BUILD_DEVELOPMENT
	if (Character->bShowRapidFireDebug)
	{
		UE_LOG(LogTemp, Log, TEXT("RapidFire 종료 총회차=%d 경과=%.3f초 반복타이머 해제=%d 사망=%d"),
			RapidFireCycleCount, GetWorld()->GetTimeSeconds() - RapidFireStartTime,
			!Timers.TimerExists(RapidFireShotTimer), Character->IsDead());
	}
#endif
	if (FMath::IsFinite(Character->RapidFireCooldown) && Character->RapidFireCooldown > 0.f)
	{
		// 실제 종료된 연사만 기존 쿨다운 타이머와 3번 슬롯 표시를 함께 시작한다.
		Timers.SetTimer(RapidFireCooldownTimer, this, &URapidFireSkill::ResetRapidFireCooldown,
			Character->RapidFireCooldown, false);
		if (IsValid(Character->LostArkHUD))
		{
			Character->LostArkHUD->UpdateRapidFireCooldown(GetCooldownPercent());
		}
	}
	StopRapidFireMontage();
	Character->EndChannelLock();
}

// 시작 당시 타이머 길이를 사용해 진행 중 설정 변경이나 HUD 재부착에도 비율을 유지한다.
float URapidFireSkill::GetCooldownPercent() const
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return 0.f; }

	const FTimerManager& Timers = Character->GetWorldTimerManager();
	const float Duration = Timers.GetTimerRate(RapidFireCooldownTimer);
	return Duration > 0.f
		? FMath::Clamp(Timers.GetTimerRemaining(RapidFireCooldownTimer) / Duration, 0.f, 1.f)
		: 0.f;
}

// 타이머 만료 뒤에는 Tick 갱신이 중단되므로 마지막 음영을 명시적으로 지운다.
void URapidFireSkill::ResetRapidFireCooldown()
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }

	if (IsValid(Character->LostArkHUD))
	{
		Character->LostArkHUD->UpdateRapidFireCooldown(0.f);
	}
}

bool URapidFireSkill::IsOnCooldown() const
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return false; }

	return Character->GetWorldTimerManager().IsTimerActive(RapidFireCooldownTimer);
}

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
// 공격과 무관한 대기 타이머만 지우고 정상 만료와 같은 HUD 처리를 수행한다.
void URapidFireSkill::ResetCooldownForTesting()
{
	ALostArkCharacter* Character = Cast<ALostArkCharacter>(GetOwnerActor());
	if (!Character || !GetWorld()) { return; }

	FTimerManager& Timers = Character->GetWorldTimerManager();
	if (Timers.TimerExists(RapidFireCooldownTimer))
	{
		Timers.ClearTimer(RapidFireCooldownTimer);
		ResetRapidFireCooldown();
	}
}
#endif

void URapidFireSkill::Cleanup()
{
	Cancel();
	Super::Cleanup();
}
