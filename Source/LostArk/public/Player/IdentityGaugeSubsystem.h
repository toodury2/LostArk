#pragma once

#include "Subsystems/GameInstanceSubsystem.h"
#include "IdentityGaugeSubsystem.generated.h"

// 현재 게임 세션의 Z 게이지 비율을 보관해 레벨 재시작 후 복원한다.
UCLASS()
class LOSTARK_API UIdentityGaugeSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// 새 캐릭터가 복원할 충전 비율을 반환한다.
	float GetChargeRatio() const { return ChargeRatio; }

	// 충전 또는 스킬 사용 직후의 비율을 저장한다.
	void SetChargeRatio(float Ratio) { ChargeRatio = Ratio; }

private:
	// 레벨 전환 동안 유지되는 0~1 범위의 충전 비율이다.
	float ChargeRatio = 0.f;
};
