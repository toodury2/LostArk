#include "UI/DamageNumberWidget.h"
#include "Components/TextBlock.h"

void UDamageNumberWidget::SetDamage(float Damage)
{
	// 데미지 텍스트 위젯이 유효한지 확인한다.
	if (!IsValid(DamageText))
	{
		return;
	}

	// 데미지 값을 정수로 반올림하여 표시한다.
	const int32 DisplayDamage = FMath::RoundToInt(Damage);

	DamageText->SetText(FText::AsNumber(DisplayDamage));
}