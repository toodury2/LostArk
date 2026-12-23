// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"

class UInputMappingContext;
class UInputAction;
class UNiagaraSystem;
class UUserWidget;

#include "LostArkPlayerController.generated.h"

/**
 * 
 */

UCLASS()
class LOSTARK_API ALostArkPlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:
	ALostArkPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	// 레벨에 지정된 결과 화면을 로컬 플레이어에게 표시한다.
	bool ShowGameOver(TSubclassOf<UUserWidget> WidgetClass);

	FORCEINLINE UInputMappingContext* GetIMC() const { return IMC_LostArk; }

	// Input System
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	UInputMappingContext* IMC_LostArk;
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	UInputAction* ia_LeftClick;
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	UInputAction* ia_RightClick;
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	UInputAction* ia_MouseWheel;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* ia_Bomb;
	// RapidFire 입력 액션
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input",
		meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> RapidFireAction;

	// RapidFire 입력 시작
	void OnRapidFireStarted();

	// RapidFire 입력 종료
	void OnRapidFireStopped();

	// 기존 플레이 입력과 같은 IMC에서 지정하는 일회성 입력 액션이다.
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> SlideInputAction = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> GrenadeInputAction = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> IdentityInputAction = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> AutoMoveInputAction = nullptr;

	UPROPERTY(EditAnywhere, Category = "Move")
	UNiagaraSystem* MoveClickEffect = nullptr;
	
	// 시작 후 이동과 슬라이딩을 기다리는 시간. 0초이면 즉시 허용한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move", meta = (ClampMin = "0.0", Units = "s"))
	float StartDelay = 1.f;

	// 기존 Blueprint 참조와 저장값의 확인 및 이전을 위해 남겨 둔 설정이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Zoom", meta = (ClampMin = "0", Units = "cm", AdvancedDisplay, ToolTip = "이전 설정 확인용입니다. 실제 최소 길이는 캐릭터의 Camera Arm Min Length에서 지정합니다."))
	float WheelZoomMinLength = 500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Zoom", meta = (ClampMin = "0", Units = "cm", AdvancedDisplay, ToolTip = "이전 설정 확인용입니다. 실제 최대 길이는 캐릭터의 Camera Arm Max Length에서 지정합니다."))
	float WheelZoomMaxLength = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Zoom", meta = (ClampMin = "0", Units = "cm", AdvancedDisplay, ToolTip = "이전 설정 확인용입니다. 실제 휠 간격은 캐릭터의 Camera Arm Zoom Step에서 지정합니다."))
	float WheelZoomStep = 100.f;
	void OnLeftClick(const FInputActionValue& InputValue);

public:

	bool GetMouseWorldLocation(FVector& OutLocation);

	void Zoom(const FInputActionValue& inputValue);

	void Move(const struct FInputActionValue& inputValue);
	void OnBomb();
	// 숫자 2로 커서 위치에 Grenade를 사용한다.
	void OnGrenade();
	// Z 입력으로 플레이어의 아이덴티티 스킬 사용을 요청한다.
	void OnPersonalSkill();
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	// X 입력으로 현재 조종 중인 캐릭터의 아이덴티티 게이지를 충전한다.
	void OnFillIdentityGauge();
#endif
	// Bomb 조준은 Visibility를 무시하는 몬스터도 찾고, 앞을 막는 벽은 유지한다.
	UFUNCTION(BlueprintCallable, Category = "Bomb|Targeting")
	bool GetBombHitFromRay(const FVector& TraceStart, const FVector& TraceEnd, FHitResult& OutHit) const;
	// 스페이스바 입력으로 마우스 방향 슬라이딩을 요청한다.
	void OnSlide();

private:
	// 결과 화면의 뷰포트 레이어와 표시 중인 인스턴스다.
	UPROPERTY(EditDefaultsOnly, Category = "UI|GameOver")
	int32 GameOverZOrder = 100;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> GameOverWidget;

	// T 토글 상태는 경로가 끝나도 유지하며, 활성 중에만 커서 목적지를 확인한다.
	FTimerHandle AutoMoveTimerHandle;
	TOptional<FVector> LastAutoMoveDestination;
	void ToggleAutoMove();
	void UpdateAutoMove();

	// 시작 대기 중에만 사용하는 이동 잠금과 해제 타이머.
	bool bCanMove = true;
	FTimerHandle MoveLockTimerHandle;
	void LockMove(float Duration);
	void UnlockMove();

	void CancelCurrentMove();
	// 실제 커서와 자동 검증이 같은 Bomb 표적 판정 경로를 사용한다.
	bool GetBombHitUnderCursor(FHitResult& OutHit) const;
};
