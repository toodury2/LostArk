#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatComponent.generated.h"

class UNiagaraSystem;
class APawn;

// Execution only: character retains input, montage selection, locks and tuning.
UCLASS()
class LOSTARK_API UCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatComponent();
	void ExecuteBasicAttack(const FVector& Location, float Damage, float Radius, UNiagaraSystem* Effect);

	// 폭탄처럼 컴포넌트 인스턴스 없이도 소유자를 제외한 방사 피해를 적용한다.
	static void ApplyRadialDamage(UWorld* World, APawn& OwnerPawn, const FVector& Location, float Damage, float Radius);
};
