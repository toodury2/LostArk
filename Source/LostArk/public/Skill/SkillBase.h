#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "SkillBase.generated.h"

class AActor;
class USkillComponent;
class UWorld;

// 소유 액터의 종류와 무관하게 인스턴스 하나의 실행과 수명을 관리한다.
UCLASS(Abstract, Transient)
class LOSTARK_API USkillBase : public UObject
{
	GENERATED_BODY()

public:
	// 등록한 컴포넌트를 통해서만 월드와 실행 주체에 접근한다.
	void Initialize(USkillComponent& InComponent);
	virtual UWorld* GetWorld() const override;

	// 조준점이 필요한 스킬은 호출자가 확인한 월드 좌표를 받는다.
	virtual bool CanExecute() const;
	virtual bool Execute(const FVector& ImpactPoint) PURE_VIRTUAL(USkillBase::Execute, return false;);
	// 입력 해제가 필요한 스킬만 중단한다.
	virtual void Cancel() {}
	// 재사용 대기가 없는 스킬은 항상 준비 상태다.
	virtual bool IsOnCooldown() const { return false; }
	virtual float GetCooldownPercent() const { return 0.f; }
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	// 진행 중인 공격을 건드리지 않고 대기 타이머만 만료시킨다.
	virtual void ResetCooldownForTesting() {}
#endif
	// 등록 해제 시 이 객체에 바인딩된 모든 예약을 제거한다.
	virtual void Cleanup();

protected:
	AActor* GetOwnerActor() const;

private:
	// 소유 컴포넌트의 수명을 연장하지 않는다.
	TWeakObjectPtr<USkillComponent> OwnerComponent;
};
