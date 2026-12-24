#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Skill/SkillBase.h"
#include "BombSkill.generated.h"

// 폭탄의 지연 피해와 발사 반동을 관리한다.
UCLASS()
class LOSTARK_API UBombSkill final : public USkillBase
{
	GENERATED_BODY()

public:
	virtual bool CanExecute() const override;
	virtual bool Execute(const FVector& ImpactPoint) override;
	virtual bool IsOnCooldown() const override { return !bCanBomb; }
	virtual float GetCooldownPercent() const override;
	virtual void Cleanup() override;
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	virtual void ResetCooldownForTesting() override;
#endif
	// 노티파이와 지연 타이머가 같은 피해를 중복 적용하지 않도록 한다.
	void BombHit();
	bool HasPendingHit() const { return bBombAttackActive; }
	bool IsRecoiling() const { return bBombRecoiling; }
	float GetRecoilProgress() const;
	void UpdateBombRecoil(float DeltaSeconds);
	void StopBombRecoil();
private:
	// 조준 위치와 피해 예약은 한 발 단위로 관리한다.
	FVector BombLocation = FVector::ZeroVector;

	bool bCanBomb = true;
	bool bBombAttackActive = false;

	FTimerHandle BombCoolTimeTimerHandle;
	// 애니메이션 알림이 없는 애님 클래스에서도 실제 폭탄 피해를 한 번 전달한다.
	FTimerHandle BombDamageTimerHandle;

	void ResetBombCoolTime();
	// 폭탄 발사 뒤 짧게 후퇴하며 메시를 위로 움직이는 반동 연출이다.
	void StartBombRecoil();
	bool bBombRecoiling = false;
	FVector BombRecoilDirection = FVector::ZeroVector;
	FVector BombRecoilNavLocation = FVector::ZeroVector;
	FVector BombRecoilMeshLocation = FVector::ZeroVector;
	float BombRecoilDistance = 0.f;
	float BombRecoilElapsed = 0.f;
};
