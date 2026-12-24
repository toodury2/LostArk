// Copyright Epic Games, Inc. All Rights Reserved.

#include "Player/LostArkCharacter.h"
#include "Engine/GameInstance.h"
#include "Player/IdentityGaugeSubsystem.h"
#include "Player/LostArkHUD.h"

float ALostArkCharacter::GetEffectiveMaxIdentityGauge() const
{
	return FMath::IsFinite(MaxIdentityGauge) ? FMath::Max(MaxIdentityGauge, 0.01f) : 100.f;
}

void ALostArkCharacter::SetIdentityGauge(float Value)
{
	if (FMath::IsNaN(Value))
	{
		return;
	}

	const float EffectiveMax = GetEffectiveMaxIdentityGauge();
	const float NewValue = FMath::Clamp(Value, 0.f, EffectiveMax);
	if (CurrentIdentityGauge == NewValue)
	{
		return;
	}

	CurrentIdentityGauge = NewValue;
	const float ChargeRatio = CurrentIdentityGauge / EffectiveMax;
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UIdentityGaugeSubsystem* Gauge = GameInstance->GetSubsystem<UIdentityGaugeSubsystem>())
		{
			Gauge->SetChargeRatio(ChargeRatio);
		}
	}

	if (IsValid(LostArkHUD))
	{
		LostArkHUD->UpdateIdentityGauge(ChargeRatio, IsIdentityGaugeFull());
	}
}

void ALostArkCharacter::AddIdentityGauge(float Amount)
{
	SetIdentityGauge(CurrentIdentityGauge + Amount);
}

void ALostArkCharacter::ChargeIdentityFromMonster()
{
	if (bIsDead || !FMath::IsFinite(IdentityChargePercentPerKill) || IdentityChargePercentPerKill <= 0.f)
	{
		return;
	}

	const float ChargeRatioPerKill = FMath::Min(IdentityChargePercentPerKill, 100.f) / 100.f;
	const float EffectiveMax = GetEffectiveMaxIdentityGauge();
	const float ChargePerKill = EffectiveMax * ChargeRatioPerKill;
	const float NewCharge = CurrentIdentityGauge + ChargePerKill;
	// 반복 덧셈의 오차로 마지막 처치 후 완충 판정이 누락되지 않게 한다.
	const float FullChargeTolerance = ChargePerKill * 0.001f;
	SetIdentityGauge(FMath::IsNearlyEqual(NewCharge, EffectiveMax, FullChargeTolerance)
		? EffectiveMax : NewCharge);
}

void ALostArkCharacter::ResetIdentityGauge()
{
	SetIdentityGauge(0.f);
}

bool ALostArkCharacter::IsIdentityGaugeFull() const
{
	return CurrentIdentityGauge >= GetEffectiveMaxIdentityGauge();
}
