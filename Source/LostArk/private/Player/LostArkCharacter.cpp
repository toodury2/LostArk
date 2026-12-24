// Copyright Epic Games, Inc. All Rights Reserved.

#include "Player/LostArkCharacter.h"
#include "Skill/SkillComponent.h"
#include "Skill/BombSkill.h"
#include "Skill/GrenadeSkill.h"
#include "Skill/RapidFireSkill.h"
#include "Skill/IdentitySkill.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Combat/CombatComponent.h"
#include "TimerManager.h"
#include "NavigationSystem.h"
#include "Player/LostArkPlayerController.h"

#include "UObject/ConstructorHelpers.h"

#include "Camera/CameraComponent.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"

#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"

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

#include "Kismet/GameplayStatics.h"

ALostArkCharacter::ALostArkCharacter()
{
	SkillComponent = CreateDefaultSubobject<USkillComponent>(TEXT("SkillComponent"));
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


void ALostArkCharacter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// 컴포넌트 템플릿의 리더 참조는 인스턴스에 유지되지 않아 생성 후 직접 연결한다.
	USkeletalMeshComponent* Leader = GetMesh();
	if (!IsValid(Leader)) { return; }

	// 소켓 변경 중 자식 목록이 바뀔 수 있으므로 직계 자식만 복사한다.
	TArray<USceneComponent*> Parts;
	Leader->GetChildrenComponents(false, Parts);
	for (USceneComponent* Part : Parts)
	{
		if (!IsValid(Part)) { continue; }
		if (USkeletalMeshComponent* Follower = Cast<USkeletalMeshComponent>(Part))
		{
			if (Follower->ComponentHasTag(TEXT("PlayerLeaderPose")))
			{
				Follower->SetLeaderPoseComponent(Leader);
			}
			continue;
		}

		// 기존 GunProp은 그대로 두고 태그가 있는 장식만 에디터 상대 변환으로 부착한다.
		if (!Part->IsA<UStaticMeshComponent>()) { continue; }
		for (const FName& Tag : Part->ComponentTags)
		{
			FString Socket = Tag.ToString();
			if (!Socket.RemoveFromStart(TEXT("PlayerSocket.")) || Socket.IsEmpty()) { continue; }
			const FName SocketName(*Socket);
			if (Leader->DoesSocketExist(SocketName) && Part->GetAttachSocketName() != SocketName)
			{
				Part->AttachToComponent(Leader, FAttachmentTransformRules::KeepRelativeTransform, SocketName);
			}
			break;
		}
	}
}

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
// 공격과 투사체는 유지하고 각 스킬의 만료 처리로 사용 상태와 HUD를 함께 갱신한다.
void ALostArkCharacter::ResetSkillCooldownsForTesting()
{
	if (IsValid(SkillComponent)) { SkillComponent->ResetSkillCooldownsForTesting(); }
}
#endif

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

	// 블루프린트 BeginPlay에서 스킬을 요청하기 전에 개별 인스턴스를 만든다.
	if (IsValid(SkillComponent))
	{
		SkillComponent->RegisterSkill(UBombSkill::StaticClass());
		SkillComponent->RegisterSkill(UGrenadeSkill::StaticClass());
		SkillComponent->RegisterSkill(URapidFireSkill::StaticClass());
		SkillComponent->RegisterSkill(UIdentitySkill::StaticClass());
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
	
	// 투척과 반동은 기존 Tick의 슬라이딩 처리 직전에 같은 순서로 갱신한다.
	if (IsValid(SkillComponent))
	{
		if (auto* Grenade = SkillComponent->FindSkill<UGrenadeSkill>()) { Grenade->UpdateGrenadeFlight(DeltaSeconds); }
		if (auto* Bomb = SkillComponent->FindSkill<UBombSkill>(); Bomb && Bomb->IsRecoiling() && DeltaSeconds > 0.f)
		{
			Bomb->UpdateBombRecoil(DeltaSeconds);
		}
	}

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
	if (IsValid(LostArkHUD) && IsValid(SkillComponent) && SkillComponent->IsOnCooldown(URapidFireSkill::StaticClass()))
	{
		LostArkHUD->UpdateRapidFireCooldown(GetRapidFireCooldownPercent());
	}
	if (IsValid(LostArkHUD) && IsValid(SkillComponent) && SkillComponent->IsOnCooldown(UGrenadeSkill::StaticClass()))
	{
		LostArkHUD->UpdateGrenadeCooldown(GetGrenadeCooldownPercent());
	}
	if (IsValid(LostArkHUD) && !CanBomb())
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
	if (IsValid(SkillComponent))
	{
		if (auto* Rapid = SkillComponent->FindSkill<URapidFireSkill>(); Rapid && Rapid->IsActive()) { return; }
	}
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
	if (IsValid(SkillComponent)) { SkillComponent->ShutdownSkills(); }
	RemoveHUD();
	DamageShakeRemaining = 0.f;
	UpdateDamageShake(0.f);
	GetWorldTimerManager().ClearTimer(MovementLockTimerHandle);
	GetWorldTimerManager().ClearTimer(ActionLockTimerHandle);
	GetWorldTimerManager().ClearTimer(DeathPoseTimerHandle);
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

void ALostArkCharacter::DieProcess()
{
	bIsDead = true;
	if (IsValid(SkillComponent)) { SkillComponent->OnOwnerDeath(); }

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

// 스킬 객체는 컴포넌트가 보유하며 캐릭터는 기존 입력과 애니메이션 진입점을 유지한다.
USkillComponent* ALostArkCharacter::GetSkillComponent() const
{
	return IsValid(SkillComponent) ? SkillComponent.Get() : nullptr;
}

UNiagaraSystem* ALostArkCharacter::GetIdentitySkillEffect() const
{
	return IdentitySkillEffect.Get();
}

UStaticMeshComponent* ALostArkCharacter::GetGrenadeProp() const
{
	return GrenadeProp.Get();
}

UNiagaraComponent* ALostArkCharacter::GetActiveRapidFireEffect() const
{
	return ActiveRapidFireEffect.Get();
}

void ALostArkCharacter::SetActiveRapidFireEffect(UNiagaraComponent* Effect)
{
	ActiveRapidFireEffect = Effect;
}

// 폭탄과 수류탄의 행동 잠금 타이머는 이동 잠금과 독립적으로 만료된다.
void ALostArkCharacter::LockActionForDuration(float Duration)
{
	bActionLocked = true;
	GetWorldTimerManager().SetTimer(ActionLockTimerHandle, this, &ALostArkCharacter::UnlockAction, Duration, false);
}

bool ALostArkCharacter::CanStartChannel() const
{
	const auto* Bomb = GetSkillComponent() ? SkillComponent->FindSkill<UBombSkill>() : nullptr;
	return !bIsDead && !bActionLocked && !bMovementLocked && !bSliding
		&& (!Bomb || (!Bomb->HasPendingHit() && !Bomb->IsRecoiling()));
}

void ALostArkCharacter::BeginChannelLock()
{
	bActionLocked = true;
	bMovementLocked = true;
	if (IsValid(GetController())) { GetController()->StopMovement(); }
	if (UCharacterMovementComponent* Movement = GetCharacterMovement(); IsValid(Movement))
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
}

void ALostArkCharacter::EndChannelLock()
{
	if (bIsDead || IsActorBeingDestroyed()) { return; }
	UnlockAction();
	// 연사 도중 별도 경직이 들어왔다면 해당 타이머가 이동을 복구한다.
	if (!GetWorldTimerManager().IsTimerActive(MovementLockTimerHandle)) { EnableMovement(); }
}

// 기존 도구가 확인하는 CanBomb은 재사용 대기만 나타낸다.
bool ALostArkCharacter::CanBomb() const
{
	return !GetSkillComponent() || !SkillComponent->IsOnCooldown(UBombSkill::StaticClass());
}

void ALostArkCharacter::BombAttack(const FHitResult& Point)
{
	if (Point.bBlockingHit && GetSkillComponent()) { SkillComponent->Execute(UBombSkill::StaticClass(), Point.ImpactPoint); }
}

void ALostArkCharacter::BombHit()
{
	if (auto* Bomb = GetSkillComponent() ? SkillComponent->FindSkill<UBombSkill>() : nullptr) { Bomb->BombHit(); }
}

bool ALostArkCharacter::IsBombRecoiling() const
{
	const auto* Bomb = GetSkillComponent() ? SkillComponent->FindSkill<UBombSkill>() : nullptr;
	return Bomb && Bomb->IsRecoiling();
}

float ALostArkCharacter::GetBombRecoilProgress() const
{
	const auto* Bomb = GetSkillComponent() ? SkillComponent->FindSkill<UBombSkill>() : nullptr;
	return Bomb ? Bomb->GetRecoilProgress() : 0.f;
}

void ALostArkCharacter::StopBombRecoil()
{
	if (auto* Bomb = GetSkillComponent() ? SkillComponent->FindSkill<UBombSkill>() : nullptr) { Bomb->StopBombRecoil(); }
}

bool ALostArkCharacter::CanGrenade() const
{
	return GetSkillComponent() && SkillComponent->CanExecute(UGrenadeSkill::StaticClass());
}

void ALostArkCharacter::GrenadeAttack(const FHitResult& Point)
{
	if (Point.bBlockingHit && GetSkillComponent()) { SkillComponent->Execute(UGrenadeSkill::StaticClass(), Point.ImpactPoint); }
}

void ALostArkCharacter::StartRapidFire()
{
	if (GetSkillComponent()) { SkillComponent->Execute(URapidFireSkill::StaticClass()); }
}

void ALostArkCharacter::StopRapidFire()
{
	if (GetSkillComponent()) { SkillComponent->Cancel(URapidFireSkill::StaticClass()); }
}

float ALostArkCharacter::GetRapidFirePoseTime() const
{
	const auto* Rapid = GetSkillComponent() ? SkillComponent->FindSkill<URapidFireSkill>() : nullptr;
	return Rapid ? Rapid->GetRapidFirePoseTime() : -1.f;
}

bool ALostArkCharacter::Skill_Character_Personal(const FVector& ImpactPoint)
{
	return GetSkillComponent() && SkillComponent->Execute(UIdentitySkill::StaticClass(), ImpactPoint);
}

// HUD 재부착과 일반 갱신 모두 스킬의 단일 타이머를 조회한다.
float ALostArkCharacter::GetBombCooldownPercent()
{
	return GetSkillComponent() ? SkillComponent->GetCooldownPercent(UBombSkill::StaticClass()) : 0.f;
}

float ALostArkCharacter::GetGrenadeCooldownPercent()
{
	return GetSkillComponent() ? SkillComponent->GetCooldownPercent(UGrenadeSkill::StaticClass()) : 0.f;
}

float ALostArkCharacter::GetRapidFireCooldownPercent() const
{
	return GetSkillComponent() ? SkillComponent->GetCooldownPercent(URapidFireSkill::StaticClass()) : 0.f;
}
