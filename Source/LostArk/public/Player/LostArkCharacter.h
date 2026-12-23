// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/DamageType.h"
#include "InputActionValue.h"

#include "LostArkCharacter.generated.h"

class UCombatComponent;
class ALostArkPlayerController;
class UNiagaraSystem;
class UParticleSystem;
class UParticleSystemComponent;
class UUserWidget;
class UWidget;
class ULocalPlayer;
class ULostArkHUD;
class UAnimMontage;
class UAnimSequence;
class UInputMappingContext;
class UTextureRenderTarget2D;
class USceneCaptureComponent2D;
class UCameraComponent;
class USpringArmComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class ABombExplosionCloud;

// Z 아이덴티티 스킬의 직접 피해를 다른 공격과 구분한다.
UCLASS()
class LOSTARK_API UIdentitySkillDamageType : public UDamageType
{
	GENERATED_BODY()
};

UCLASS(Blueprintable)
class LOSTARK_API ALostArkCharacter : public ACharacter

{	
	GENERATED_BODY()

public:
	ALostArkCharacter();

	virtual void BeginPlay() override;
	virtual void NotifyControllerChanged() override;
	virtual void PawnClientRestart() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	FORCEINLINE USpringArmComponent* GetCameraBoom() const
	{
		return CameraBoom;
	}

	void SetCameraArmLength(float Length);

	// 휠 입력을 현재 암 길이의 변화량으로 변환한다.
	void ApplyCameraZoomInput(float AxisValue);

	// 휠 입력과 직접 길이 요청에 적용하는 공통 줌 범위다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Zoom", meta = (ClampMin = "0", Units = "cm", ToolTip = "줌 요청으로 설정할 수 있는 최소 SpringArm 길이입니다."))
	float CameraArmMinLength = 500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Zoom", meta = (ClampMin = "0", Units = "cm", ToolTip = "줌 요청으로 설정할 수 있는 최대 SpringArm 길이입니다. 최소 길이보다 작으면 최소 길이를 적용합니다."))
	float CameraArmMaxLength = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Zoom", meta = (ClampMin = "0", Units = "cm", ToolTip = "휠 입력 한 단위당 변하는 SpringArm 길이입니다. 0이면 휠 줌을 사용하지 않습니다."))
	float CameraArmZoomStep = 100.f;

	// 오른손 본을 따라가는 장식용 총. 메시와 손잡이 보정값은 Blueprint에서 편집한다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Equipment")
	TObjectPtr<UStaticMeshComponent> GunProp;

	// 소서리스 애님 클래스가 사용할 반복 모션은 에디터에서 연결한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Locomotion")
	TObjectPtr<UAnimSequence> IdleAnimation = nullptr;

	// 기존 이동 속도는 유지하고 실제 속도에 따라 이 모션의 재생 속도만 조절한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Locomotion")
	TObjectPtr<UAnimSequence> WalkAnimation = nullptr;

	// 게임 시작 시 웅크린 착지 자세에서 일어나며, 미지정이면 기존 시작 동작을 유지한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Startup")
	TObjectPtr<UAnimSequence> StartupAnimation = nullptr;

	// 걷기 애니메이션이 1배속으로 재생되는 기준 속도(cm/s).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Locomotion", meta = (ClampMin = "1.0", Units = "cm/s"))
	float WalkAnimationSpeed = 180.f;

	// 진행 중인 공격/스킬/슬라이드를 방해하지 않는 짧은 피격 연출.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Reaction")
	TObjectPtr<UAnimMontage> HitMontage = nullptr;

	// 넘어짐 연출에 사용하며, 명시적 넘어짐은 전체 몽타주를 재생하고 사망 시에는 중간 자세에서 멈춘다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Reaction")
	TObjectPtr<UAnimMontage> FallDownMontage = nullptr;

	// 행동과 이동이 잠겨 있지 않으면 넘어짐 몽타주를 재생하고, 재생 시간 동안 이동을 잠근다.
	UFUNCTION(BlueprintCallable, Category = "Animation|Reaction")
	void PlayFallDownMotion();

public:
	// 좌클릭으로 지정한 지점에서 기본 공격을 실행한다.
	void Attack(const FHitResult& Point);

	// 숫자 1 입력으로 폭탄 공격을 요청한다.
	void BombAttack(const FHitResult& Point);

	// BombGun 마나 소모량
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bomb",
		meta = (ClampMin = "0.0"))
	float BombMPCost = 20.f;
	
	// 수류탄 사용 가능 여부를 확인한다.
	bool CanGrenade() const;
	// 조준 지점을 향한 수류탄 투척을 시작한다.
	void GrenadeAttack(const FHitResult& Point);
	
	// Grenade 마나 소모량
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade",
		meta = (ClampMin = "0.0"))
	float GrenadeMPCost = 30.f;
	
	// 마우스 방향으로 슬라이딩하며 장애물과 이동 가능 영역 경계에서 멈춘다.
	UFUNCTION(BlueprintCallable, Category = "Slide")
	void Slide();

	// 장애물이 없을 때 이동할 거리(cm).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide", meta = (ClampMin = "0.0", Units = "cm"))
	float SlideDistance = 500.f;

	// 슬라이딩 이동에 걸리는 시간(초).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide", meta = (ClampMin = "0.01", Units = "s"))
	float SlideDuration = 0.4f;

	// 이동은 코드가 담당하므로 루트 이동이 없는 슬라이딩 Montage를 지정한다.
	UPROPERTY(EditAnywhere, Category = "Slide")
	TObjectPtr<UAnimMontage> SlideMontage = nullptr;

	// Bomb 사용 가능 여부
	bool CanBomb() const
	{
		return bCanBomb;
	}

	// 이동 입력이 잠겨 있는지 확인한다.
	bool IsMovementLocked() const
	{
		return bMovementLocked;
	}


private:
	/*** Camera ***/

	UPROPERTY(
		VisibleAnywhere,
		BlueprintReadOnly,
		Category = Camera,
		meta = (AllowPrivateAccess = "true")
	)
	UCameraComponent* TopDownCameraComponent;

	UPROPERTY(
		VisibleAnywhere,
		BlueprintReadOnly,
		Category = Camera,
		meta = (AllowPrivateAccess = "true")
	)
	USpringArmComponent* CameraBoom;


private:
	/*** Player Input ***/

	ALostArkPlayerController* PlayerController = nullptr;
	UInputMappingContext* IMC = nullptr;


public:
	/*** UI ***/

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<ULostArkHUD> LostArkHUDClass;

	UPROPERTY(
		BlueprintReadOnly,
		Category = "UI",
		meta = (AllowPrivateAccess = "true")
	)
	ULostArkHUD* LostArkHUD = nullptr;


public:
	/*** Minimap ***/

	UPROPERTY(VisibleAnywhere)
	USceneCaptureComponent2D* MinimapCapture;

public:
	/*** Status ***/

	FORCEINLINE float GetCurrentHP() const
	{
		return currentHP;
	}

	// 피격 시 메시가 좌우로 흔들리는 최대 변위(cm)다. 0이면 흔들림을 끈다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damaged", meta = (ClampMin = "0.0", Units = "cm"))
	float DamageShakeStrength = 12.f;

	void SetHP(float HP);
	void SetMP(float MP);

	// 아이덴티티 자원은 정해진 최대치 안에서만 변경된다.
	UFUNCTION(BlueprintCallable, Category = "Stats|Identity")
	void SetIdentityGauge(float Value);

	UFUNCTION(BlueprintCallable, Category = "Stats|Identity")
	void AddIdentityGauge(float Amount);

	// 몬스터 한 마리의 처치 몫만큼 아이덴티티를 충전한다.
	void ChargeIdentityFromMonster();

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	// 테스트 입력으로 아이덴티티 게이지를 설정된 최대치까지 충전한다.
	void FillIdentityGaugeForTesting() { SetIdentityGauge(GetEffectiveMaxIdentityGauge()); }
#endif

	UFUNCTION(BlueprintCallable, Category = "Stats|Identity")
	void ResetIdentityGauge();

	UFUNCTION(BlueprintPure, Category = "Stats|Identity")
	bool IsIdentityGaugeFull() const;

	// 몬스터가 추적과 공격을 끝내는 데 사용하는 플레이어 사망 상태다.
	bool IsDead() const { return bIsDead; }

	// 살아 있고 행동할 수 있는 완충 상태에서 지정한 지점에 아이덴티티 스킬을 사용한다.
	bool Skill_Character_Personal(const FVector& ImpactPoint);


private:
	// 아이덴티티 자원의 최대치를 BP 기본값이나 레벨 인스턴스에서 설정한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats|Identity",
		meta = (AllowPrivateAccess = "true", ClampMin = "0.01"))
	float MaxIdentityGauge = 100.f;

	// 에디터 설정을 보존하면서 충전량 계산에 사용할 안전한 최대치를 반환한다.
	float GetEffectiveMaxIdentityGauge() const;

	// 몬스터 한 마리를 처치할 때 충전되는 최대 게이지 대비 백분율이다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skill|Identity",
		meta = (AllowPrivateAccess = "true", ClampMin = "0.0", ClampMax = "100.0", Units = "%"))
	float IdentityChargePercentPerKill = 10.f;

	// Z 충격파가 범위 안의 각 몬스터에 주는 피해량이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Identity",
		meta = (AllowPrivateAccess = "true", ClampMin = "0.0"))
	float IdentitySkillDamage = 100.f;

	// Z 충격파가 커서로 지정한 지점에서 미치는 피해 반경이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Identity",
		meta = (AllowPrivateAccess = "true", ClampMin = "0.0", Units = "cm"))
	float IdentitySkillRadius = 1000.f;

	// Z 스킬이 발동할 때 커서로 지정한 지점에서 재생하는 Niagara 시스템이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Identity",
		meta = (AllowPrivateAccess = "true", DisplayName = "Z Skill Effect"))
	TObjectPtr<UNiagaraSystem> IdentitySkillEffect;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Stats|Identity",
		meta = (AllowPrivateAccess = "true"))
	float CurrentIdentityGauge = 0.f;

	// 최대 HP
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats",
		meta = (AllowPrivateAccess = "true", ClampMin = "1.0"))
	float maxHP = 300.f;

	// 최대 MP
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats",
		meta = (AllowPrivateAccess = "true", ClampMin = "0.0"))
		float maxMP = 100.f;

	// 현재 HP, MP
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Stats", meta = (AllowPrivateAccess = "true"))
	float currentHP = maxHP;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Stats", meta = (AllowPrivateAccess = "true"))
	float currentMP = maxMP;

	// 초당 HP 회복량
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Regeneration",
		meta = (AllowPrivateAccess = "true", ClampMin = "0.0"))
	float regenerateHP = 10.0f;

	// 초당 MP 회복량
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Regeneration",
		meta = (AllowPrivateAccess = "true", ClampMin = "0.0"))
	float regenerateMP = 10.0f;

	// 자원 값이 변경되거나 HUD가 생성되면 표시 비율을 갱신한다.
	void UpdateVitalsHUD();
	// 로컬 소유자가 준비되면 HUD를 연결하고 소유권이 끝나면 정리한다.
	void InitializeHUD();
	void RemoveHUD();
	// 뷰포트 부착 직후 현재 값을 동기화하고, 분리 시 HUD 표시 작업을 정리한다.
	void OnHUDAddedToViewport(UWidget* Widget, ULocalPlayer* LocalPlayer);
	void OnHUDRemovedFromViewport(UWidget* Widget);
	float GetBombCooldownPercent();
	float GetGrenadeCooldownPercent();

	// 연사 종료 시 실제로 등록한 타이머의 남은 비율을 반환한다.
	float GetRapidFireCooldownPercent() const;

	// 게임플레이 타이머가 만료된 프레임에 3번 슬롯을 완전히 복원한다.
	void ResetRapidFireCooldown();

	// 남은 피격 시간에 따라 메시 위치를 갱신한다.
	void UpdateDamageShake(float DeltaSeconds);

	// 피격 후 메시가 흔들리는 시간이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damaged",
		meta = (AllowPrivateAccess = "true", ClampMin = "0.01", Units = "s"))
	float DamageShakeDuration = 0.25f;

	// 피격 흔들림 중 좌우 왕복 횟수다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damaged", meta = (ClampMin = "0", AllowPrivateAccess = "true"))
	float DamageShakeCycles = 3.f;

	float DamageShakeRemaining = 0.f;
	double DamageShakeOffset = 0.0;

	// HP가 0이 된 뒤 사망 연출과 게임 오버를 한 번만 처리한다.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Stats", meta = (AllowPrivateAccess = "true"))
	bool bIsDead = false;
	void DieProcess();

	// 사망 몽타주에서 자세를 고정할 시점이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Reaction",
		meta = (AllowPrivateAccess = "true", ClampMin = "0.01", Units = "s"))
	float DeathPoseTime = 0.65f;
	void HoldDeathPose();
	FTimerHandle DeathPoseTimerHandle;


public:
	// Keep attack tuning on the character for existing Blueprint serialization.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Attack")
	UCombatComponent* CombatComponent;

	/*** Attack ***/

	UPROPERTY(EditAnywhere, Category = "Attack")
	UNiagaraSystem* AttackEffect;

	// 기본 공격에 맞은 대상에게 적용하는 피해량이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0.0"))
	float AttackDamage = 30.f;

	// 기본 공격의 피해 판정 반경이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0.0", Units = "cm"))
	float AttackRadius = 200.f;

	UPROPERTY(EditAnywhere, Category = "Attack")
	UAnimMontage* AttackMontage1;

	UPROPERTY(EditAnywhere, Category = "Attack")
	UAnimMontage* AttackMontage2;

	// 기본 공격 후 이동 잠금 시간이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0.0", Units = "s"))
	float AttackLockDuration = 0.2f;

	int32 AttackCount = 0;


public:
	// 입력 시작 시 사용 조건을 확인하고 첫 발을 즉시 처리한다.
	void StartRapidFire();

	// 입력 해제, 시간 만료, 사망 및 종료 시 연사를 한 번만 정리한다.
	void StopRapidFire();

	// 기본 발사 자세 평가 시점이며 재생하지 않을 때는 음수다.
	float GetRapidFirePoseTime() const;

	// 발사마다 범위 안의 각 몬스터에게 적용할 피해량입니다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RapidFire", meta = (DisplayName = "Damage", ClampMin = "0", ToolTip = "발사마다 범위 안의 각 몬스터에게 적용할 피해량입니다."))
	float RapidFireDamage = 20.0f;

	// 첫 발 이후 발사 간격(초)입니다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RapidFire", meta = (DisplayName = "FireInterval", ClampMin = "0.01", ToolTip = "첫 발 이후 발사 간격(초)입니다."))
	float RapidFireInterval = 0.5f;

	// 플레이어 중심 기준 수평 사거리(cm)입니다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RapidFire", meta = (DisplayName = "AttackRange", ClampMin = "0", ToolTip = "플레이어 중심 기준 수평 사거리(cm)입니다."))
	float RapidFireAttackRange = 800.0f;

	// 전방을 중심으로 한 수평 전체 각도(도)입니다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RapidFire", meta = (DisplayName = "ConeAngle", ClampMin = "0", ClampMax = "360", ToolTip = "전방을 중심으로 한 수평 전체 각도(도)입니다."))
	float RapidFireConeAngle = 60.0f;

	// 한 번 입력으로 연사할 수 있는 최대 시간(초)입니다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RapidFire", meta = (DisplayName = "MaxDuration", ClampMin = "0.01", ToolTip = "한 번 입력으로 연사할 수 있는 최대 시간(초)입니다."))
	float RapidFireMaxDuration = 3.0f;

	// 연사 시작에 한 번만 소모하는 MP입니다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RapidFire", meta = (DisplayName = "MPCost", ClampMin = "0", ToolTip = "연사 시작에 한 번만 소모하는 MP입니다."))
	float RapidFireMPCost = 30.0f;

	// 연사 종료 시 시작하는 재사용 대기시간(초)입니다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RapidFire", meta = (DisplayName = "Cooldown", ClampMin = "0", ToolTip = "연사 종료 시 시작하는 재사용 대기시간(초)입니다."))
	float RapidFireCooldown = 8.0f;

	// 지정하지 않으면 기존 BombGun 몽타주와 플레이어 반동 자세를 사용한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RapidFire", meta = (DisplayName = "AttackMontage", ToolTip = "비워 두면 BombGun 연출을 사용합니다. 교체 시 루트 이동과 공격 알림이 없는 플레이어 몽타주를 지정하세요."))
	TObjectPtr<UAnimMontage> RapidFireAttackMontage = nullptr;

	// 연사 전용 효과는 피해 판정과 같은 원점과 방향을 사용한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RapidFire", meta = (DisplayName = "AttackEffect", ToolTip = "사거리와 전체 각도를 반영할 일회성 파티클입니다. 비우면 기존 총구 효과를 사용합니다."))
	TObjectPtr<UParticleSystem> RapidFireAttackEffect = nullptr;

private:
	// 한 발의 연출과 피해 처리를 같은 시점에 실행한다.
	void ExecuteRapidFire();

	// 발사 시점의 피해 범위를 전달한 뒤 일회성 효과를 시작한다.
	void PlayRapidFireCone();

	// 원본 교체 시에만 임시 템플릿을 다시 준비한다.
	TWeakObjectPtr<UParticleSystem> RapidFireConeSource;
	UPROPERTY(Transient)
	TObjectPtr<UParticleSystem> RapidFireConeTemplate = nullptr;

	// 짧은 발사 간격에서도 이전 효과가 무한히 쌓이지 않도록 추적한다.
	TArray<TWeakObjectPtr<UParticleSystemComponent>> RapidFireEffects;

	// 매 발마다 현재 전방 부채꼴에 있는 살아 있는 몬스터를 찾는다.
	void ApplyRapidFireDamage();

	// 연사가 시작한 인스턴스만 중단한다.
	void StopRapidFireMontage();

	// 연사 중 고정하는 수평 방향과 시간 기준이다.
	bool bRapidFireActive = false;
	FVector RapidFireDirection = FVector::ZeroVector;
	double RapidFireEndTime = 0.0;
	double RapidFireShotTime = 0.0;
	TWeakObjectPtr<UAnimMontage> ActiveRapidFireMontage;
	int32 RapidFireMontageId = INDEX_NONE;

	// 발사 주기, 강제 종료, 재사용 대기시간을 독립적으로 관리한다.
	FTimerHandle RapidFireShotTimer;
	FTimerHandle RapidFireDurationTimer;
	FTimerHandle RapidFireCooldownTimer;

public:
	/*** Bomb ***/

	// Bomb 발사 반대 방향으로 물러나는 거리(cm). 0이면 반동 이동과 작은 점프를 생략한다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bomb|Recoil", meta = (ClampMin = "0.0", Units = "cm"))
	float MoveBackwardDistance = 50.f;

	// 폭탄 반동 중 메시가 떠오르는 최대 높이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bomb|Recoil", meta = (ClampMin = "0", Units = "cm"))
	float BombRecoilMeshHeight = 8.f;
	// 현재 플레이어 스켈레톤의 발사·무릎 굽힘·착지 모션을 반동 진행에 맞춰 재생한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Bomb")
	TObjectPtr<UAnimSequence> BombRecoilAnimation = nullptr;

	// 애님 그래프가 이동 진행률과 같은 시점의 자세를 평가하도록 제공한다.
	bool IsBombRecoiling() const { return bBombRecoiling; }
	float GetBombRecoilProgress() const { return FMath::Clamp(BombRecoilElapsed / BombRecoilDuration, 0.f, 1.f); }

	// 기존 산탄총 발사 효과를 장식용 총의 총구에 부착한다. 미지정이면 생략한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bomb|Visual")
	TObjectPtr<UParticleSystem> BombMuzzleEffect = nullptr;

	// GunProp 로컬 공간의 총구 위치와 발사 방향은 메시 구성에 맞춰 편집한다.
	UPROPERTY(EditDefaultsOnly, Category = "Bomb|Visual")
	FTransform BombMuzzleTransform;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bomb", meta = (ClampMin = "0.0"))
	float BombDamage = 100.f;

	// 기존 폭탄의 피해 판정 반경이며 폭발 구름 표시 범위와 독립적이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bomb", meta = (ClampMin = "0.0", Units = "cm"))
	float BombRadius = 500.f;

	// 폭발 중심을 조준 지점에서 플레이어 쪽으로 당기는 최대 거리다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bomb", meta = (ClampMin = "0.0", Units = "cm"))
	float BombCenterBackOffset = 30.f;

	// BombExplosionCloud의 수평 표시 반경(cm). 피해 판정 반경은 변경하지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bomb|Visual", meta = (ClampMin = "1.0", Units = "cm", DisplayName = "Bomb Explosion Cloud Range", ToolTip = "BombGun이 구름을 생성할 때 전달하는 표시 반경입니다. 피해 반경은 Bomb Radius에서 조정합니다."))
	float BombExplosionCloudRange = 500.f;

	// 켜면 폭탄 사용 중 필요한 구름 애셋이 유효할 때 폭발 구름을 생성한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Bomb|Visual")
	bool bEnableBombExplosionCloud = false;

	// 설정에 따라 폭탄 효과 또는 수류탄의 대체 폭발 효과로 사용할 구름 액터 클래스다.
	UPROPERTY(EditDefaultsOnly, Category = "Bomb|Visual")
	TSubclassOf<ABombExplosionCloud> BombCloudEffectClass;

	// 폭발 구름이 생성되어 사라지기까지의 전체 시간.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bomb|Visual", meta = (ClampMin = "0.05", Units = "s", ToolTip = "BombGun이 생성한 구름의 전체 표시 시간입니다. 생성 시 구름 액터에 전달합니다."))
	float BombEffectDuration = 1.f;

	// 구름의 바깥쪽 색상과 중심 색상은 에디터에서 독립적으로 조절한다.
	UPROPERTY(EditAnywhere, Category = "Bomb|Visual", meta = (ToolTip = "BombGun이 생성한 구름 액터에 전달하는 바깥쪽 색상입니다."))
	FLinearColor BombOuterColor = FLinearColor(1.f, 0.18f, 0.015f, 1.f);

	UPROPERTY(EditAnywhere, Category = "Bomb|Visual", meta = (ToolTip = "BombGun이 생성한 구름 액터에 전달하는 중심 색상입니다."))
	FLinearColor BombInnerColor = FLinearColor(1.f, 0.85f, 0.035f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bomb", meta = (ClampMin = "0.0", Units = "s"))
	float BombLockDuration = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bomb", meta = (ClampMin = "0.0", Units = "s"))
	float BombCoolTime = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Bomb")
	UAnimMontage* BombMontage;

	// 예약된 타이머나 기존 애니메이션 노티파이에서 폭탄 피해를 한 번 적용한다.
	UFUNCTION(BlueprintCallable)
	void BombHit();


private:
	FVector BombLocation = FVector::ZeroVector;

	bool bCanBomb = true;
	bool bBombAttackActive = false;

	FTimerHandle BombCoolTimeTimerHandle;
	// 애니메이션 알림이 없는 애님 클래스에서도 실제 폭탄 피해를 한 번 전달한다.
	FTimerHandle BombDamageTimerHandle;

	void ResetBombCoolTime();

public:
	// Grenade 폭발의 피해량과 반경을 설정한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = "0.0"))
	float GrenadeDamage = 125.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = "1.0", Units = "cm", ToolTip = "수류탄의 피해 반경입니다. 전용 Niagara가 없어 공유 구름을 생성할 때 구름 표시 반경에도 같은 값을 전달합니다."))
	float GrenadeRadius = 350.f;

	// 비행 배율을 적용하기 전의 기준 시간이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = "0.05", Units = "s"))
	float GrenadeFuse = 0.65f;

	// 수류탄 재사용 대기시간이며, 발사 지연과 비행 시간의 합이 더 길면 그 합을 사용한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = "0.05", Units = "s"))
	float GrenadeCooldown = 5.f;

	// 투척 몽타주를 재생할 때 수류탄이 손을 떠나기까지의 시간이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = "0.01", Units = "s"))
	float GrenadeReleaseDelay = 0.60f;

	// 투척 몽타주를 재생하지 못했을 때 사용하는 발사 대기 시간이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = "0.01", Units = "s"))
	float GrenadeFallbackReleaseDelay = 0.12f;

	// 발사 후 비행 시간에 적용하는 GrenadeFuse의 배율이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = "0.0"))
	float GrenadeFlightDurationScale = 0.7f;

	// 투척 궤적의 높이 배율과 제한, 수류탄 및 폭발 구름의 표시 설정이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade|Trajectory", meta = (ClampMin = "0"))
	double GrenadeArcHeightScale = 0.18;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade|Trajectory", meta = (ClampMin = "0", Units = "cm"))
	double GrenadeArcMinHeight = 95.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade|Trajectory", meta = (ClampMin = "0", Units = "cm"))
	double GrenadeArcMaxHeight = 220.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade|Visual", meta = (ClampMin = "1", Units = "cm"))
	double GrenadeVisualDiameter = 42.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade|Visual", meta = (ClampMin = "0.05", Units = "s", ToolTip = "전용 Niagara가 없어 공유 구름을 생성할 때 전달하는 표시 시간입니다. 전용 Niagara의 수명은 해당 애셋에서 조정합니다."))
	float GrenadeExplosionCloudDuration = 0.85f;
	// 캐릭터 블루프린트에서 투척 몽타주와 폭발 이펙트를 지정할 수 있다.
	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Visual")
	TObjectPtr<UAnimMontage> GrenadeMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Visual")
	TObjectPtr<UNiagaraSystem> GrenadeEffect = nullptr;

	// 손에 들거나 비행 중인 수류탄의 메시와 재질이다. 메시 크기는 GrenadeVisualDiameter에 맞춘다.
	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Visual")
	TObjectPtr<UStaticMesh> GrenadeMesh = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Visual")
	TObjectPtr<UMaterialInterface> GrenadeMaterial = nullptr;

private:
	// 오른손의 소품을 놓고 포물선을 따라 이동한 뒤 조준 지점에서 폭발시킨다.
	FVector GetGrenadeHandLocation() const;
	void ReleaseGrenade();
	void UpdateGrenadeFlight(float DeltaSeconds);
	void DetonateGrenade(FVector Location);
	void ResetGrenadeCooldown();

	// 손에 든 상태와 비행 상태에서 하나의 시각 컴포넌트를 재사용한다.
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> GrenadeProp;
	FTimerHandle GrenadeReleaseTimer;
	FVector GrenadeFlightStart = FVector::ZeroVector;
	FVector GrenadeTarget = FVector::ZeroVector;
	float GrenadeFlightElapsed = 0.f;
	float ActiveGrenadeFlightDuration = 0.f;
	float GrenadeArcHeight = 0.f;
	bool bGrenadeInFlight = false;
	bool bRestoreGrenadeGun = false;
	FTimerHandle GrenadeCooldownTimer;
	float ActiveGrenadeCooldown = 0.f;

	// 폭탄 발사 뒤 짧게 후퇴하며 메시를 위로 움직이는 반동 연출이다.
	void StartBombRecoil();
	void UpdateBombRecoil(float DeltaSeconds);
	void StopBombRecoil();
	bool bBombRecoiling = false;
	FVector BombRecoilDirection = FVector::ZeroVector;
	FVector BombRecoilNavLocation = FVector::ZeroVector;
	FVector BombRecoilMeshLocation = FVector::ZeroVector;
	float BombRecoilDistance = 0.f;
	// 폭탄 반동 이동과 반동 자세의 재생 시간이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bomb|Recoil",
		meta = (AllowPrivateAccess = "true", ClampMin = "0.01", Units = "s"))
	float BombRecoilDuration = 0.28f;
	float BombRecoilElapsed = 0.f;


private:
	bool bMovementLocked = false;
	// 진행 중 설정값이 바뀌어도 시작 시 정한 거리와 시간을 유지한다.
	bool bSliding = false;
	FVector SlideDirection = FVector::ZeroVector;
	// 슬라이딩 중 직선 경로가 NavMesh 밖으로 나가는지 확인할 기준점.
	FVector SlideNavLocation = FVector::ZeroVector;
	float SlideRemainingDistance =	0.f;
	float SlideRemainingTime = 0.f;
	float SlideSpeed = 0.f;
	bool bActionLocked = false;
	FTimerHandle ActionLockTimerHandle;
	void UnlockAction();

public:
	// 공격이나 스킬로 행동 입력이 잠겨 있는지 확인한다.
	bool IsActionLocked() const
	{
		return bActionLocked;
	}
	FTimerHandle MovementLockTimerHandle;

	void LockMovement(float Duration);
	void EnableMovement();
};
	
