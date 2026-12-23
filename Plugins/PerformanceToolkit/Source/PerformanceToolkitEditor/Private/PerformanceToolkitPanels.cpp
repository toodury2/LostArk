#include "SPerformanceToolkitWidget.h"
#include "PropertyCustomizationHelpers.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Text/STextBlock.h"

namespace PerformanceToolkitPanels
{
    // 좁은 도킹 영역에서도 입력 칸의 시작 위치를 맞춘다.
    static TSharedRef<SWidget> Row(const TCHAR* Label, TSharedRef<SWidget> Control)
    {
        return SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SBox).WidthOverride(165)[SNew(STextBlock).Text(FText::FromString(Label))]]
            + SHorizontalBox::Slot().FillWidth(1)[Control];
    }

    // 에디터 기본 글꼴로 영역을 구분한다.
    static TSharedRef<SWidget> Heading(const TCHAR* Label)
    {
        return SNew(STextBlock).Font(FAppStyle::GetFontStyle("HeadingExtraSmall"))
            .Text(FText::FromString(Label));
    }

    // 설정 원본에 직접 연결해 프리셋과 입력값의 불일치를 방지한다.
    template<typename T>
    static TSharedRef<SWidget> Number(T& Value, T Minimum, T Maximum)
    {
        return SNew(SSpinBox<T>).MinValue(Minimum).MaxValue(Maximum)
            .Value_Lambda([&Value] { return Value; })
            .OnValueChanged_Lambda([&Value](T NewValue) { Value = NewValue; });
    }

    // 지원하지 않는 설정은 원래 값을 보이되 변경을 차단한다.
    static TSharedRef<SWidget> Option(const TCHAR* Label, bool& Value, const bool* Supported, const TCHAR* Hint)
    {
        return SNew(SCheckBox).ToolTipText(FText::FromString(Hint))
            .IsEnabled_Lambda([Supported] { return Supported && *Supported; })
            .IsChecked_Lambda([&Value] { return Value ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
            .OnCheckStateChanged_Lambda([&Value](ECheckBoxState State) { Value = State == ECheckBoxState::Checked; })
            [SNew(STextBlock).Text(FText::FromString(Label))];
    }
}

// 배치에 적용할 클래스와 조건을 편집한다.
TSharedRef<SWidget> SPerformanceToolkitWidget::BuildStressTestPanel()
{
    using namespace PerformanceToolkitPanels;
    auto Presets = SNew(SHorizontalBox);
    for (int32 Count : {10, 50, 100, 200, 500})
    {
        Presets->AddSlot().Padding(2)
        [
            SNew(SButton).HAlign(HAlign_Center).Text(FText::AsNumber(Count))
            .OnClicked_Lambda([this, Count]
            {
                Settings.MonsterCount = Count;
                return FReply::Handled();
            })
        ];
    }
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 6)[Heading(TEXT("Monster Stress Test"))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 3)
        [
            Row(TEXT("Monster Class"), SNew(SClassPropertyEntryBox).MetaClass(AActor::StaticClass())
                .DisallowedClasses(TArray<const UClass*>{ AMonsterStressTestManager::StaticClass() })
                .SelectedClass_Lambda([this]() -> const UClass* { return Settings.MonsterClass.Get(); })
                .OnSetClass(this, &SPerformanceToolkitWidget::SelectClass))
        ]
        + SVerticalBox::Slot().AutoHeight()[Row(TEXT("Monster Count"), Number(Settings.MonsterCount, 1, 500))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 4)
        [
            SNew(SSlider).MinValue(1).MaxValue(500).StepSize(1)
            .Value_Lambda([this] { return float(Settings.MonsterCount); })
            .OnValueChanged_Lambda([this](float Value) { Settings.MonsterCount = FMath::RoundToInt(Value); })
        ]
        + SVerticalBox::Slot().AutoHeight()[Presets]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 4)
        [Row(TEXT("Spawn Radius (cm)"), Number(Settings.SpawnRadius, 1.f, 1000000.f))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 2)
        [Option(TEXT("Enable AI"), Settings.bEnableAI, &bPawn, TEXT("폰 전용. 끄면 폰 틱과 기본 AI 두뇌 및 이동 요청을 중단합니다."))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 2)
        [Option(TEXT("Enable Attack · 독립 제어 미지원"), Settings.bEnableAttack, nullptr, TEXT("원본 클래스의 공격 규칙을 유지합니다."))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 2)
        [Option(TEXT("Enable Animation"), Settings.bEnableAnimation, &bHasMesh, TEXT("기본 스켈레탈 메시가 있는 클래스에서 재생을 일시 정지합니다. 몽타주 이벤트도 지연될 수 있습니다."))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 6)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().Padding(2)
            [SNew(SButton).Text(FText::FromString(TEXT("Spawn Monsters"))).HAlign(HAlign_Center)
                .ToolTipText(FText::FromString(TEXT("단일 PIE 플레이어와 클래스가 필요합니다. 기존 배치를 먼저 정리하세요.")))
                .IsEnabled(this, &SPerformanceToolkitWidget::CanSpawn)
                .OnClicked(this, &SPerformanceToolkitWidget::OnSpawnMonstersClicked)]
            + SHorizontalBox::Slot().Padding(2)
            [SNew(SButton).Text(FText::FromString(TEXT("Clear Monsters"))).HAlign(HAlign_Center)
                .IsEnabled_Lambda([this] { return Manager.IsValid() && Display.ActiveTestMonsterCount.Get(0) > 0; })
                .OnClicked(this, &SPerformanceToolkitWidget::OnClearMonstersClicked)]
        ]
        + SVerticalBox::Slot().AutoHeight()
        [SNew(STextBlock).AutoWrapText(true).Text_Lambda([this] { return Status; })];
}

// 화면에 복사한 표본만 읽고 경고 색상은 목표 FPS 기준으로 결정한다.
TSharedRef<SWidget> SPerformanceToolkitWidget::BuildPerformanceMonitorPanel()
{
    using namespace PerformanceToolkitPanels;
    auto Grid = SNew(SWrapBox).UseAllottedSize(true);
    // 값이 없는 항목에는 단위나 상태 색상을 붙이지 않는다.
    auto AddMetric = [this, Grid](const TCHAR* Label, const auto* Value, const TCHAR* Unit, bool bPrimary = false)
    {
        Grid->AddSlot().Padding(3, 6)
        [
            SNew(SBox).MinDesiredWidth(135)
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(Label))]
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(STextBlock).Font(FAppStyle::GetFontStyle(bPrimary ? "HeadingMedium" : "NormalFont"))
                    .Text_Lambda([Value, Unit]
                    {
                        return FText::FromString(Value->IsSet() ?
                            FString::Printf(TEXT("%s%s"), *FText::AsNumber(Value->GetValue()).ToString(), Unit) : FString(TEXT("N/A")));
                    })
                    .ColorAndOpacity_Lambda([this, bPrimary]
                    {
                        if (!bPrimary || !Display.FPS.IsSet())
                        {
                            return FSlateColor::UseForeground();
                        }
                        const double FPS = Display.FPS.GetValue();
                        return FSlateColor(FPS >= TargetFPS ? FLinearColor::Green :
                            FPS >= TargetFPS * WarningPercent / 100.f ? FLinearColor::Yellow : FLinearColor::Red);
                    })
                ]
            ]
        ];
    };
    AddMetric(TEXT("Current FPS"), &Display.FPS, TEXT(" FPS"), true);
    AddMetric(TEXT("Frame Time"), &Display.FrameTimeMs, TEXT(" ms"), true);
    AddMetric(TEXT("Average FPS"), &Display.AverageFPS, TEXT(" FPS"));
    AddMetric(TEXT("Game Thread"), &Display.GameThreadTimeMs, TEXT(" ms"));
    AddMetric(TEXT("Render Thread"), &Display.RenderThreadTimeMs, TEXT(" ms"));
    AddMetric(TEXT("GPU"), &Display.GPUTimeMs, TEXT(" ms"));
    AddMetric(TEXT("Process Memory"), &Display.MemoryUsageMB, TEXT(" MB"));
    AddMetric(TEXT("Active Actors"), &Display.ActiveActorCount, TEXT(""));
    AddMetric(TEXT("Active Test Monsters"), &Display.ActiveTestMonsterCount, TEXT(""));
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()[Heading(TEXT("Performance Monitor"))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 4)
        [SNew(STextBlock).AutoWrapText(true).Text(FText::FromString(TEXT("시간과 메모리는 에디터 포함 프로세스 기준입니다. 액터 수는 PIE 월드 기준입니다.")))]
        + SVerticalBox::Slot().AutoHeight()[Grid]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Row(TEXT("목표 FPS"), Number(TargetFPS, 1.f, 1000.f))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Row(TEXT("경고 하한 (목표 %)"), Number(WarningPercent, 1.f, 99.f))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Row(TEXT("화면 갱신 (초)"), Number(RefreshSeconds, 0.05f, 5.f))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Row(TEXT("메모리·액터 갱신 (초)"), Number(SampleSeconds, 0.25f, 60.f))];
}

// 시드는 수동 배치에도 적용하고 나머지 기록 기능은 비활성화한다.
TSharedRef<SWidget> SPerformanceToolkitWidget::BuildRecordingPanel()
{
    using namespace PerformanceToolkitPanels;
    auto Buttons = SNew(SWrapBox).UseAllottedSize(true).IsEnabled(false);
    for (const TCHAR* Label : {TEXT("Start Recording"), TEXT("Stop Recording"), TEXT("Export Results"), TEXT("Reset Results")})
    {
        Buttons->AddSlot().Padding(2)[SNew(SButton).Text(FText::FromString(Label))];
    }
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()[Heading(TEXT("Performance Recording · 준비 중"))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 6)[Row(TEXT("Random Seed"), Number(Settings.RandomSeed, MIN_int32, MAX_int32))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 4)
        [SNew(STextBlock).IsEnabled(false).AutoWrapText(true).Text(FText::FromString(TEXT("Warmup 10 s    Duration 60 s    Repeat Count 3")))]
        + SVerticalBox::Slot().AutoHeight()[Buttons];
}
