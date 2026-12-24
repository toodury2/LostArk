#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Skill/SkillBase.h"
#include "GrenadeSkill.generated.h"

// 수류탄 투척부터 착지 폭발까지 관리한다.
UCLASS()
class LOSTARK_API UGrenadeSkill final : public USkillBase
{
	GENERATED_BODY()

public:
	virtual bool CanExecute() const override;
	virtual bool Execute(const FVector& ImpactPoint) override;
	virtual bool IsOnCooldown() const override { return ActiveGrenadeCooldown > 0.f; }
	virtual float GetCooldownPercent() const override;
	virtual void Cleanup() override;
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	virtual void ResetCooldownForTesting() override;
#endif
	// 손 위치와 비행 궤적을 캐릭터의 기존 갱신 순서에 맞춘다.
	void UpdateGrenadeFlight(float DeltaSeconds);
private:
	FVector GetGrenadeHandLocation() const;
	void ReleaseGrenade();
	void DetonateGrenade(FVector Location);
	void ResetGrenadeCooldown();
	// 투척 시작 시 확정한 목표와 비행 및 대기 시간을 보관한다.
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
};
