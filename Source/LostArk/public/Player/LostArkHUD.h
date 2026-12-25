// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/ProgressBar.h"

#include "LostArkHUD.generated.h"

class ALostArkCharacter;
class AWaveManager;
class UImage;
class UOverlay;
class UTexture2D;
class UDamageNumberWidget;

UCLASS()
class LOSTARK_API ULostArkHUD : public UUserWidget
{
	GENERATED_BODY()

public:
	// 연결 즉시 현재 던전 진행도를 반영하고 이후 변경을 구독한다.
	void BindWaveProgress(AWaveManager* WaveManager);
	void UnbindWaveProgress();
	void UpdateBombCooldown(float Percent);

	// 2번 슬롯에 남은 쿨다운 비율을 표시한다.
	void UpdateGrenadeCooldown(float Percent);

	// 3번 슬롯의 연사 재사용 대기 음영을 갱신한다.
	void UpdateRapidFireCooldown(float Percent);

	// 현재 HP와 MP의 비율을 각 진행바에 전달한다.
	void UpdatePlayerVitals(float HPPercent, float MPPercent);

	// 호출할 때 진행바를 갱신하고, 완충 상태가 바뀔 때만 아이콘과 펄스 상태를 전환한다.
	void UpdateIdentityGauge(float Percent, bool bFull, bool bInitial = false);

protected:
	// 초기화 시 기존 아덴 진행바에 연결하고, 진행바가 없으면 중앙 Border에 대체 게이지를 만든다.
	virtual void NativeOnInitialized() override;
	// 2번과 3번 스킬 슬롯에 쿨다운 표시를 연결한다.
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	// 정규화된 값을 받아 경고의 가시성과 연출을 설정한다.
	UFUNCTION(BlueprintImplementableEvent, Category = "UI|Vitals")
	void OnVitalsChanged(float HPPercent, float MPPercent);

	// 초기 동기화 여부와 실제 스킬 사용 가능 상태를 전달한다.
	UFUNCTION(BlueprintImplementableEvent, Category = "UI|Identity")
	void OnIdentityGaugeChanged(float Percent, bool bFull, bool bInitial);

	UFUNCTION(BlueprintImplementableEvent, Category = "UI|Dungeon")
	void OnDungeonProgressChanged(int32 Killed, int32 Total, float Percent);

private:
	friend class ALostArkCharacter;

	// 가시성과 별개로 현재 Pawn이 소유하고 뷰포트에 연결된 HUD인지 확인한다.
	bool CanApplyPresentation() const;
	// 소유 변경 알림 중에는 Controller의 Pawn 참조보다 Pawn의 HUD 연결이 먼저 확정된다.
	TWeakObjectPtr<ALostArkCharacter> OwningHUDPawn;
	// Slate 리소스가 정리되는 동안 표시 갱신을 차단한다.
	bool bPresentationConstructed = false;

	void ApplyDungeonProgress(int32 Killed, int32 Total, float Percent);
	TWeakObjectPtr<AWaveManager> WaveProgressSource;
	FDelegateHandle WaveProgressHandle;

	// 디자이너가 배치한 바를 우선 사용하고 기존 에셋은 기존 경로를 사용한다.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> IdentityGaugeBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> GrenadeGaugeBar;

	// BP_HUD에서 지정하는 프레임, 해골 및 완충 시 눈의 발광 텍스처다.
	UPROPERTY(EditDefaultsOnly, Category = "Identity")
	TObjectPtr<UTexture2D> IdentityFrameTexture;

	UPROPERTY(EditDefaultsOnly, Category = "Identity")
	TObjectPtr<UTexture2D> IdentitySkullTexture;

	UPROPERTY(EditDefaultsOnly, Category = "Identity")
	TObjectPtr<UTexture2D> IdentityEyeGlowTexture;

	UPROPERTY(EditDefaultsOnly, Category = "Identity", meta = (ClampMin = "1"))
	int32 IdentityKeyFontSize = 20;

	// 중앙 슬롯 안에 게이지를 한 번 만들고, 완충 시 해골만 확대한다.
	void ConstructIdentityGauge();
	void UpdateIdentityPulse();
	void StopIdentityPulse();
	TWeakObjectPtr<UProgressBar> IdentityProgressBar;
	TWeakObjectPtr<UOverlay> IdentitySkullOverlay;
	TWeakObjectPtr<UImage> IdentityDefaultSkull;
	TWeakObjectPtr<UOverlay> IdentityGlowingSkull;
	FTimerHandle IdentityPulseTimer;
	double IdentityPulseStart = 0.0;
	bool bIdentityFull = false;

	// 2번 슬롯에 런타임으로 추가한 쿨다운 오버레이를 참조한다.
	TWeakObjectPtr<UProgressBar> GrenadeCooldownBar;

	// 같은 위젯을 재부착할 때 3번 슬롯에 음영이 중복되지 않도록 보관한다.
	TWeakObjectPtr<UProgressBar> RapidFireCooldownBar;

	// 왼쪽 스킬 그룹의 지정한 아이콘 위에 1번과 같은 쿨다운 표시를 만든다.
	UProgressBar* CreateSkillCooldownBar(int32 SlotIndex);

	// BP_HUD 디자이너에 배치된 자원 진행바를 연결한다.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> HPBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> MPBar;
	
	// 데미지 표시용 위젯 클래스를 에디터에서 설정한다.
	UPROPERTY(EditDefaultsOnly, Category = "UI|Damage")
	TSubclassOf<UDamageNumberWidget> DamageNumberWidgetClass;

	// 몬스터 상단의 데미지 표시 높이 보정값
	UPROPERTY(EditAnywhere, BlueprintReadOnly,
		Category = "UI|DamageNumber",
		meta = (AllowPrivateAccess = "true"))
	float DamageNumberHeightOffset = 30.0f;

public:
	UPROPERTY(meta = (BindWidget))
	UProgressBar* MonsterCount;

	UPROPERTY(meta = (BindWidget))
	UProgressBar* Skill_1_CoolDownBar;

	UPROPERTY(BlueprintReadOnly, Category = "Chaos")
	int32 TotalMonsterCount = 0;
};
