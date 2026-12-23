// Copyright Epic Games, Inc. All Rights Reserved.

#include "Player/LostArkCharacter.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "../Combat/RapidFireConeModule.h"
#include "Combat/CombatComponent.h"
#include "Combat/BombExplosionCloud.h"
#include "TimerManager.h"
#include "NavigationSystem.h"
#include "GameFramework/DamageType.h"
#include "Player/LostArkPlayerController.h"

#include "UObject/ConstructorHelpers.h"

#include "Camera/CameraComponent.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/ProgressBar.h"

#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"

#include "Player/LostArkHUD.h"
#include "Player/IdentityGaugeSubsystem.h"
#include "Blueprint/GameViewportSubsystem.h"
#include "Engine/GameInstance.h"
#include "Level/WaveManager.h"
#include "Monster/BaseMonster.h"
#include "EngineUtils.h"

#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

#include "Kismet/GameplayStatics.h"

#include "Engine/World.h"
#include "DrawDebugHelpers.h"

namespace
{
	// 피해 중심 위에 구름을 지연 생성하고, BeginPlay 전에 이번 폭발의 연출값을 적용한다.
	ABombExplosionCloud* SpawnExplosionCloud(UWorld& World, ALostArkCharacter& Owner,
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

ALostArkCharacter::ALostArkCharacter()
{
	CombatComponent = CreateDefaultSubobject<UCombatComponent>(TEXT("CombatComponent"));

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	ConstructorHelpers::FObjectFinder<USkeletalMesh>
		TempMesh(
			TEXT("SkeletalMesh'/Game/Characters/Mannequin_UE4/Meshes/SK_Mannequin.SK_Mannequin'")
		);

	if (TempMesh.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(TempMesh.Object);

		GetMesh()->SetRelativeLocationAndRotation(
			FVector(0.f, 0.f, -90.f),
			FRotator(0.f, -90.f, 0.f)
		);
	}

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 640.f, 0.f);
	GetCharacterMovement()->bConstrainToPlane = true;
	GetCharacterMovement()->bSnapToPlaneAtStart = true;

	// 장식용 총은 오른손 애니메이션을 따라가며 자체 충돌과 내비게이션 판정에는 참여하지 않는다.
	GunProp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GunProp"));
	GunProp->SetupAttachment(GetMesh(), TEXT("hand_r"));
	GunProp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GunProp->SetGenerateOverlapEvents(false);
	GunProp->SetCanEverAffectNavigation(false);
	GunProp->SetRelativeScale3D(FVector(0.55f));

	// 수류탄은 이동하는 캐릭터와 독립적인 월드 좌표에서 비행한다.
	GrenadeProp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GrenadeProp"));
	GrenadeProp->SetupAttachment(GetRootComponent());
	GrenadeProp->SetAbsolute(true, true, true);
	GrenadeProp->SetHiddenInGame(true);
	GrenadeProp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GrenadeProp->SetGenerateOverlapEvents(false);
	GrenadeProp->SetCanEverAffectNavigation(false);

	// Camera Boom
	CameraBoom =
		CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));

	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetUsingAbsoluteRotation(true);
	CameraBoom->TargetArmLength = 1000.f;
	CameraBoom->SetRelativeRotation(FRotator(-60.f, 0.f, 0.f));
	CameraBoom->bDoCollisionTest = false;

	// Camera
	TopDownCameraComponent =
		CreateDefaultSubobject<UCameraComponent>(TEXT("TopDownCamera"));

	TopDownCameraComponent->SetupAttachment(
		CameraBoom,
		USpringArmComponent::SocketName
	);

	TopDownCameraComponent->bUsePawnControlRotation = false;

	// Minimap
	MinimapCapture =
		CreateDefaultSubobject<USceneCaptureComponent2D>(
			TEXT("MinimapCapture")
		);

	MinimapCapture->SetupAttachment(RootComponent);

	MinimapCapture->SetRelativeLocation(
		FVector(0.f, 0.f, 1500.f)
	);

	MinimapCapture->SetRelativeRotation(
		FRotator(-90.f, 0.f, 0.f)
	);

	MinimapCapture->ProjectionType =
		ECameraProjectionMode::Orthographic;

	MinimapCapture->OrthoWidth = 500.f;
	MinimapCapture->ShowFlags.SetFog(false);

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}


void ALostArkCharacter::BeginPlay()
{
	// 블루프린트와 인스턴스에서 설정한 최대치로 시작 자원을 초기화한다.
	currentHP = maxHP;
	currentMP = maxMP;

	// 새 레벨의 HUD가 생성되기 전에 이전 레벨의 충전량을 복원한다.
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (const UIdentityGaugeSubsystem* Gauge = GameInstance->GetSubsystem<UIdentityGaugeSubsystem>())
		{
			CurrentIdentityGauge = Gauge->GetChargeRatio() * GetEffectiveMaxIdentityGauge();
		}
	}

	Super::BeginPlay();

	// 시작 위치가 바닥보다 높아도 중력을 끄기 전에 실제 캡슐 충돌로 접지를 확인한다.
	if (IsValid(StartupAnimation) && IsValid(GetMesh()->GetAnimInstance()))
	{
		UCharacterMovementComponent* Movement = GetCharacterMovement();
		UCapsuleComponent* Capsule = GetCapsuleComponent();
		if (IsValid(Movement) && IsValid(Capsule))
		{
			FFindFloorResult Floor;
			const float SearchDistance = Capsule->GetScaledCapsuleHalfHeight() * 2.f + Movement->MaxStepHeight;
			Movement->ComputeFloorDist(GetActorLocation(), SearchDistance, SearchDistance,
				Floor, Capsule->GetScaledCapsuleRadius());
			if (Floor.IsWalkableFloor() && Floor.GetDistanceToFloor() >= 0.f)
			{
				// X/Y와 PlayerStart는 유지하고 기존 CharacterMovement의 바닥 여유 간격으로 맞춘다.
				const float FloorGap = (UCharacterMovementComponent::MIN_FLOOR_DIST +
					UCharacterMovementComponent::MAX_FLOOR_DIST) * 0.5f;
				FHitResult GroundHit;
				SetActorLocation(GetActorLocation() - FVector(0.f, 0.f,
					FMath::Max(0.f, Floor.GetDistanceToFloor() - FloorGap)), true, &GroundHit);
				// 이동 경로에 다른 충돌이 있으면 공중에서 고정하지 않고 중력으로 정착시킨다.
				Movement->ComputeFloorDist(GetActorLocation(), SearchDistance, SearchDistance,
					Floor, Capsule->GetScaledCapsuleRadius());
			}
			if (Floor.IsWalkableFloor() && Floor.GetDistanceToFloor() <= UCharacterMovementComponent::MAX_FLOOR_DIST)
			{
				LockMovement(StartupAnimation->GetPlayLength());
			}
			else
			{
				// 바닥이 없는 시작점에서는 입력만 잠그고 중력·낙하 처리를 유지한다.
				bMovementLocked = true;
				if (IsValid(GetController())) { GetController()->StopMovement(); }
				GetWorldTimerManager().SetTimer(MovementLockTimerHandle, this,
					&ALostArkCharacter::EnableMovement, StartupAnimation->GetPlayLength(), false);
			}
		}
	}

	InitializeHUD();

	PlayerController =
		Cast<ALostArkPlayerController>(GetController());

	if (!PlayerController)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("The possessed controller is missing or is not a LostArkPlayerController.")
		);

		return;
	}

	IMC = PlayerController->GetIMC();

	if (!IMC)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("The LostArk player controller has no input mapping context.")
		);

		return;
	}

}

void ALostArkCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();
	if (IsValid(LostArkHUD) && LostArkHUD->GetOwningPlayer() != GetController())
	{
		RemoveHUD();
	}
	if (HasActorBegunPlay())
	{
		InitializeHUD();
	}
}

void ALostArkCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	if (HasActorBegunPlay())
	{
		InitializeHUD();
	}
}

void ALostArkCharacter::InitializeHUD()
{
	APlayerController* OwningController = Cast<APlayerController>(GetController());
	if (!IsValid(OwningController) || !OwningController->GetLocalPlayer()
		|| OwningController->GetWorld() != GetWorld())
	{
		return;
	}

	if (IsValid(LostArkHUD))
	{
		if (LostArkHUD->GetOwningPlayer() == OwningController && LostArkHUD->GetWorld() == GetWorld())
		{
			// 분리된 위젯은 명시적으로 재부착될 때까지 닫힌 상태를 유지한다.
			return;
		}
		RemoveHUD();
	}

	if (!LostArkHUDClass)
	{
		return;
	}

	UGameViewportSubsystem* Viewport = UGameViewportSubsystem::Get();
	if (!IsValid(Viewport))
	{
		return;
	}

	LostArkHUD = CreateWidget<ULostArkHUD>(OwningController, LostArkHUDClass);
	if (!IsValid(LostArkHUD))
	{
		return;
	}

	LostArkHUD->OwningHUDPawn = this;
	Viewport->OnWidgetAdded.AddUObject(this, &ALostArkCharacter::OnHUDAddedToViewport);
	Viewport->OnWidgetRemoved.AddUObject(this, &ALostArkCharacter::OnHUDRemovedFromViewport);
	LostArkHUD->AddToViewport();
}

void ALostArkCharacter::OnHUDAddedToViewport(UWidget* Widget, ULocalPlayer* LocalPlayer)
{
	ULostArkHUD* HUD = LostArkHUD;
	if (Widget != HUD || !IsValid(HUD) || !HUD->CanApplyPresentation()
		|| (LocalPlayer && LocalPlayer != HUD->GetOwningLocalPlayer()))
	{
		return;
	}

	// 최초 부착과 명시적인 재부착 모두 현재 게임플레이 값으로 표시를 동기화한다.
	UpdateVitalsHUD();
	HUD->UpdateIdentityGauge(CurrentIdentityGauge / GetEffectiveMaxIdentityGauge(),
		IsIdentityGaugeFull(), true);
	HUD->UpdateBombCooldown(GetBombCooldownPercent());
	HUD->UpdateGrenadeCooldown(GetGrenadeCooldownPercent());
	HUD->UpdateRapidFireCooldown(GetRapidFireCooldownPercent());

	HUD->BindWaveProgress(Cast<AWaveManager>(
		UGameplayStatics::GetActorOfClass(this, AWaveManager::StaticClass())));
}

void ALostArkCharacter::OnHUDRemovedFromViewport(UWidget* Widget)
{
	if (Widget == LostArkHUD && IsValid(LostArkHUD))
	{
		// Slate 리소스가 남아 있어도 뷰포트 분리 즉시 표시 전용 작업을 중단한다.
		LostArkHUD->UnbindWaveProgress();
		LostArkHUD->StopIdentityPulse();
	}
}

void ALostArkCharacter::RemoveHUD()
{
	if (UGameViewportSubsystem* Viewport = UGameViewportSubsystem::Get(); IsValid(Viewport))
	{
		Viewport->OnWidgetAdded.RemoveAll(this);
		Viewport->OnWidgetRemoved.RemoveAll(this);
	}

	ULostArkHUD* HUD = LostArkHUD;
	LostArkHUD = nullptr;
	if (IsValid(HUD))
	{
		HUD->OwningHUDPawn.Reset();
		HUD->UnbindWaveProgress();
		HUD->StopIdentityPulse();
		HUD->RemoveFromParent();
	}
}

float ALostArkCharacter::GetBombCooldownPercent()
{
	return !bCanBomb && FMath::IsFinite(BombCoolTime) && BombCoolTime > 0.f
		? FMath::Clamp(GetWorldTimerManager().GetTimerRemaining(BombCoolTimeTimerHandle) / BombCoolTime, 0.f, 1.f)
		: 0.f;
}

float ALostArkCharacter::GetGrenadeCooldownPercent()
{
	return ActiveGrenadeCooldown > 0.f
		? FMath::Clamp(GetWorldTimerManager().GetTimerRemaining(GrenadeCooldownTimer) / ActiveGrenadeCooldown, 0.f, 1.f)
		: 0.f;
}


void ALostArkCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 피격된 동안에만 기존 Tick으로 메시의 흔들림과 감쇠를 부드럽게 갱신한다.
	if (DamageShakeRemaining > 0.f || DamageShakeOffset != 0.0)
	{
		UpdateDamageShake(DeltaSeconds);
	}
	
	// 살아 있는 동안 프레임 경과 시간에 비례해 부족한 HP와 MP를 회복한다.
	if (currentHP > 0.f)
	{
		if (currentHP < maxHP && regenerateHP > 0.f)
		{
			SetHP(FMath::Min(currentHP + regenerateHP * DeltaSeconds, maxHP));
		}

		if (currentMP < maxMP && regenerateMP > 0.f)
		{
			SetMP(currentMP + regenerateMP * DeltaSeconds);
		}
	}
	
	// 투척 중에만 손의 애니메이션 위치나 비행 궤적을 프레임마다 반영한다.
	UpdateGrenadeFlight(DeltaSeconds);

	// 반동 중에만 기존 Tick에서 캡슐 경로·바닥을 검사하고 작은 점프 자세를 갱신한다.
	if (bBombRecoiling && DeltaSeconds > 0.f) { UpdateBombRecoil(DeltaSeconds); }

	// 부드러운 슬라이딩과 매 프레임 캡슐 충돌 검사를 위해 기존 Tick을 사용한다.
	if (bSliding && DeltaSeconds > 0.f)
	{
		const float StepTime = FMath::Min(DeltaSeconds, SlideRemainingTime);
		const float StepDistance = FMath::Min(SlideSpeed * StepTime, SlideRemainingDistance);
		// NavMesh 경계는 물리 충돌이 없어도 멈추고, 벽·액터는 기존 캡슐 Sweep으로 막는다.
		FVector NavEnd = SlideNavLocation + SlideDirection * StepDistance;
		FVector NavHit = SlideNavLocation;
		const bool bNavBlocked = UNavigationSystemV1::NavigationRaycast(
			this, SlideNavLocation, NavEnd, NavHit, nullptr, GetController());
		const float SafeStepDistance = bNavBlocked
			? FMath::Clamp(FVector::Dist2D(SlideNavLocation, NavHit) - 2.f, 0.f, StepDistance)
			: StepDistance;

		const UCharacterMovementComponent* Movement = GetCharacterMovement();
		// 먼저 XY로 스윕하고, 보행 가능한 경사에 닿았을 때만 남은 XY 이동에 오르막 높이를 더한다.
		const FVector Before = GetActorLocation();
		FHitResult Hit;
		AddActorWorldOffset(SlideDirection * SafeStepDistance, true, &Hit);
		if (IsValid(Movement) && Hit.IsValidBlockingHit() && Movement->IsWalkable(Hit))
		{
			const float DistanceMoved = FVector::Dist2D(Before, GetActorLocation());
			const FVector RemainingXY = SlideDirection * FMath::Max(0.f, SafeStepDistance - DistanceMoved);
			const FVector FloorNormal = Hit.ImpactNormal;
			const float Rise = -FVector::DotProduct(FloorNormal, RemainingXY) / FloorNormal.Z;
			if (Rise > 0.f)
			{
				AddActorWorldOffset(RemainingXY + FVector(0.f, 0.f, Rise), true, &Hit);
			}
		}

		// 실제로 도달한 XY 위치에서 보행 가능 바닥을 찾아 캡슐의 Z만 보정한다.
		const FVector AfterHorizontalMove = GetActorLocation();
		const float DistanceMoved = FVector::Dist2D(Before, AfterHorizontalMove);
		const UCapsuleComponent* Capsule = GetCapsuleComponent();
		if (DistanceMoved > 0.f && IsValid(Movement) && IsValid(Capsule))
		{
			const float StepHeight = Movement->MaxStepHeight;
			const float MinFloorGap = UCharacterMovementComponent::MIN_FLOOR_DIST;
			const float MaxFloorGap = UCharacterMovementComponent::MAX_FLOOR_DIST;
			const float FloorGap = (MinFloorGap + MaxFloorGap) * 0.5f;
			const float SearchDistance = 2.f * StepHeight + MaxFloorGap;
			// 오르막에서도 캡슐이 바닥에 파묻힌 위치에서 검사를 시작하지 않도록 위에서 탐색한다.
			const FVector ProbeLocation = AfterHorizontalMove + FVector(0.f, 0.f, StepHeight);
			FFindFloorResult Floor;
			Movement->ComputeFloorDist(ProbeLocation, SearchDistance, SearchDistance,
				Floor, Capsule->GetScaledCapsuleRadius());
			if (Floor.IsWalkableFloor() && Floor.GetDistanceToFloor() >= 0.f)
			{
				const float ProjectedGap = Floor.GetDistanceToFloor() - StepHeight;
				const float HeightAdjustment = FloorGap - ProjectedGap;
				if ((ProjectedGap < MinFloorGap || ProjectedGap > MaxFloorGap)
					&& FMath::Abs(HeightAdjustment) <= StepHeight)
				{
					AddActorWorldOffset(FVector(0.f, 0.f, HeightAdjustment), true);
				}
			}
		}

		SlideNavLocation += GetActorLocation() - Before;
		SlideRemainingTime -= StepTime;
		SlideRemainingDistance -= DistanceMoved;
		if (bNavBlocked || Hit.bBlockingHit || SlideRemainingTime <= KINDA_SMALL_NUMBER || SlideRemainingDistance <= KINDA_SMALL_NUMBER)
		{
			EnableMovement();
		}
	}

	// 쿨다운 중에만 기존 Tick에서 남은 비율을 표시해 오버레이 움직임을 유지한다.
	if (IsValid(LostArkHUD) && GetWorldTimerManager().IsTimerActive(RapidFireCooldownTimer))
	{
		LostArkHUD->UpdateRapidFireCooldown(GetRapidFireCooldownPercent());
	}
	if (IsValid(LostArkHUD) && ActiveGrenadeCooldown > 0.f)
	{
		LostArkHUD->UpdateGrenadeCooldown(GetGrenadeCooldownPercent());
	}
	if (IsValid(LostArkHUD) && !bCanBomb)
	{
		LostArkHUD->UpdateBombCooldown(GetBombCooldownPercent());
	}
}


void ALostArkCharacter::SetCameraArmLength(float Length)
{
	if (!IsValid(CameraBoom) || !FMath::IsFinite(Length)
		|| !FMath::IsFinite(CameraArmMinLength) || !FMath::IsFinite(CameraArmMaxLength))
	{
		return;
	}

	const float MinLength = FMath::Max(0.f, CameraArmMinLength);
	const float MaxLength = FMath::Max(MinLength, CameraArmMaxLength);
	CameraBoom->TargetArmLength = FMath::Clamp(Length, MinLength, MaxLength);
}

void ALostArkCharacter::ApplyCameraZoomInput(float AxisValue)
{
	if (!IsValid(CameraBoom) || !FMath::IsFinite(AxisValue) || AxisValue == 0.f
		|| !FMath::IsFinite(CameraArmZoomStep) || CameraArmZoomStep <= 0.f)
	{
		return;
	}

	SetCameraArmLength(CameraBoom->TargetArmLength - AxisValue * CameraArmZoomStep);
}

void ALostArkCharacter::Slide()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (bSliding || bActionLocked || bMovementLocked || !IsValid(Movement) ||
		!Movement->IsMovingOnGround() || !FMath::IsFinite(SlideDistance) ||
		!FMath::IsFinite(SlideDuration) || SlideDistance <= 0.f || SlideDuration < 0.01f)
	{
		return;
	}

	// 입력 순간의 마우스 위치를 고정하며 포인터가 가까우면 그 위치까지만 이동한다.
	APlayerController* SlideController = Cast<APlayerController>(GetController());
	FHitResult CursorHit;
	if (!IsValid(SlideController) ||
		!SlideController->GetHitResultUnderCursor(ECC_Visibility, false, CursorHit) ||
		!CursorHit.bBlockingHit)
	{
		return;
	}
	const FVector ToCursor = CursorHit.ImpactPoint - GetActorLocation();
	SlideDirection = ToCursor.GetSafeNormal2D();
	if (SlideDirection.IsNearlyZero()) { return; }

	// 캐릭터 발밑이 이동 가능한 영역인지 확인하고 직선 경계를 따라 검사한다.
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation StartNav;
	const FVector FeetLocation = GetActorLocation() -
		FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	if (!IsValid(Navigation) || !Navigation->ProjectPointToNavigation(FeetLocation, StartNav,
		FVector(10.f, 10.f, Movement->MaxStepHeight + 10.f), &Movement->GetNavAgentPropertiesRef()))
	{
		return;
	}
	SlideNavLocation = StartNav.Location;
	SlideRemainingDistance = FMath::Min(SlideDistance, ToCursor.Size2D());
	SetActorRotation(SlideDirection.Rotation());
	SlideRemainingTime = SlideDuration;
	SlideSpeed = SlideRemainingDistance / SlideDuration;
	if (AController* MyController = GetController(); IsValid(MyController))
	{
		MyController->StopMovement();
	}
	// 기존 입력의 이동 잠금 검사를 재사용하고 종료 시 보행을 복구한다.
	Movement->StopMovementImmediately();
	Movement->DisableMovement();
	bMovementLocked = true;
	bSliding = true;
	if (IsValid(SlideMontage))
	{
		PlayAnimMontage(SlideMontage);
	}
}


// ============================================================
// Attack
// ============================================================

void ALostArkCharacter::Attack(const FHitResult& Point)
{
	if (!Point.bBlockingHit || bActionLocked || bMovementLocked || !IsValid(CombatComponent))
	{
		return;
	}

	// 이동 경직
	LockMovement(AttackLockDuration);

	CombatComponent->ExecuteBasicAttack(Point.ImpactPoint, AttackDamage, AttackRadius, AttackEffect);

	UAnimMontage* MontageToPlay = nullptr;

	if (AttackCount == 0)
	{
		MontageToPlay = AttackMontage1;
		AttackCount = 1;
	}
	else
	{
		MontageToPlay = AttackMontage2;
		AttackCount = 0;
	}

	if (MontageToPlay)
	{
		PlayAnimMontage(MontageToPlay);
	}
}


// ============================================================
// RapidFire
// ============================================================

// 기존 행동 잠금과 마나 갱신 경로를 사용하되 연사의 종료 시점은 별도로 관리한다.
void ALostArkCharacter::StartRapidFire()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	FTimerManager& Timers = GetWorldTimerManager();
	if (bIsDead || bRapidFireActive || bActionLocked || bMovementLocked || bSliding ||
		bBombAttackActive || bBombRecoiling || Timers.IsTimerActive(RapidFireCooldownTimer) ||
		!IsValid(Movement) || !Movement->IsMovingOnGround() || !IsValid(GetController()) ||
		!FMath::IsFinite(RapidFireMPCost) || RapidFireMPCost < 0.f || currentMP < RapidFireMPCost ||
		!FMath::IsFinite(RapidFireInterval) || RapidFireInterval <= 0.f ||
		!FMath::IsFinite(RapidFireMaxDuration) || RapidFireMaxDuration <= 0.f)
	{
		return;
	}

	RapidFireDirection = GetActorForwardVector().GetSafeNormal2D();
	if (RapidFireDirection.IsNearlyZero()) { return; }

	bRapidFireActive = true;
	bActionLocked = true;
	bMovementLocked = true;
	GetController()->StopMovement();
	Movement->StopMovementImmediately();
	Movement->DisableMovement();
	SetMP(currentMP - RapidFireMPCost);

	// 종료 경계에 걸친 마지막 발사는 제외한다.
	RapidFireEndTime = GetWorld()->GetTimeSeconds() + RapidFireMaxDuration;
	Timers.SetTimer(RapidFireDurationTimer, this, &ALostArkCharacter::StopRapidFire, RapidFireMaxDuration, false);
	Timers.SetTimer(RapidFireShotTimer, this, &ALostArkCharacter::ExecuteRapidFire, RapidFireInterval, true);
	ExecuteRapidFire();
}

// 호환되는 연출 전용 몽타주가 없으면 기존 플레이어 발사 자세만 평가한다.
void ALostArkCharacter::ExecuteRapidFire()
{
	if (!bRapidFireActive) { return; }
	if (bIsDead || !IsValid(GetController()) || GetWorld()->GetTimeSeconds() >= RapidFireEndTime)
	{
		StopRapidFire();
		return;
	}

	StopRapidFireMontage();
	RapidFireShotTime = GetWorld()->GetTimeSeconds();
	UAnimMontage* Montage = IsValid(RapidFireAttackMontage) ? RapidFireAttackMontage.Get() : BombMontage;
	UAnimInstance* Anim = IsValid(GetMesh()) ? GetMesh()->GetAnimInstance() : nullptr;
	// BombGun의 AttackBomb 알림과 루트 이동을 재생하지 않는다. 원본 애셋은 수정하지 않는다.
	if (IsValid(Anim) && IsValid(Montage) && IsValid(GetMesh()->GetSkeletalMeshAsset()) &&
		Montage->GetSkeleton() == GetMesh()->GetSkeletalMeshAsset()->GetSkeleton() &&
		Montage->Notifies.IsEmpty() && !Montage->HasRootMotion() &&
		Anim->Montage_Play(Montage, 1.f, EMontagePlayReturnType::MontageLength, 0.f, false) > 0.f)
	{
		if (FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(Montage))
		{
			ActiveRapidFireMontage = Montage;
			RapidFireMontageId = Instance->GetInstanceID();
		}
	}

	if (IsValid(RapidFireAttackEffect))
	{
		PlayRapidFireCone();
	}
	else if (IsValid(BombMuzzleEffect) && IsValid(GunProp) && IsValid(GunProp->GetStaticMesh()))
	{
		UGameplayStatics::SpawnEmitterAttached(BombMuzzleEffect, GunProp, NAME_None,
			BombMuzzleTransform.GetLocation(), BombMuzzleTransform.Rotator(), BombMuzzleTransform.GetScale3D(),
			EAttachLocation::KeepRelativeOffset, true);
	}
	ApplyRapidFireDamage();
}

// 총구의 좌우 오프셋으로 피해 경계가 밀리지 않도록 캐릭터 중심에서 고정 방향으로 발사한다.
void ALostArkCharacter::PlayRapidFireCone()
{
	if (!bRapidFireActive || !FMath::IsFinite(RapidFireAttackRange) || RapidFireAttackRange <= 0.f ||
		!FMath::IsFinite(RapidFireConeAngle)) { return; }

	if (!IsValid(RapidFireConeTemplate) || RapidFireConeSource.Get() != RapidFireAttackEffect.Get())
	{
		RapidFireConeTemplate = URapidFireConeModule::CreateTemplate(RapidFireAttackEffect.Get());
		RapidFireConeSource = RapidFireAttackEffect.Get();
	}
	if (!IsValid(RapidFireConeTemplate)) { return; }

	// 기존 고정 바운드가 긴 사거리의 GPU 스파크를 화면 밖으로 잘못 판정하지 않도록 확장한다.
	if (RapidFireConeTemplate->bUseFixedRelativeBoundingBox)
	{
		const FVector Extent(RapidFireAttackRange);
		RapidFireConeTemplate->FixedRelativeBoundingBox += FBox(-Extent, Extent);
	}

	// 자동 제거된 컴포넌트를 제외하고 잔연기는 최근 세 발까지만 허용한다.
	RapidFireEffects.RemoveAll([](const TWeakObjectPtr<UParticleSystemComponent>& Entry)
	{
		return !Entry.IsValid();
	});
	if (RapidFireEffects.Num() >= 3)
	{
		RapidFireEffects[0]->DestroyComponent();
		RapidFireEffects.RemoveAt(0);
	}

	UParticleSystemComponent* Effect = UGameplayStatics::SpawnEmitterAtLocation(this, RapidFireConeTemplate.Get(),
		GetActorLocation(), RapidFireDirection.Rotation(), FVector::OneVector, true, EPSCPoolMethod::None, false);
	if (IsValid(Effect))
	{
		// 첫 프레임의 버스트도 설정을 읽을 수 있도록 활성화 전에 전달한다.
		Effect->SetFloatParameter(URapidFireConeModule::RangeParameter, RapidFireAttackRange);
		Effect->SetFloatParameter(URapidFireConeModule::AngleParameter, FMath::Clamp(RapidFireConeAngle, 0.f, 360.f));
		RapidFireEffects.Add(Effect);
		Effect->ActivateSystem();
	}
}

// 실제 반동 이동 없이 기존 시퀀스 평가기에 마지막 발사 이후 경과 시간을 전달한다.
float ALostArkCharacter::GetRapidFirePoseTime() const
{
	if (!bRapidFireActive || RapidFireMontageId != INDEX_NONE || !IsValid(BombRecoilAnimation))
	{
		return -1.f;
	}
	const float Elapsed = static_cast<float>(GetWorld()->GetTimeSeconds() - RapidFireShotTime);
	return Elapsed < BombRecoilAnimation->GetPlayLength() ? Elapsed : -1.f;
}

// 월드의 몬스터를 한 번씩 순회해 여러 충돌 컴포넌트에 의한 중복 피해를 방지한다.
void ALostArkCharacter::ApplyRapidFireDamage()
{
	if (!FMath::IsFinite(RapidFireDamage) || RapidFireDamage <= 0.f ||
		!FMath::IsFinite(RapidFireAttackRange) || RapidFireAttackRange <= 0.f ||
		!FMath::IsFinite(RapidFireConeAngle)) { return; }

	const FVector Origin = GetActorLocation();
	const double RangeSquared = FMath::Square(static_cast<double>(RapidFireAttackRange));
	const double MinDot = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(RapidFireConeAngle, 0.f, 360.f) * 0.5));
	for (TActorIterator<ABaseMonster> Monster(GetWorld()); Monster && bRapidFireActive; ++Monster)
	{
		if (!IsValid(*Monster) || Monster->IsActorBeingDestroyed() || Monster->bIsDead) { continue; }
		const FVector Offset = Monster->GetActorLocation() - Origin;
		if (Offset.SizeSquared2D() <= RangeSquared &&
			(Offset.SizeSquared2D() <= UE_SMALL_NUMBER || FVector::DotProduct(RapidFireDirection, Offset.GetSafeNormal2D()) >= MinDot))
		{
			UGameplayStatics::ApplyDamage(*Monster, RapidFireDamage, GetController(), this, UDamageType::StaticClass());
		}
	}
}

// 다른 스킬이 같은 몽타주를 재생한 경우에는 중단하지 않는다.
void ALostArkCharacter::StopRapidFireMontage()
{
	UAnimInstance* Anim = IsValid(GetMesh()) ? GetMesh()->GetAnimInstance() : nullptr;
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
void ALostArkCharacter::StopRapidFire()
{
	if (!bRapidFireActive) { return; }
	bRapidFireActive = false;
	FTimerManager& Timers = GetWorldTimerManager();
	Timers.ClearTimer(RapidFireShotTimer);
	Timers.ClearTimer(RapidFireDurationTimer);
	if (FMath::IsFinite(RapidFireCooldown) && RapidFireCooldown > 0.f)
	{
		// 실제 종료된 연사만 기존 쿨다운 타이머와 3번 슬롯 표시를 함께 시작한다.
		Timers.SetTimer(RapidFireCooldownTimer, this, &ALostArkCharacter::ResetRapidFireCooldown,
			RapidFireCooldown, false);
		if (IsValid(LostArkHUD))
		{
			LostArkHUD->UpdateRapidFireCooldown(GetRapidFireCooldownPercent());
		}
	}
	StopRapidFireMontage();
	if (!bIsDead && !IsActorBeingDestroyed())
	{
		bActionLocked = false;
		// 연사 도중 별도 경직이 들어왔다면 해당 타이머가 이동을 복구한다.
		if (!Timers.IsTimerActive(MovementLockTimerHandle))
		{
			EnableMovement();
		}
	}
}

// 시작 당시 타이머 길이를 사용해 진행 중 설정 변경이나 HUD 재부착에도 비율을 유지한다.
float ALostArkCharacter::GetRapidFireCooldownPercent() const
{
	const FTimerManager& Timers = GetWorldTimerManager();
	const float Duration = Timers.GetTimerRate(RapidFireCooldownTimer);
	return Duration > 0.f
		? FMath::Clamp(Timers.GetTimerRemaining(RapidFireCooldownTimer) / Duration, 0.f, 1.f)
		: 0.f;
}

// 타이머 만료 뒤에는 Tick 갱신이 중단되므로 마지막 음영을 명시적으로 지운다.
void ALostArkCharacter::ResetRapidFireCooldown()
{
	if (IsValid(LostArkHUD))
	{
		LostArkHUD->UpdateRapidFireCooldown(0.f);
	}
}

// ============================================================
// Bomb
// ============================================================

void ALostArkCharacter::BombAttack(const FHitResult& Point)
{
	if (!Point.bBlockingHit || bActionLocked || bMovementLocked || bBombAttackActive)
	{
		return;
	}
	
	// 쿨타임 및 마나 부족 검사
	if (!bCanBomb || currentMP < BombMPCost)
	{
		return;
	}

	// 마나 소모 및 HUD 갱신
	SetMP(currentMP - BombMPCost);

	bCanBomb = false;
	bBombAttackActive = true;
	
	UE_LOG(
		LogTemp,
		Log,
		TEXT("Bomb started / Cooldown=%f / LockDuration=%f / CanBomb=%d"),
		BombCoolTime,
		BombLockDuration,
		bCanBomb
	);

	// Bomb 사용 중 모든 행동 입력 잠금
	bActionLocked = true;
	// Movement may be released separately; Bomb owns its own action deadline.
	const float ActionDuration = FMath::IsFinite(BombLockDuration)
		? FMath::Max(BombLockDuration, KINDA_SMALL_NUMBER) : KINDA_SMALL_NUMBER;
	GetWorldTimerManager().SetTimer(ActionLockTimerHandle, this,
		&ALostArkCharacter::UnlockAction, ActionDuration, false);

	UE_LOG(LogTemp, Log, TEXT("Bomb action lock enabled."));


	GetWorldTimerManager().SetTimer(
		BombCoolTimeTimerHandle,
		this,
		&ALostArkCharacter::ResetBombCoolTime,
		FMath::IsFinite(BombCoolTime) ? FMath::Max(BombCoolTime, KINDA_SMALL_NUMBER) : KINDA_SMALL_NUMBER,
		false
	);

	BombLocation = Point.ImpactPoint;
	// 폭발 중심을 조준 지점에서 플레이어 쪽으로 설정된 거리까지 당긴다.
	const FVector TowardPlayer = GetActorLocation() - BombLocation;
	BombLocation += TowardPlayer.GetSafeNormal2D()
		* FMath::Min(TowardPlayer.Size2D(), BombCenterBackOffset);

	// 기존 AttackBomb 알림 시점을 유지하되, 다른 스켈레톤/애님 클래스에서도 피해는 보장한다.
	float DamageDelay = 0.f;
	if (IsValid(BombMontage))
	{
		for (const FAnimNotifyEvent& Notify : BombMontage->Notifies)
		{
			if (Notify.NotifyName == TEXT("AttackBomb"))
			{
				DamageDelay = FMath::IsFinite(Notify.GetTriggerTime())
					? FMath::Max(0.f, Notify.GetTriggerTime()) : 0.f;
				break;
			}
		}
	}
	if (DamageDelay > 0.f)
	{
		GetWorldTimerManager().SetTimer(BombDamageTimerHandle, this,
			&ALostArkCharacter::BombHit, DamageDelay, false);
	}
	else
	{
		BombDamageTimerHandle = GetWorldTimerManager().SetTimerForNextTick(this, &ALostArkCharacter::BombHit);
	}

	// 폭발 구름이 활성화되어 있으면 피해 중심에서 위로 2cm 떨어진 곳에 즉시 표시한다.
	const ABombExplosionCloud* CloudDefaults = BombCloudEffectClass
		? BombCloudEffectClass->GetDefaultObject<ABombExplosionCloud>() : nullptr;
	if (bEnableBombExplosionCloud && IsValid(CloudDefaults) && IsValid(CloudDefaults->CloudSystem) && CloudDefaults->CloudMaterial != nullptr)
	{
		SpawnExplosionCloud(*GetWorld(), *this, BombCloudEffectClass, BombLocation,
			BombExplosionCloudRange, BombEffectDuration, BombOuterColor, BombInnerColor,
			ESpawnActorScaleMethod::MultiplyWithRoot);
	}

	LockMovement(BombLockDuration);

	FVector Direction =
		Point.ImpactPoint - GetActorLocation();

	Direction.Z = 0.f;

	if (!Direction.IsNearlyZero())
	{
		SetActorRotation(Direction.Rotation());
	}
	StartBombRecoil();

	// 기존 Blueprint의 모션·Notify·데미지 시점과 독립적으로 실제 사용에만 총구 효과를 표시한다.
	if (IsValid(BombMuzzleEffect) && IsValid(GunProp) && IsValid(GunProp->GetStaticMesh()))
	{
		UGameplayStatics::SpawnEmitterAttached(BombMuzzleEffect, GunProp, NAME_None,
			BombMuzzleTransform.GetLocation(), BombMuzzleTransform.Rotator(), BombMuzzleTransform.GetScale3D(),
			EAttachLocation::KeepRelativeOffset, true);
	}
	// Bomb montage playback remains owned by the existing Blueprint/AnimBP.

}


void ALostArkCharacter::ResetBombCoolTime()
{
	bCanBomb = true;

	if (IsValid(LostArkHUD))
	{
		LostArkHUD->UpdateBombCooldown(0.0f);
	}

	UE_LOG(LogTemp, Log, TEXT("Bomb cooldown ended."));
}


bool ALostArkCharacter::CanGrenade() const
{
	return currentHP > 0.f
		&& currentMP >= GrenadeMPCost
		&& !bActionLocked
		&& !bMovementLocked
		&& ActiveGrenadeCooldown <= 0.f
		&& !bGrenadeInFlight
		&& !GetWorldTimerManager()
			.IsTimerActive(GrenadeReleaseTimer);

}

void ALostArkCharacter::GrenadeAttack(const FHitResult& Point)
{
	if (!Point.bBlockingHit || !CanGrenade()
		|| !IsValid(CombatComponent))
	{
		return;
	}

	// 마나 소모
	SetMP(currentMP - GrenadeMPCost);
	
	const FVector Direction = (Point.ImpactPoint - GetActorLocation()).GetSafeNormal2D();
	if (!Direction.IsNearlyZero())
	{
		SetActorRotation(Direction.Rotation());
	}

	// AM_Grenade의 오른손 릴리스 키에 맞춰 손에서 소품을 놓는다.
	const float ReleaseDelay = IsValid(GrenadeMontage) && PlayAnimMontage(GrenadeMontage) > 0.f
		? GrenadeReleaseDelay : GrenadeFallbackReleaseDelay;
	bActionLocked = true;
	GetWorldTimerManager().SetTimer(ActionLockTimerHandle, this, &ALostArkCharacter::UnlockAction,
		ReleaseDelay, false);
	LockMovement(ReleaseDelay);

	GrenadeTarget = Point.ImpactPoint;
	// 손을 떠난 뒤의 비행 시간에 설정된 배율을 적용한다.
	const float FlightDuration = FMath::IsFinite(GrenadeFuse) ? GrenadeFuse : 0.65f;
	ActiveGrenadeFlightDuration = FMath::Max(FlightDuration * GrenadeFlightDurationScale, 0.05f);
	const float Cooldown = FMath::IsFinite(GrenadeCooldown) ? GrenadeCooldown : 5.f;
	ActiveGrenadeCooldown = FMath::Max(Cooldown, ReleaseDelay + ActiveGrenadeFlightDuration);

	if (IsValid(GrenadeProp) && IsValid(GrenadeMesh))
	{
		const FVector Extent = GrenadeMesh->GetBounds().BoxExtent;
		const double Diameter = 2.0 * Extent.GetMax();
		if (Diameter > UE_KINDA_SMALL_NUMBER)
		{
			GrenadeProp->SetStaticMesh(GrenadeMesh);
			GrenadeProp->SetMaterial(0, GrenadeMaterial);
			GrenadeProp->SetWorldScale3D(FVector(GrenadeVisualDiameter / Diameter));
			GrenadeProp->SetWorldLocation(GetGrenadeHandLocation());
			GrenadeProp->SetHiddenInGame(false);
		}
	}

	// 오른손으로 수류탄을 쥔 동안 총 소품이 겹치지 않게 한다.
	bRestoreGrenadeGun = IsValid(GunProp) && !GunProp->bHiddenInGame;
	if (bRestoreGrenadeGun)
	{
		GunProp->SetHiddenInGame(true);
	}

	GetWorldTimerManager().SetTimer(GrenadeReleaseTimer, this, &ALostArkCharacter::ReleaseGrenade,
		ReleaseDelay, false);
	GetWorldTimerManager().SetTimer(GrenadeCooldownTimer, this, &ALostArkCharacter::ResetGrenadeCooldown,
		ActiveGrenadeCooldown, false);
	if (IsValid(LostArkHUD))
	{
		LostArkHUD->UpdateGrenadeCooldown(1.f);
	}
}

FVector ALostArkCharacter::GetGrenadeHandLocation() const
{
	const USkeletalMeshComponent* CharacterMesh = GetMesh();
	if (IsValid(CharacterMesh) && CharacterMesh->GetBoneIndex(TEXT("hand_r")) != INDEX_NONE)
	{
		const FVector Hand = CharacterMesh->GetSocketLocation(TEXT("hand_r"));
		const FVector Knuckle = CharacterMesh->DoesSocketExist(TEXT("middle_01_r"))
			? CharacterMesh->GetSocketLocation(TEXT("middle_01_r")) : Hand;
		return FMath::Lerp(Hand, Knuckle, 0.65f) + GetActorForwardVector() * 3.f;
	}

	return GetActorLocation() + GetActorForwardVector() * 35.f;
}

void ALostArkCharacter::ReleaseGrenade()
{
	GrenadeFlightStart = GetGrenadeHandLocation();
	GrenadeFlightElapsed = 0.f;
	GrenadeArcHeight = FMath::Clamp(FVector::Dist2D(GrenadeFlightStart, GrenadeTarget) * GrenadeArcHeightScale,
		GrenadeArcMinHeight, FMath::Max(GrenadeArcMinHeight, GrenadeArcMaxHeight));
	bGrenadeInFlight = true;
}

void ALostArkCharacter::UpdateGrenadeFlight(float DeltaSeconds)
{
	if (GetWorldTimerManager().IsTimerActive(GrenadeReleaseTimer))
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
		if (bRestoreGrenadeGun && IsValid(GunProp))
		{
			GunProp->SetHiddenInGame(false);
		}
		bRestoreGrenadeGun = false;
		DetonateGrenade(GrenadeTarget);
	}
}

void ALostArkCharacter::DetonateGrenade(FVector Location)
{
	UWorld* World = GetWorld();
	if (!IsValid(World) || !IsValid(CombatComponent))
	{
		return;
	}

	UNiagaraSystem* Effect = GrenadeEffect.Get();
	if (!IsValid(Effect))
	{
		// 전용 Niagara가 없으면 기존 폭발 구름을 Grenade 반경과 색으로 재사용한다.
		const ABombExplosionCloud* CloudDefaults = BombCloudEffectClass
			? BombCloudEffectClass->GetDefaultObject<ABombExplosionCloud>() : nullptr;
		ABombExplosionCloud* Explosion = nullptr;
		if (IsValid(CloudDefaults) && IsValid(CloudDefaults->CloudSystem) && IsValid(CloudDefaults->CloudMaterial))
		{
			Explosion = SpawnExplosionCloud(*World, *this, BombCloudEffectClass, Location,
				GrenadeRadius, GrenadeExplosionCloudDuration,
				FLinearColor(1.f, 0.14f, 0.012f), FLinearColor(1.f, 0.65f, 0.03f),
				ESpawnActorScaleMethod::OverrideRootScale);
		}

		Effect = IsValid(Explosion) ? nullptr : AttackEffect;
	}

	CombatComponent->ExecuteBasicAttack(Location, GrenadeDamage, GrenadeRadius, Effect);
}

void ALostArkCharacter::ResetGrenadeCooldown()
{
	ActiveGrenadeCooldown = 0.f;
	if (IsValid(LostArkHUD))
	{
		LostArkHUD->UpdateGrenadeCooldown(0.f);
	}
}

void ALostArkCharacter::StartBombRecoil()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!IsValid(Movement) || !IsValid(Capsule) || !IsValid(GetMesh()) ||
		!FMath::IsFinite(MoveBackwardDistance) || MoveBackwardDistance <= 0.f) { return; }

	// 이동 잠금으로 MovementMode가 None이어도 실제 바닥에 서 있는지 직접 확인한다.
	FFindFloorResult Floor;
	Movement->ComputeFloorDist(GetActorLocation(), Movement->MaxStepHeight + 5.f,
		Movement->MaxStepHeight + 5.f, Floor, Capsule->GetScaledCapsuleRadius());
	if (!Floor.IsWalkableFloor() || Floor.GetDistanceToFloor() < 0.f ||
		Floor.GetDistanceToFloor() > UCharacterMovementComponent::MAX_FLOOR_DIST) { return; }

	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation StartNav;
	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight());
	if (!IsValid(Navigation) || !Navigation->ProjectPointToNavigation(Feet, StartNav,
		FVector(10.f, 10.f, Movement->MaxStepHeight + 10.f), &Movement->GetNavAgentPropertiesRef())) { return; }

	BombRecoilDirection = -GetActorForwardVector().GetSafeNormal2D();
	BombRecoilNavLocation = StartNav.Location;
	// 반동 기준 위치에는 이미 적용된 피격 흔들림을 저장하지 않는다.
	BombRecoilMeshLocation = GetMesh()->GetRelativeLocation() - FVector(0.0, DamageShakeOffset, 0.0);
	BombRecoilDistance = MoveBackwardDistance;
	BombRecoilElapsed = 0.f;
	bBombRecoiling = true;
}


void ALostArkCharacter::UpdateBombRecoil(float DeltaSeconds)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!IsValid(Movement) || !IsValid(Capsule) || !IsValid(GetMesh())) { StopBombRecoil(); return; }

	const float Duration = BombRecoilDuration;
	const float OldAlpha = FMath::Clamp(BombRecoilElapsed / Duration, 0.f, 1.f);
	BombRecoilElapsed = FMath::Min(BombRecoilElapsed + DeltaSeconds, Duration);
	const float Alpha = BombRecoilElapsed / Duration;
	// 프레임률과 관계없이 지정한 거리에서 부드럽게 출발·정지한다.
	const auto Ease = [](float T) { return T * T * (3.f - 2.f * T); };
	const float StepDistance = BombRecoilDistance * (Ease(Alpha) - Ease(OldAlpha));
	const FVector NavEnd = BombRecoilNavLocation + BombRecoilDirection * StepDistance;
	FVector NavHit = BombRecoilNavLocation;
	const bool bNavBlocked = UNavigationSystemV1::NavigationRaycast(
		this, BombRecoilNavLocation, NavEnd, NavHit, nullptr, GetController());
	const float SafeDistance = bNavBlocked
		? FMath::Clamp(FVector::Dist2D(BombRecoilNavLocation, NavHit) - 2.f, 0.f, StepDistance)
		: StepDistance;

	const FVector Before = GetActorLocation();
	FVector Proposed = Before + BombRecoilDirection * SafeDistance;
	FFindFloorResult Floor;
	Movement->ComputeFloorDist(Proposed, Movement->MaxStepHeight + 5.f,
		Movement->MaxStepHeight + 5.f, Floor, Capsule->GetScaledCapsuleRadius());
	if (!Floor.IsWalkableFloor() || Floor.GetDistanceToFloor() < 0.f) { StopBombRecoil(); return; }
	const float FloorGap = (UCharacterMovementComponent::MIN_FLOOR_DIST +
		UCharacterMovementComponent::MAX_FLOOR_DIST) * 0.5f;
	Proposed.Z += FloorGap - Floor.GetDistanceToFloor();
	FHitResult Hit;
	AddActorWorldOffset(Proposed - Before, true, &Hit);
	BombRecoilNavLocation += GetActorLocation() - Before;
	if (bNavBlocked || Hit.bBlockingHit || Alpha >= 1.f) { StopBombRecoil(); return; }

	// 캡슐은 접지 상태를 유지하고 메시만 올려 충돌·카메라·미니맵의 높이는 바꾸지 않는다.
	GetMesh()->SetRelativeLocation(BombRecoilMeshLocation
		+ FVector(0.0, DamageShakeOffset, BombRecoilMeshHeight * FMath::Sin(PI * Alpha)));
}


void ALostArkCharacter::StopBombRecoil()
{
	if (bBombRecoiling && IsValid(GetMesh()))
	{
		GetMesh()->SetRelativeLocation(BombRecoilMeshLocation + FVector(0.0, DamageShakeOffset, 0.0));
	}
	bBombRecoiling = false;
}


// ============================================================
// Bomb Notify
// ============================================================

void ALostArkCharacter::BombHit()
{
	// 실제로 시작해 아직 피해를 적용하지 않은 폭탄 공격만 처리한다.
	if (!bBombAttackActive)
	{
		return;
	}

	// 한 번만 공격 가능
	bBombAttackActive = false;
	// 기존 Blueprint 알림이 먼저 호출해도 예약된 피해와 중복 적용하지 않는다.
	GetWorldTimerManager().ClearTimer(BombDamageTimerHandle);

	UE_LOG(
		LogTemp,
		Log,
		TEXT("Applying bomb area damage.")
	);

	//DrawDebugSphere(
	//	GetWorld(),
	//	BombLocation,
	//	BombRadius,
	//	32,
	//	FColor::Red,
	//	false,
	//	2.f
	//);

	UCombatComponent::ApplyRadialDamage(GetWorld(), *this, BombLocation, BombDamage, BombRadius);
}


// ============================================================
// Movement Lock
// ============================================================

void ALostArkCharacter::LockMovement(
	float Duration
)
{
	// 잠금이 진행 중인 반동이나 슬라이딩을 중단하면 이동 자세도 정리한다.
	StopBombRecoil();
	// 외부 경직이 발생하면 슬라이딩을 중단하고 해당 경직을 따른다.
	if (bSliding)
	{
		bSliding = false;
		if (IsValid(SlideMontage)) { StopAnimMontage(SlideMontage); }
	}
	const float SafeDuration = FMath::IsFinite(Duration)
		? FMath::Max(Duration, KINDA_SMALL_NUMBER) : KINDA_SMALL_NUMBER;
	// A repeated lock must not shorten an existing longer lock.
	const float LockDuration = FMath::Max(SafeDuration,
		GetWorldTimerManager().GetTimerRemaining(MovementLockTimerHandle));
	bMovementLocked = true;

	// 기존 SimpleMove 취소
	if (AController* MyController =
		GetController())
	{
		MyController->StopMovement();
	}

	// 현재 속도 제거
	GetCharacterMovement()
		->StopMovementImmediately();

	// CharacterMovement 자체 잠금
	GetCharacterMovement()
		->DisableMovement();

	UE_LOG(LogTemp, Log, TEXT("Movement locked / MovementMode=%d"),
		(int32)GetCharacterMovement()->MovementMode);

	// 이전 경직 타이머 제거
	GetWorldTimerManager()
		.ClearTimer(
			MovementLockTimerHandle
		);

	// 새 경직 시간 적용
	GetWorldTimerManager().SetTimer(
		MovementLockTimerHandle,
		this,
		&ALostArkCharacter::EnableMovement,
		LockDuration,
		false
	);
}


void ALostArkCharacter::EnableMovement()
{
	// 외부 이동 잠금이 먼저 끝나도 발사 중에는 이동을 복구하지 않는다.
	if (bRapidFireActive) { return; }
	StopBombRecoil();
	// 벽에 닿거나 이동 시간이 끝나면 슬라이딩 자세에서도 복귀한다.
	if (bSliding && IsValid(SlideMontage)) { StopAnimMontage(SlideMontage); }
	bSliding = false;
	GetWorldTimerManager().ClearTimer(MovementLockTimerHandle);
	bMovementLocked = false;
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
}

void ALostArkCharacter::UnlockAction()
{
	bActionLocked = false;
}

void ALostArkCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopRapidFire();
	GetWorldTimerManager().ClearTimer(RapidFireCooldownTimer);
	RemoveHUD();
	StopBombRecoil();
	DamageShakeRemaining = 0.f;
	UpdateDamageShake(0.f);
	GetWorldTimerManager().ClearTimer(MovementLockTimerHandle);
	GetWorldTimerManager().ClearTimer(ActionLockTimerHandle);
	GetWorldTimerManager().ClearTimer(DeathPoseTimerHandle);
	GetWorldTimerManager().ClearTimer(BombCoolTimeTimerHandle);
	GetWorldTimerManager().ClearTimer(BombDamageTimerHandle);
	GetWorldTimerManager().ClearTimer(GrenadeReleaseTimer);
	GetWorldTimerManager().ClearTimer(GrenadeCooldownTimer);
	Super::EndPlay(EndPlayReason);
}


// ============================================================
// Status
// ============================================================

void ALostArkCharacter::SetHP(float HP)
{
	if (bIsDead)
	{
		return;
	}

	// 체력 계산은 유지하고, 감소 시 가능한 경우에만 피격 연출을 추가한다.
	const bool bTookDamage = currentHP > 0.f && HP < currentHP;
	const bool bShouldReact = HP < currentHP && HP > 0.f;
	currentHP = FMath::Max(0.f, HP);
	if (bTookDamage && FMath::IsFinite(DamageShakeStrength) && DamageShakeStrength > 0.f)
	{
		DamageShakeRemaining = DamageShakeDuration;
	}
	UpdateVitalsHUD();

	if (currentHP <= 0.f)
	{
		DieProcess();
	}
	else if (bShouldReact && !bMovementLocked && !bActionLocked && IsValid(HitMontage))
	{
		PlayAnimMontage(HitMontage);
	}
}

void ALostArkCharacter::UpdateDamageShake(float DeltaSeconds)
{
	DamageShakeRemaining = FMath::Max(0.f, DamageShakeRemaining - DeltaSeconds);
	const float RemainingRatio = DamageShakeRemaining / DamageShakeDuration;
	const float Strength = FMath::IsFinite(DamageShakeStrength) ? FMath::Max(0.f, DamageShakeStrength) : 0.f;
	const double Offset = Strength * FMath::Square(RemainingRatio)
		* FMath::Sin((1.f - RemainingRatio) * 2.f * PI * DamageShakeCycles);

	if (USkeletalMeshComponent* CharacterMesh = GetMesh(); IsValid(CharacterMesh))
	{
		// 캡슐과 카메라는 건드리지 않고, 이전 프레임과의 메시 변위 차이만 적용한다.
		CharacterMesh->AddRelativeLocation(FVector(0.0, Offset - DamageShakeOffset, 0.0));
		DamageShakeOffset = Offset;
	}
	else
	{
		DamageShakeOffset = 0.0;
		DamageShakeRemaining = 0.f;
	}
}

void ALostArkCharacter::PlayFallDownMotion()
{
	// 몽타주가 재생되면 그 재생 시간 동안 이동을 잠근다.
	if (bMovementLocked || bActionLocked || !IsValid(FallDownMontage)) { return; }
	const float Duration = PlayAnimMontage(FallDownMontage);
	if (Duration > 0.f) { LockMovement(Duration); }
}

void ALostArkCharacter::SetMP(float MP)
{
	currentMP = FMath::Clamp(MP, 0.f, maxMP);

	UpdateVitalsHUD();
}

float ALostArkCharacter::GetEffectiveMaxIdentityGauge() const
{
	return FMath::IsFinite(MaxIdentityGauge) ? FMath::Max(MaxIdentityGauge, 0.01f) : 100.f;
}

void ALostArkCharacter::SetIdentityGauge(float Value)
{
	if (FMath::IsNaN(Value))
	{
		return;
	}

	const float EffectiveMax = GetEffectiveMaxIdentityGauge();
	const float NewValue = FMath::Clamp(Value, 0.f, EffectiveMax);
	if (CurrentIdentityGauge == NewValue)
	{
		return;
	}

	CurrentIdentityGauge = NewValue;
	const float ChargeRatio = CurrentIdentityGauge / EffectiveMax;
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UIdentityGaugeSubsystem* Gauge = GameInstance->GetSubsystem<UIdentityGaugeSubsystem>())
		{
			Gauge->SetChargeRatio(ChargeRatio);
		}
	}

	if (IsValid(LostArkHUD))
	{
		LostArkHUD->UpdateIdentityGauge(ChargeRatio, IsIdentityGaugeFull());
	}
}

void ALostArkCharacter::AddIdentityGauge(float Amount)
{
	SetIdentityGauge(CurrentIdentityGauge + Amount);
}

void ALostArkCharacter::ChargeIdentityFromMonster()
{
	if (bIsDead || !FMath::IsFinite(IdentityChargePercentPerKill) || IdentityChargePercentPerKill <= 0.f)
	{
		return;
	}

	const float ChargeRatioPerKill = FMath::Min(IdentityChargePercentPerKill, 100.f) / 100.f;
	const float EffectiveMax = GetEffectiveMaxIdentityGauge();
	const float ChargePerKill = EffectiveMax * ChargeRatioPerKill;
	const float NewCharge = CurrentIdentityGauge + ChargePerKill;
	// 반복 덧셈의 오차로 마지막 처치 후 완충 판정이 누락되지 않게 한다.
	const float FullChargeTolerance = ChargePerKill * 0.001f;
	SetIdentityGauge(FMath::IsNearlyEqual(NewCharge, EffectiveMax, FullChargeTolerance)
		? EffectiveMax : NewCharge);
}

void ALostArkCharacter::ResetIdentityGauge()
{
	SetIdentityGauge(0.f);
}

bool ALostArkCharacter::IsIdentityGaugeFull() const
{
	return CurrentIdentityGauge >= GetEffectiveMaxIdentityGauge();
}

bool ALostArkCharacter::Skill_Character_Personal(const FVector& ImpactPoint)
{
	if (ImpactPoint.ContainsNaN() || !IsIdentityGaugeFull() || bIsDead || bActionLocked || bMovementLocked)
	{
		return false;
	}

	// 비용을 먼저 소비하고 범위 안 살아 있는 몬스터에 기존 피해 경로를 사용한다.
	ResetIdentityGauge();

	if (IsValid(IdentitySkillEffect))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, IdentitySkillEffect, ImpactPoint);
	}

	if (IdentitySkillRadius > 0.f && IdentitySkillDamage > 0.f)
	{
		const double RadiusSquared = FMath::Square(static_cast<double>(IdentitySkillRadius));
		AController* DamageInstigator = GetController();
		for (TActorIterator<ABaseMonster> Monster(GetWorld()); Monster; ++Monster)
		{
			// 캡슐 하단을 기준으로 지면 충격파의 피해 반경을 판단한다.
			const float FootOffset = Monster->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			const FVector MonsterFeet = Monster->GetActorLocation() - FVector(0.f, 0.f, FootOffset);
			if (!Monster->bIsDead && FVector::DistSquared(ImpactPoint, MonsterFeet) <= RadiusSquared)
			{
				UGameplayStatics::ApplyDamage(*Monster, IdentitySkillDamage, DamageInstigator, this,
					UIdentitySkillDamageType::StaticClass());
			}
		}
	}
	return true;
}


void ALostArkCharacter::DieProcess()
{
	bIsDead = true;
	StopRapidFire();

	// 사망을 일으킨 공격까지 같은 프레임에 멈추도록 추적 중인 몬스터에 알린다.
	for (TActorIterator<ABaseMonster> Monster(GetWorld()); Monster; ++Monster)
	{
		Monster->StopForDeadTarget(this);
	}

	bActionLocked = true;
	LockMovement(0.f);
	GetWorldTimerManager().ClearTimer(MovementLockTimerHandle);
	GetWorldTimerManager().ClearTimer(ActionLockTimerHandle);
	DamageShakeRemaining = 0.f;
	UpdateDamageShake(0.f);

	if (APlayerController* OwningController = Cast<APlayerController>(GetController()); IsValid(OwningController))
	{
		DisableInput(OwningController);
	}

	// 기존 모션의 넘어지는 구간만 재생한 뒤 일어나기 전 자세에서 멈춘다.
	if (IsValid(FallDownMontage) && PlayAnimMontage(FallDownMontage) > 0.f)
	{
		GetWorldTimerManager().SetTimer(DeathPoseTimerHandle, this,
			&ALostArkCharacter::HoldDeathPose, DeathPoseTime, false);
	}

	if (AWaveManager* WaveManager = Cast<AWaveManager>(
		UGameplayStatics::GetActorOfClass(this, AWaveManager::StaticClass())); IsValid(WaveManager))
	{
		WaveManager->GameOver();
	}
}

void ALostArkCharacter::HoldDeathPose()
{
	if (USkeletalMeshComponent* CharacterMesh = GetMesh(); IsValid(CharacterMesh))
	{
		if (UAnimInstance* AnimInstance = CharacterMesh->GetAnimInstance();
			IsValid(AnimInstance) && AnimInstance->Montage_IsActive(FallDownMontage))
		{
			AnimInstance->Montage_SetPosition(FallDownMontage, DeathPoseTime);
			AnimInstance->Montage_Pause(FallDownMontage);
		}
	}
}

void ALostArkCharacter::UpdateVitalsHUD()
{
	if (IsValid(LostArkHUD))
	{
		LostArkHUD->UpdatePlayerVitals(
			maxHP > 0.f ? currentHP / maxHP : 0.f,
			maxMP > 0.f ? currentMP / maxMP : 0.f);
	}
}
