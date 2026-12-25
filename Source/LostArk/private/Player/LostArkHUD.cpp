// Fill out your copyright notice in the Description page of Project Settings.

#include "Player/LostArkHUD.h"

#include "Level/WaveManager.h"
#include "Player/LostArkCharacter.h"
#include "GameFramework/PlayerController.h"
#include "Components/ProgressBar.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateNoResource.h"
#include "Components/Border.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UI/DamageNumberSubsystem.h"
#include "UI/DamageNumberWidget.h"
#include "Engine/LocalPlayer.h"

namespace
{
    constexpr float IdentityPulseDuration = 0.28f;
}

bool ULostArkHUD::CanApplyPresentation() const
{
    if (!bPresentationConstructed || !IsInViewport())
    {
        return false;
    }

    const APlayerController* Controller = GetOwningPlayer();
    const ALostArkCharacter* Pawn = OwningHUDPawn.Get();
    return IsValid(Controller) && Controller->GetLocalPlayer() && IsValid(Pawn)
        && Pawn->GetController() == Controller && Pawn->LostArkHUD == this
        && Pawn->GetWorld() == GetWorld() && Controller->GetWorld() == GetWorld();
}

void ULostArkHUD::BindWaveProgress(AWaveManager* WaveManager)
{
    if (!CanApplyPresentation() || !IsValid(WaveManager) || WaveManager->GetWorld() != GetWorld())
    {
        UnbindWaveProgress();
        return;
    }

    // 같은 월드의 같은 매니저를 다시 전달해도 구독은 한 번만 유지한다.
    if (WaveProgressSource.Get() != WaveManager || !WaveProgressHandle.IsValid())
    {
        UnbindWaveProgress();
        WaveProgressSource = WaveManager;
        WaveProgressHandle = WaveManager->OnDungeonProgressChanged.AddUObject(
            this, &ULostArkHUD::ApplyDungeonProgress);
    }
    ApplyDungeonProgress(WaveManager->CurrentKillCount, WaveManager->GetTotalMonsterCount(),
        WaveManager->GetDungeonProgress());
}

void ULostArkHUD::UnbindWaveProgress()
{
    if (AWaveManager* WaveManager = WaveProgressSource.Get())
    {
        WaveManager->OnDungeonProgressChanged.Remove(WaveProgressHandle);
    }
    WaveProgressHandle.Reset();
    WaveProgressSource.Reset();
}

void ULostArkHUD::ApplyDungeonProgress(int32 Killed, int32 Total, float Percent)
{
    if (!CanApplyPresentation())
    {
        UnbindWaveProgress();
        return;
    }

    TotalMonsterCount = Total;
    // 몬스터가 없는 경우에도 매니저가 계산한 0을 표시해 이전 진행률이 남지 않게 한다.
    if (IsValid(MonsterCount))
    {
        MonsterCount->SetPercent(Percent);
    }
    OnDungeonProgressChanged(Killed, Total, Percent);
}

void ULostArkHUD::UpdateBombCooldown(float Percent)
{
    if (!CanApplyPresentation() || !IsValid(Skill_1_CoolDownBar))
    {
        return;
    }

    Skill_1_CoolDownBar->SetPercent(Percent);
}
void ULostArkHUD::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    // 현재 BP_HUD에 배치된 불꽃 게이지를 기존 아이덴티티 갱신 경로에 연결한다.
    IdentityProgressBar = IsValid(IdentityGaugeBar) ? IdentityGaugeBar.Get()
        : Cast<UProgressBar>(GetWidgetFromName(TEXT("ProgressBar_102")));
    if (UProgressBar* Progress = IdentityProgressBar.Get())
    {
        Progress->SetPercent(0.f);
    }
    else
    {
        ConstructIdentityGauge();
    }
    
    // 로컬 플레이어의 데미지 표시 시스템을 초기화한다.
    if (ULocalPlayer* LocalPlayer = GetOwningLocalPlayer())
    {
        if (UDamageNumberSubsystem* DamageSubsystem =
            LocalPlayer->GetSubsystem<UDamageNumberSubsystem>())
        {
            DamageSubsystem->SetDamageNumberWidgetClass(
                DamageNumberWidgetClass);
        }
    }
}

// 디자이너에 배치된 2번 게이지와 런타임 3번 게이지를 각각 한 번만 연결한다.
void ULostArkHUD::NativeConstruct()
{
    Super::NativeConstruct();
    bPresentationConstructed = true;

    // BP_HUD의 기존 2번 아이콘 위에 1번과 같은 스타일의 쿨다운을 추가한다.
    if (IsValid(GrenadeGaugeBar))
    {
        GrenadeCooldownBar = GrenadeGaugeBar.Get();
    }
    else if (!GrenadeCooldownBar.IsValid())
    {
        GrenadeCooldownBar = CreateSkillCooldownBar(1);
    }

    if (!RapidFireCooldownBar.IsValid())
    {
        RapidFireCooldownBar = CreateSkillCooldownBar(2);
    }
}

// 기존 2번 슬롯의 대체 게이지 생성 방식을 공유해 채움 방향과 색상을 일치시킨다.
UProgressBar* ULostArkHUD::CreateSkillCooldownBar(int32 SlotIndex)
{
    UPanelWidget* SkillGroup = Cast<UPanelWidget>(GetWidgetFromName(TEXT("SkillBoxLeft")));
    UBorder* SkillBorder = IsValid(SkillGroup) ? Cast<UBorder>(SkillGroup->GetChildAt(SlotIndex)) : nullptr;
    UOverlay* SlotOverlay = IsValid(SkillBorder) ? Cast<UOverlay>(SkillBorder->GetContent()) : nullptr;
    if (IsValid(SlotOverlay) && IsValid(WidgetTree) && IsValid(Skill_1_CoolDownBar))
    {
        UProgressBar* Bar = WidgetTree->ConstructWidget<UProgressBar>();
        if (!IsValid(Bar)) { return nullptr; }
        Bar->SetWidgetStyle(Skill_1_CoolDownBar->GetWidgetStyle());
        Bar->SetBarFillType(Skill_1_CoolDownBar->GetBarFillType());
        Bar->SetBarFillStyle(Skill_1_CoolDownBar->GetBarFillStyle());
        Bar->SetFillColorAndOpacity(Skill_1_CoolDownBar->GetFillColorAndOpacity());
        if (SlotIndex == 2)
        {
            Bar->SetRenderOpacity(Skill_1_CoolDownBar->GetRenderOpacity());
            Bar->SetBorderPadding(Skill_1_CoolDownBar->GetBorderPadding());
            Bar->SetPercent(0.f);
        }
        Bar->SetVisibility(ESlateVisibility::HitTestInvisible);
        UOverlaySlot* OverlaySlot = SlotOverlay->AddChildToOverlay(Bar);
        if (!IsValid(OverlaySlot)) { return nullptr; }
        OverlaySlot->SetHorizontalAlignment(HAlign_Fill);
        OverlaySlot->SetVerticalAlignment(VAlign_Fill);
        return Bar;
    }
    return nullptr;
}

void ULostArkHUD::NativeDestruct()
{
    bPresentationConstructed = false;
    UnbindWaveProgress();
    StopIdentityPulse();
    Super::NativeDestruct();
}

void ULostArkHUD::ConstructIdentityGauge()
{
    UBorder* CenterBorder = Cast<UBorder>(GetWidgetFromName(TEXT("SkillBoxCenterBorder")));
    if (!IsValid(CenterBorder) || CenterBorder->GetContent() || !IsValid(WidgetTree)
        || !IsValid(IdentityFrameTexture) || !IsValid(IdentitySkullTexture))
    {
        return;
    }

    // 기존 Canvas 슬롯을 건드리지 않고 Border 내부의 내용을 중앙에 맞춘다.
    UOverlay* FrameOverlay = WidgetTree->ConstructWidget<UOverlay>();
    const UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(CenterBorder->Slot);
    const float ContentScale = IsValid(CanvasSlot)
        ? static_cast<float>(CanvasSlot->GetSize().GetMin() / 150.0) : 1.f;

    const auto AddFillLayer = [](UOverlay* Overlay, UWidget* Widget, FMargin LayerPadding = FMargin(0.f))
    {
        UOverlaySlot* LayerSlot = Overlay->AddChildToOverlay(Widget);
        LayerSlot->SetHorizontalAlignment(HAlign_Fill);
        LayerSlot->SetVerticalAlignment(VAlign_Fill);
        LayerSlot->SetPadding(LayerPadding);
    };
    
    const FMargin GaugeInset(22.f * ContentScale);
    UImage* Background = WidgetTree->ConstructWidget<UImage>();
    FSlateBrush SolidBrush;
    SolidBrush.DrawAs = ESlateBrushDrawType::Image;
    Background->SetBrush(SolidBrush);
    Background->SetColorAndOpacity(FLinearColor::Black);
    AddFillLayer(FrameOverlay, Background, GaugeInset);

    UProgressBar* Progress = WidgetTree->ConstructWidget<UProgressBar>();
    FProgressBarStyle ProgressStyle;
    ProgressStyle.SetBackgroundImage(FSlateNoResource());
    ProgressStyle.SetFillImage(SolidBrush);
    Progress->SetWidgetStyle(ProgressStyle);
    Progress->SetBarFillType(EProgressBarFillType::BottomToTop);
    Progress->SetFillColorAndOpacity(FLinearColor(0.75f, 0.012f, 0.025f, 1.f));
    Progress->SetPercent(0.f);
    AddFillLayer(FrameOverlay, Progress, GaugeInset);
    IdentityProgressBar = Progress;

    UImage* FrameImage = WidgetTree->ConstructWidget<UImage>();
    FrameImage->SetBrushFromTexture(IdentityFrameTexture);
    AddFillLayer(FrameOverlay, FrameImage);

    UOverlay* SkullOverlay = WidgetTree->ConstructWidget<UOverlay>();
    SkullOverlay->SetRenderTransformPivot(FVector2D(0.5, 0.5));
    AddFillLayer(FrameOverlay, SkullOverlay, FMargin(17.f * ContentScale));
    IdentitySkullOverlay = SkullOverlay;

    UImage* DefaultSkull = WidgetTree->ConstructWidget<UImage>();
    DefaultSkull->SetBrushFromTexture(IdentitySkullTexture);
    AddFillLayer(SkullOverlay, DefaultSkull);
    IdentityDefaultSkull = DefaultSkull;

    // 같은 해골의 눈 위치에 기존 발광 텍스처를 겹친 완충 상태를 만든다.
    UOverlay* GlowingSkull = WidgetTree->ConstructWidget<UOverlay>();
    UImage* ChargedSkull = WidgetTree->ConstructWidget<UImage>();
    ChargedSkull->SetBrushFromTexture(IdentitySkullTexture);
    ChargedSkull->SetColorAndOpacity(FLinearColor(1.f, 0.84f, 0.84f, 1.f));
    AddFillLayer(GlowingSkull, ChargedSkull);
    if (IsValid(IdentityEyeGlowTexture))
    {
        for (const float EyeOffset : {-10.5f, 10.5f})
        {
            UImage* Eye = WidgetTree->ConstructWidget<UImage>();
            Eye->SetBrushFromTexture(IdentityEyeGlowTexture);
            Eye->SetDesiredSizeOverride(FVector2D(26.0, 15.0) * ContentScale);
            Eye->SetColorAndOpacity(FLinearColor(1.f, 0.065f, 0.01f, 0.95f));
            Eye->SetRenderTranslation(FVector2D(EyeOffset, -1.5) * ContentScale);
            UOverlaySlot* EyeSlot = GlowingSkull->AddChildToOverlay(Eye);
            EyeSlot->SetHorizontalAlignment(HAlign_Center);
            EyeSlot->SetVerticalAlignment(VAlign_Center);
        }
    }
    AddFillLayer(SkullOverlay, GlowingSkull);
    GlowingSkull->SetVisibility(ESlateVisibility::Hidden);
    IdentityGlowingSkull = GlowingSkull;

    UTextBlock* KeyLabel = WidgetTree->ConstructWidget<UTextBlock>();
    KeyLabel->SetText(FText::AsCultureInvariant(TEXT("Z")));
    FSlateFontInfo KeyFont = KeyLabel->GetFont();
    KeyFont.Size = IdentityKeyFontSize;
    KeyLabel->SetFont(KeyFont);
    KeyLabel->SetColorAndOpacity(FSlateColor(FLinearColor::White));
    UOverlaySlot* LabelSlot = FrameOverlay->AddChildToOverlay(KeyLabel);
    LabelSlot->SetHorizontalAlignment(HAlign_Center);
    LabelSlot->SetVerticalAlignment(VAlign_Bottom);
    LabelSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));

    FrameOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
    CenterBorder->SetContent(FrameOverlay);
    CenterBorder->SetContentColorAndOpacity(FLinearColor::White);
    CenterBorder->SetBrushColor(FLinearColor::Transparent);
    CenterBorder->SetPadding(FMargin(0.f));
}

void ULostArkHUD::UpdateIdentityGauge(float Percent, bool bFull, bool bInitial)
{
    if (!CanApplyPresentation())
    {
        return;
    }

    Percent = FMath::IsFinite(Percent) ? FMath::Clamp(Percent, 0.f, 1.f) : 0.f;
    if (UProgressBar* Progress = IdentityProgressBar.Get())
    {
        Progress->SetPercent(Percent);
    }
    OnIdentityGaugeChanged(Percent, bFull, bInitial);
    if (!CanApplyPresentation() || bFull == bIdentityFull)
    {
        return;
    }

    bIdentityFull = bFull;
    if (UImage* DefaultSkull = IdentityDefaultSkull.Get())
    {
        DefaultSkull->SetVisibility(bFull ? ESlateVisibility::Hidden : ESlateVisibility::Visible);
    }
    if (UOverlay* GlowingSkull = IdentityGlowingSkull.Get())
    {
        GlowingSkull->SetVisibility(bFull ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
    }

    StopIdentityPulse();
    // 초기 연결과 재부착은 현재 상태만 적용하고 충전 연출은 재생하지 않는다.
    if (UWorld* World = GetWorld(); !bInitial && bFull && IdentitySkullOverlay.IsValid()
        && IsValid(World))
    {
        IdentityPulseStart = World->GetTimeSeconds();
        World->GetTimerManager().SetTimer(IdentityPulseTimer, this,
            &ULostArkHUD::UpdateIdentityPulse, 1.f / 60.f, true);
    }
}

void ULostArkHUD::UpdateIdentityPulse()
{
    UWorld* World = GetWorld();
    UOverlay* Skull = IdentitySkullOverlay.Get();
    if (!CanApplyPresentation() || !IsValid(World) || !IsValid(Skull))
    {
        StopIdentityPulse();
        return;
    }

    const double Alpha = (World->GetTimeSeconds() - IdentityPulseStart) / IdentityPulseDuration;
    if (Alpha >= 1.0)
    {
        StopIdentityPulse();
        return;
    }

    const double Scale = 1.0 + 0.16 * FMath::Sin(UE_DOUBLE_PI * Alpha);
    Skull->SetRenderScale(FVector2D(Scale, Scale));
}

void ULostArkHUD::StopIdentityPulse()
{
    if (UWorld* World = GetWorld(); IsValid(World))
    {
        World->GetTimerManager().ClearTimer(IdentityPulseTimer);
    }
    if (UOverlay* Skull = IdentitySkullOverlay.Get())
    {
        Skull->SetRenderScale(FVector2D(1.0, 1.0));
    }
}

void ULostArkHUD::UpdateGrenadeCooldown(float Percent)
{
    if (!CanApplyPresentation())
    {
        return;
    }

    if (UProgressBar* Bar = GrenadeCooldownBar.Get())
    {
        Bar->SetPercent(Percent);
    }
}

// 게임플레이가 전달한 잔여 비율만 표시하고 별도 UI 타이머는 만들지 않는다.
void ULostArkHUD::UpdateRapidFireCooldown(float Percent)
{
    if (CanApplyPresentation() && RapidFireCooldownBar.IsValid())
    {
        RapidFireCooldownBar->SetPercent(Percent);
    }
}

void ULostArkHUD::UpdatePlayerVitals(float HPPercent, float MPPercent)
{
    if (!CanApplyPresentation())
    {
        return;
    }

    HPPercent = FMath::IsFinite(HPPercent) ? FMath::Clamp(HPPercent, 0.f, 1.f) : 0.f;
    MPPercent = FMath::IsFinite(MPPercent) ? FMath::Clamp(MPPercent, 0.f, 1.f) : 0.f;
    if (IsValid(HPBar))
    {
        HPBar->SetPercent(HPPercent);
    }
    if (IsValid(MPBar))
    {
        MPBar->SetPercent(MPPercent);
    }
    OnVitalsChanged(HPPercent, MPPercent);
}
