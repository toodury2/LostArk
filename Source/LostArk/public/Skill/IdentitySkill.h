#pragma once

#include "CoreMinimal.h"
#include "Skill/SkillBase.h"
#include "IdentitySkill.generated.h"

// 캐릭터의 충전량을 소비해 지면 충격파를 적용한다.
UCLASS()
class LOSTARK_API UIdentitySkill final : public USkillBase
{
	GENERATED_BODY()

public:
	virtual bool CanExecute() const override;
	virtual bool Execute(const FVector& ImpactPoint) override;
};
