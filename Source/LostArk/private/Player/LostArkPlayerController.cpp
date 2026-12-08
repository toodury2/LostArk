// Fill out your copyright notice in the Description page of Project Settings.


#include "Player/LostArkPlayerController.h"

#include "Blueprint/AIBlueprintHelperLibrary.h"
#include "Blueprint/UserWidget.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"	

#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

#include "Player/LostArkCharacter.h"
#include "Monster/BaseMonster.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "Navigation/PathFollowingComponent.h"

ALostArkPlayerController::ALostArkPlayerController()
{
	// 플레이어 컨트롤러의 기본 커서와 마우스 이벤트를 설정한다.
    bShowMouseCursor = true;
    bEnableClickEvents = true;
    bEnableMouseOverEvents = true;
	DefaultMouseCursor = EMouseCursor::Default;
}

void ALostArkPlayerController::BeginPlay()
{
    Super::BeginPlay();

	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;

	SetShowMouseCursor(true);

	CurrentMouseCursor = EMouseCursor::Default;

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

    if (ULocalPlayer* LocalPlayer = GetLocalPlayer())
    {
        if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
            LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
        {
            if (IsValid(IMC_LostArk))
            {
                Subsystem->AddMappingContext(IMC_LostArk, 0);
            }
        }
    }
	// 에디터에서 정한 시작 대기 시간 동안 이동과 슬라이딩을 잠근다.
	LockMove(StartDelay);
}

void ALostArkPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	// 개발용 아덴 충전 키를 유지한다.
	if (IsValid(InputComponent))
	{
		InputComponent->BindKey(EKeys::X, IE_Pressed, this, &ALostArkPlayerController::OnFillIdentityGauge);
	}
#endif

	if (UEnhancedInputComponent* EnhancedInput =
		Cast<UEnhancedInputComponent>(InputComponent))
	{
		EnhancedInput->BindAction(ia_RightClick, ETriggerEvent::Triggered, this, &ALostArkPlayerController::Move);
		EnhancedInput->BindAction(ia_MouseWheel, ETriggerEvent::Triggered, this, &ALostArkPlayerController::Zoom);
		EnhancedInput->BindAction(ia_LeftClick, ETriggerEvent::Triggered, this, &ALostArkPlayerController::OnLeftClick);
		EnhancedInput->BindAction(ia_Bomb, ETriggerEvent::Started, this, &ALostArkPlayerController::OnBomb
		);

		// Pressed 트리거가 발생한 프레임에만 기존 핸들러를 호출한다.
		if (IsValid(SlideInputAction))
		{
			EnhancedInput->BindAction(SlideInputAction.Get(), ETriggerEvent::Triggered, this, &ALostArkPlayerController::OnSlide);
		}
		if (IsValid(GrenadeInputAction))
		{
			EnhancedInput->BindAction(GrenadeInputAction.Get(), ETriggerEvent::Triggered, this, &ALostArkPlayerController::OnGrenade);
		}
		if (IsValid(IdentityInputAction))
		{
			EnhancedInput->BindAction(IdentityInputAction.Get(), ETriggerEvent::Triggered, this, &ALostArkPlayerController::OnPersonalSkill);
		}
		if (IsValid(AutoMoveInputAction))
		{
			EnhancedInput->BindAction(AutoMoveInputAction.Get(), ETriggerEvent::Triggered, this, &ALostArkPlayerController::ToggleAutoMove);
		}
	}
}

bool ALostArkPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	if ((Params.Event == IE_Pressed || Params.Event == IE_DoubleClick) && IsAutoMoveActive())
	{
		// 자동 이동 액션에 현재 매핑된 키는 토글 핸들러가 취소 여부를 결정한다.
		const ULocalPlayer* LocalPlayer = GetLocalPlayer();
		const UEnhancedInputLocalPlayerSubsystem* Subsystem =
			LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
		if (!IsValid(Subsystem) || !IsValid(AutoMoveInputAction)
			|| !Subsystem->QueryKeysMappedToAction(AutoMoveInputAction.Get()).Contains(Params.Key.GetVirtualKey()))
		{
			CancelCurrentMove();
		}
	}

	return Super::InputKey(Params);
}

bool ALostArkPlayerController::IsAutoMoveActive() const
{
	if (!AutoMoveRequestId.IsValid())
	{
		return false;
	}

	const UPathFollowingComponent* PathFollowing = FindComponentByClass<UPathFollowingComponent>();
	return IsValid(PathFollowing) && PathFollowing->GetStatus() != EPathFollowingStatus::Idle
		&& PathFollowing->GetCurrentRequestId() == AutoMoveRequestId;
}

void ALostArkPlayerController::ToggleAutoMove()
{
	if (IsAutoMoveActive())
	{
		CancelCurrentMove();
		return;
	}

	const ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(GetPawn());
	FVector Destination;
	if (!bCanMove || !IsValid(PlayerCharacter) || PlayerCharacter->IsActionLocked()
		|| PlayerCharacter->IsMovementLocked() || !GetMouseWorldLocation(Destination))
	{
		return;
	}

	// 누른 순간의 커서 지점으로 경로를 한 번만 요청한다.
	UAIBlueprintHelperLibrary::SimpleMoveToLocation(this, Destination);
	const UPathFollowingComponent* PathFollowing = FindComponentByClass<UPathFollowingComponent>();
	if (IsValid(PathFollowing) && PathFollowing->GetStatus() != EPathFollowingStatus::Idle)
	{
		AutoMoveRequestId = PathFollowing->GetCurrentRequestId();
	}
}

// 유효한 양수 시간에만 타이머를 등록해 0초 설정에서도 잠금이 남지 않게 한다.
void ALostArkPlayerController::LockMove(float Duration)
{
	GetWorldTimerManager().ClearTimer(MoveLockTimerHandle);
	bCanMove = !FMath::IsFinite(Duration) || Duration <= 0.f;
	if (bCanMove) { return; }
	CancelCurrentMove();
	GetWorldTimerManager().SetTimer(MoveLockTimerHandle, this,
		&ALostArkPlayerController::UnlockMove, Duration, false);
}

void ALostArkPlayerController::UnlockMove()
{
	bCanMove = true;
}

bool ALostArkPlayerController::ShowGameOver(TSubclassOf<UUserWidget> WidgetClass)
{
	if (IsValid(GameOverWidget))
	{
		return true;
	}
	if (!GetLocalPlayer() || !WidgetClass)
	{
		return false;
	}

	GameOverWidget = CreateWidget<UUserWidget>(this, WidgetClass);
	if (!IsValid(GameOverWidget))
	{
		return false;
	}

	GameOverWidget->AddToViewport(GameOverZOrder);
	SetShowMouseCursor(true);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(GameOverWidget->TakeWidget());
	SetInputMode(InputMode);
	return true;
}

void ALostArkPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(GameOverWidget))
	{
		GameOverWidget->RemoveFromParent();
		GameOverWidget = nullptr;
	}
	GetWorldTimerManager().ClearTimer(MoveLockTimerHandle);
	Super::EndPlay(EndPlayReason);
}

bool ALostArkPlayerController::GetMouseWorldLocation(FVector& OutLocation)
{
	FHitResult Hit;
	bool bHit = GetHitResultUnderCursor(ECC_Visibility, false, Hit);

	if (!bHit)
	{
		return false;
	}

	OutLocation = Hit.ImpactPoint;
	return true;
}

void ALostArkPlayerController::OnLeftClick(const FInputActionValue& InputValue)
{
	ALostArkCharacter* PlayerCharacter =
		Cast<ALostArkCharacter>(GetPawn());

	if (!PlayerCharacter)
	{
		return;
	}

	// 행동이나 이동이 잠겨 있으면 좌클릭 기본 공격을 막는다.
	if (PlayerCharacter->IsActionLocked() || PlayerCharacter->IsMovementLocked())
	{
		UE_LOG(LogTemp, Log, TEXT("Basic attack blocked by an action or movement lock."));
		return;
	}
	
	FHitResult Hit;
	FVector2D CursorPosition;
	if (!GetMousePosition(CursorPosition.X, CursorPosition.Y))
	{
		return;
	}

	// 근접한 몬스터를 조준할 때 플레이어 자신이 조준선을 가리지 않도록 한다.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BasicAttackTarget), false, PlayerCharacter);
	if (!GetHitResultAtScreenPosition(CursorPosition, ECC_Visibility, Query, Hit))
	{
		return;
	}

	if (!Hit.bBlockingHit)
	{
		return;
	}

	CancelCurrentMove();

	FVector Direction =
		Hit.ImpactPoint - PlayerCharacter->GetActorLocation();

	Direction.Z = 0.f;

	if (!Direction.IsNearlyZero())
	{
		PlayerCharacter->SetActorRotation(
			Direction.Rotation()
		);
	}

	if (ALostArkCharacter* AttackingCharacter = Cast<ALostArkCharacter>(GetCharacter()))
	{
		AttackingCharacter->Attack(Hit);
	}
}

void ALostArkPlayerController::Move(const FInputActionValue& InputValue)
{
	if (!bCanMove || IsAutoMoveActive()) { return; }
	UE_LOG(LogTemp, Log,
		TEXT("Move input / Value=%f"),
		InputValue.Get<float>());

	ALostArkCharacter* PlayerCharacter =
		Cast<ALostArkCharacter>(GetPawn());

	if (!PlayerCharacter)
	{
		return;
	}

	UE_LOG(
		LogTemp,
		Log,
		TEXT("Move input state / MovementLocked=%d / ActionLocked=%d"),
		PlayerCharacter->IsMovementLocked(),
		PlayerCharacter->IsActionLocked()
	);

	if (PlayerCharacter->IsMovementLocked())
	{
		return;
	}

	if (PlayerCharacter->IsActionLocked())
	{
		return;
	}

	const float AxisValue = InputValue.Get<float>();

	if (AxisValue <= 0.f)
	{
		return;
	}

	FHitResult Hit;

	if (!GetHitResultUnderCursor(ECC_Visibility, false, Hit))
	{
		return;
	}

	if (!Hit.bBlockingHit)
	{
		return;
	}

	if (MoveClickEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			GetWorld(),
			MoveClickEffect,
			Hit.ImpactPoint
		);
	}

	UE_LOG(
		LogTemp,
		Log,
		TEXT("Requesting movement to %s."),
		*Hit.ImpactPoint.ToString()
	);

	UAIBlueprintHelperLibrary::SimpleMoveToLocation(
		this,
		Hit.ImpactPoint
	);
}

void ALostArkPlayerController::Zoom(const FInputActionValue& inputValue)
{
	if (ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(GetCharacter()); IsValid(PlayerCharacter))
	{
		PlayerCharacter->ApplyCameraZoomInput(inputValue.Get<float>());
	}
}

void ALostArkPlayerController::OnBomb()
{
	UE_LOG(LogTemp, Log, TEXT("Bomb input received."));

	ALostArkCharacter* LostArkCharacter =
		Cast<ALostArkCharacter>(GetPawn());

	if (!LostArkCharacter)
	{
		return;
	}

	// 행동이 잠겨 있으면 폭탄 입력을 처리하지 않는다.
	if (LostArkCharacter->IsActionLocked())
	{
		UE_LOG(LogTemp, Log, TEXT("Bomb input blocked by an action lock."));
		return;
	}

	// 폭탄을 다시 사용할 수 있을 때까지 숫자 1 입력을 막는다.
	if (!LostArkCharacter->CanBomb())
	{
		UE_LOG(LogTemp, Log, TEXT("Bomb input blocked during cooldown."));
		return;
	}

	FHitResult Hit;

	if (!GetBombHitUnderCursor(Hit))
	{
		return;
	}

	if (!Hit.bBlockingHit)
	{
		return;
	}

	CancelCurrentMove();

	LostArkCharacter->BombAttack(Hit);
}

void ALostArkPlayerController::OnGrenade()
{
	if (ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(GetPawn()); IsValid(PlayerCharacter))
	{
		FHitResult Hit;
		if (PlayerCharacter->CanGrenade() && GetBombHitUnderCursor(Hit))
		{
			PlayerCharacter->GrenadeAttack(Hit);
		}
	}
}

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
void ALostArkPlayerController::OnFillIdentityGauge()
{
	ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(GetPawn());
	if (IsValid(PlayerCharacter) && !PlayerCharacter->IsDead())
	{
		PlayerCharacter->FillIdentityGaugeForTesting();
	}
}
#endif

void ALostArkPlayerController::OnPersonalSkill()
{
	if (ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(GetPawn()); IsValid(PlayerCharacter))
	{
		// 기존 범위 스킬 조준을 재사용해 몬스터 위에 커서가 있어도 충격파를 지면에 놓는다.
		FHitResult Hit;
		if (GetBombHitUnderCursor(Hit) && Hit.bBlockingHit && Hit.ImpactNormal.Z >= 0.5f
			&& !Cast<APawn>(Hit.GetActor()))
		{
			PlayerCharacter->Skill_Character_Personal(Hit.ImpactPoint);
		}
	}
}

void ALostArkPlayerController::CancelCurrentMove()
{
	AutoMoveRequestId = FAIRequestID::InvalidRequest;
	StopMovement();
}

// 시작 대기가 끝난 뒤 캐릭터에 슬라이딩을 요청한다.
void ALostArkPlayerController::OnSlide()
{
	if (!bCanMove) { return; }
	if (ALostArkCharacter* SlidingCharacter = Cast<ALostArkCharacter>(GetPawn()); IsValid(SlidingCharacter))
	{
		SlidingCharacter->Slide();
	}
}


bool ALostArkPlayerController::GetBombHitUnderCursor(FHitResult& OutHit) const
{
	float MouseX = 0.f, MouseY = 0.f;
	FVector Start, Direction;
	return GetMousePosition(MouseX, MouseY) &&
		DeprojectScreenPositionToWorld(MouseX, MouseY, Start, Direction) &&
		GetBombHitFromRay(Start, Start + Direction * HitResultTraceDistance, OutHit);
}


bool ALostArkPlayerController::GetBombHitFromRay(const FVector& TraceStart, const FVector& TraceEnd, FHitResult& OutHit) const
{
	UWorld* World = GetWorld();
	if (!IsValid(World)) { return false; }
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BombTarget), false, GetPawn());
	const bool bWorldHit = World->LineTraceSingleByChannel(OutHit, TraceStart, TraceEnd, ECC_Visibility, Query);
	float ClosestDistance = bWorldHit ? OutHit.Distance : FVector::Distance(TraceStart, TraceEnd);
	FCollisionObjectQueryParams Pawns;
	Pawns.AddObjectTypesToQuery(ECC_Pawn);
	TArray<FHitResult> PawnHits;
	World->LineTraceMultiByObjectType(PawnHits, TraceStart, TraceEnd, Pawns, Query);
	ABaseMonster* Target = nullptr;
	for (const FHitResult& Hit : PawnHits)
	{
		ABaseMonster* Monster = Cast<ABaseMonster>(Hit.GetActor());
		// 벽 뒤의 몬스터나 사망한 몬스터는 새 표적으로 선택하지 않는다.
		if (IsValid(Monster) && !Monster->bIsDead && Hit.Distance <= ClosestDistance)
		{
			ClosestDistance = Hit.Distance;
			Target = Monster;
			OutHit = Hit;
		}
	}
	if (!IsValid(Target)) { return bWorldHit; }

	// 몬스터를 우선 표적으로 삼고 월드의 바닥 충돌점으로 조준 위치를 보정한다.
	const UCapsuleComponent* Capsule = Target->GetCapsuleComponent();
	if (IsValid(Capsule))
	{
		FCollisionQueryParams GroundQuery(Query);
		GroundQuery.AddIgnoredActor(Target);
		const FVector GroundStart = Target->GetActorLocation();
		FHitResult GroundHit;
		if (World->LineTraceSingleByChannel(GroundHit, GroundStart,
			GroundStart - FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight() + 100.f), ECC_Visibility, GroundQuery) &&
			GroundHit.ImpactNormal.Z >= 0.5f && !Cast<APawn>(GroundHit.GetActor()))
		{
			OutHit = GroundHit;
		}
	}
	return true;
}
