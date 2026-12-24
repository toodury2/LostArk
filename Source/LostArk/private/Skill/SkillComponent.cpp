#include "Skill/SkillComponent.h"
#include "GameFramework/Actor.h"

void USkillComponent::RegisterSkill(TSubclassOf<USkillBase> Class)
{
	if (!bShuttingDown && Class && !Class->HasAnyClassFlags(CLASS_Abstract) && !Skills.Contains(Class) && IsValid(GetOwner()))
	{
		USkillBase* Skill = NewObject<USkillBase>(this, Class.Get());
		Skill->Initialize(*this);
		Skills.Add(Class, Skill);
	}
}

USkillBase* USkillComponent::FindSkill(TSubclassOf<USkillBase> Class) const
{
	USkillBase* Skill = Skills.FindRef(Class);
	return IsValid(Skill) ? Skill : nullptr;
}

bool USkillComponent::CanExecute(TSubclassOf<USkillBase> Class) const
{
	const USkillBase* Skill = FindSkill(Class);
	return !bShuttingDown && Skill && Skill->CanExecute();
}

bool USkillComponent::Execute(TSubclassOf<USkillBase> Class, const FVector& ImpactPoint)
{
	USkillBase* Skill = FindSkill(Class);
	return !bShuttingDown && Skill && Skill->Execute(ImpactPoint);
}

void USkillComponent::Cancel(TSubclassOf<USkillBase> Class)
{
	if (USkillBase* Skill = FindSkill(Class)) { Skill->Cancel(); }
}

bool USkillComponent::IsOnCooldown(TSubclassOf<USkillBase> Class) const
{
	const USkillBase* Skill = FindSkill(Class);
	return Skill && Skill->IsOnCooldown();
}

float USkillComponent::GetCooldownPercent(TSubclassOf<USkillBase> Class) const
{
	const USkillBase* Skill = FindSkill(Class);
	return Skill ? Skill->GetCooldownPercent() : 0.f;
}

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
void USkillComponent::ResetSkillCooldownsForTesting()
{
	for (const auto& Pair : Skills)
	{
		// 일시 정지된 대기도 기존 TimerExists 기준으로 각 스킬이 확인한다.
		if (IsValid(Pair.Value)) { Pair.Value->ResetCooldownForTesting(); }
	}
}
#endif

void USkillComponent::OnOwnerDeath()
{
	for (const auto& Pair : Skills)
	{
		if (IsValid(Pair.Value)) { Pair.Value->Cancel(); }
	}
}

void USkillComponent::ShutdownSkills()
{
	if (bShuttingDown || Skills.IsEmpty()) { return; }
	TGuardValue<bool> ShutdownGuard(bShuttingDown, true);
	for (const auto& Pair : Skills)
	{
		if (IsValid(Pair.Value)) { Pair.Value->Cleanup(); }
	}
	Skills.Reset();
}

void USkillComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ShutdownSkills();
	Super::EndPlay(EndPlayReason);
}
