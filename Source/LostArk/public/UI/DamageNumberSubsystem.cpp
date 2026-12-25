#include "UI/DamageNumberSubsystem.h"
#include "UI/DamageNumberWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"

void UDamageNumberSubsystem::SetDamageNumberWidgetClass(
	TSubclassOf<UDamageNumberWidget> WidgetClass)
{
	DamageNumberWidgetClass = WidgetClass;
}

void UDamageNumberSubsystem::ShowDamageNumber(
	float Damage,
	const FVector& WorldLocation)
{
	// 사용할 위젯 클래스가 설정되어 있는지 확인한다.
	if (!DamageNumberWidgetClass || Damage <= 0.f)
	{
		return;
	}

	// 로컬 플레이어를 가져온다.
	ULocalPlayer* LocalPlayer = GetLocalPlayer();

	if (!IsValid(LocalPlayer))
	{
		return;
	}

	// 로컬 플레이어의 컨트롤러를 가져온다.
	APlayerController* PlayerController =
		LocalPlayer->GetPlayerController(GetWorld());

	if (!IsValid(PlayerController))
	{
		return;
	}

	// 월드 좌표를 위젯 화면 좌표로 변환한다.
	FVector2D ScreenPosition;

	if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(
		PlayerController,
		WorldLocation,
		ScreenPosition,
		true))
	{
		return;
	}

	// 데미지 위젯을 생성한다.
	UDamageNumberWidget* DamageWidget =
		CreateWidget<UDamageNumberWidget>(
			PlayerController,
			DamageNumberWidgetClass);

	if (!IsValid(DamageWidget))
	{
		return;
	}

	// 실제 피해량을 위젯에 전달한다.
	DamageWidget->SetDamage(Damage);

	// 위젯의 중심을 기준으로 화면 위치를 설정한다.
	DamageWidget->SetAlignmentInViewport(
		FVector2D(0.5f, 0.5f));

	// 이미 DPI가 보정된 좌표를 사용한다.
	DamageWidget->SetPositionInViewport(
		ScreenPosition,
		false);

	// 로컬 플레이어 화면에 위젯을 추가한다.
	DamageWidget->AddToPlayerScreen();
}