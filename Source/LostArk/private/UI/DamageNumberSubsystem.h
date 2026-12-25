#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "DamageNumberSubsystem.generated.h"

class UDamageNumberWidget;

UCLASS()
class LOSTARK_API UDamageNumberSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	// 데미지 위젯 클래스를 설정한다.
	void SetDamageNumberWidgetClass(
		TSubclassOf<UDamageNumberWidget> WidgetClass);

	// 지정된 월드 위치에 데미지를 표시한다.
	void ShowDamageNumber(
		float Damage,
		const FVector& WorldLocation);

private:
	// 데미지 표시용 위젯 클래스.
	UPROPERTY()
	TSubclassOf<UDamageNumberWidget> DamageNumberWidgetClass;
};