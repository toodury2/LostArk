#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Skill/SkillBase.h"
#include "SkillComponent.generated.h"

// 액터마다 독립된 스킬을 생성하고 요청과 종료 처리를 중계한다.
UCLASS()
class LOSTARK_API USkillComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// 액터가 사용할 구체 클래스별로 한 번만 등록한다.
	void RegisterSkill(TSubclassOf<USkillBase> Class);
	USkillBase* FindSkill(TSubclassOf<USkillBase> Class) const;
	template<typename T> T* FindSkill() const { return Cast<T>(FindSkill(T::StaticClass())); }

	// 실행 조건은 해당 스킬이 결정한다.
	bool CanExecute(TSubclassOf<USkillBase> Class) const;
	bool Execute(TSubclassOf<USkillBase> Class, const FVector& ImpactPoint = FVector::ZeroVector);
	void Cancel(TSubclassOf<USkillBase> Class);
	bool IsOnCooldown(TSubclassOf<USkillBase> Class) const;
	float GetCooldownPercent(TSubclassOf<USkillBase> Class) const;
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	// 사용 중인 모든 스킬의 재사용 대기만 초기화한다.
	void ResetSkillCooldownsForTesting();
#endif
	// 사망 시 중단 가능한 스킬만 취소하고, 종료 시에는 전부 정리한다.
	void OnOwnerDeath();
	void ShutdownSkills();

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// 정리 중에 몽타주 종료 콜백으로 새 스킬이 실행되는 것을 막는다.
	bool bShuttingDown = false;

	// 클래스는 조회 키로만 사용하고 실행 상태는 각 인스턴스가 소유한다.
	UPROPERTY(Transient)
	TMap<TSubclassOf<USkillBase>, TObjectPtr<USkillBase>> Skills;
};
