#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Skill/SkillBase.h"
#include "RapidFireSkill.generated.h"

class UAnimMontage;

// 고정 방향 연사와 몽타주, 나이아가라의 수명을 관리한다.
UCLASS()
class LOSTARK_API URapidFireSkill final : public USkillBase
{
	GENERATED_BODY()

public:
	virtual bool CanExecute() const override;
	virtual bool Execute(const FVector& ImpactPoint) override;
	virtual bool IsOnCooldown() const override;
	virtual float GetCooldownPercent() const override;
	virtual void Cleanup() override;
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	virtual void ResetCooldownForTesting() override;
#endif
	// 입력 해제, 사망, 최대 시간 만료를 한 번만 처리한다.
	virtual void Cancel() override;
	bool IsActive() const { return bRapidFireActive; }
	float GetRapidFirePoseTime() const;
private:
	void ExecuteRapidFire();
	void ResetRapidFireCooldown();
	// 연사 시작 시 판정 범위와 고정 방향을 전달한 뒤 한 번만 활성화한다.
	void StartRapidFireEffect();

	// 매 발마다 현재 전방 부채꼴에 있는 살아 있는 몬스터를 찾는다.
	void ApplyRapidFireDamage();

	// 연사가 시작한 인스턴스만 중단한다.
	void StopRapidFireMontage();

	// 연사 중 고정하는 수평 방향과 시간 기준이다.
	bool bRapidFireActive = false;
	FVector RapidFireDirection = FVector::ZeroVector;
	// 시작 시각은 실제 경과 시간 기록에, 완료한 회차 수는 다음 발의 예정 시각 계산에 사용한다.
	double RapidFireStartTime = 0.0;
	int32 RapidFireCycleCount = 0;
	double RapidFireShotTime = 0.0;
	TWeakObjectPtr<UAnimMontage> ActiveRapidFireMontage;
	int32 RapidFireMontageId = INDEX_NONE;

	// 발사 주기, 강제 종료, 재사용 대기시간을 독립적으로 관리한다.
	FTimerHandle RapidFireShotTimer;
	FTimerHandle RapidFireDurationTimer;
	FTimerHandle RapidFireCooldownTimer;
};
