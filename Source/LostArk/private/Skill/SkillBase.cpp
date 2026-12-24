#include "Skill/SkillBase.h"
#include "Skill/SkillComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"

void USkillBase::Initialize(USkillComponent& InComponent)
{
	OwnerComponent = &InComponent;
}

UWorld* USkillBase::GetWorld() const
{
	return OwnerComponent.IsValid() ? OwnerComponent->GetWorld() : nullptr;
}

AActor* USkillBase::GetOwnerActor() const
{
	AActor* Actor = OwnerComponent.IsValid() ? OwnerComponent->GetOwner() : nullptr;
	return IsValid(Actor) ? Actor : nullptr;
}

bool USkillBase::CanExecute() const
{
	return GetOwnerActor() && IsValid(GetWorld()) && !IsOnCooldown();
}

void USkillBase::Cleanup()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
	}
	OwnerComponent.Reset();
}
