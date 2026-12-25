#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DamageNumberWidget.generated.h"

class UTextBlock;

UCLASS()
class LOSTARK_API UDamageNumberWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// 화면에 표시할 데미지 값을 설정한다.
	UFUNCTION(BlueprintCallable, Category = "Damage")
	void SetDamage(float Damage);

protected:
	// 위젯 블루프린트의 데미지 텍스트와 연결한다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DamageText;
};