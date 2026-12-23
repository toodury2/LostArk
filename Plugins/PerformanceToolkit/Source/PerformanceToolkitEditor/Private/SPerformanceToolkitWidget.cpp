#include "SPerformanceToolkitWidget.h"
#include "Editor.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Components/SkeletalMeshComponent.h"
#include "Widgets/Layout/SScrollBox.h"

// 권한이 있는 단일 PIE 게임 월드만 반환한다.
UWorld* SPerformanceToolkitWidget::ResolveWorld() const
{
    if (!GEditor || GEditor->IsSimulateInEditorInProgress())
    {
        return nullptr;
    }
    UWorld* Result = nullptr;
    for (const FWorldContext& Context : GEditor->GetWorldContexts())
    {
        if (Context.WorldType == EWorldType::PIE)
        {
            UWorld* World = Context.World();
            if (Result || !IsValid(World) || World->bIsTearingDown || !World->HasBegunPlay() ||
                World->GetNetMode() != NM_Standalone)
            {
                return nullptr;
            }
            Result = World;
        }
    }
    return Result;
}

// 기존 PIE 도중 열린 탭도 첫 갱신에서 연결한다.
void SPerformanceToolkitWidget::Construct(const FArguments& Arguments)
{
    EndHandle = FEditorDelegates::EndPIE.AddSP(this, &SPerformanceToolkitWidget::EndSession);
    RegisterActiveTimer(0.05f, FWidgetActiveTimerDelegate::CreateSP(this, &SPerformanceToolkitWidget::RefreshPerformanceMetrics));
    ChildSlot
    [
        SNew(SScrollBox)
        + SScrollBox::Slot().Padding(10)[BuildStressTestPanel()]
        + SScrollBox::Slot().Padding(10)[BuildPerformanceMonitorPanel()]
        + SScrollBox::Slot().Padding(10)[BuildRecordingPanel()]
    ];
}

// 위젯 소유 활성 타이머는 슬레이트가 함께 해제한다.
SPerformanceToolkitWidget::~SPerformanceToolkitWidget()
{
    FEditorDelegates::EndPIE.Remove(EndHandle);
    EndSession(false);
}

// 월드가 사라지기 전에 관리자와 프레임 콜백을 해제한다.
void SPerformanceToolkitWidget::EndSession(bool bSimulating)
{
    Monitor.StopMonitoring();
    if (Manager.IsValid() && SessionWorld.IsValid() && !SessionWorld->bIsTearingDown)
    {
        Manager->Destroy();
    }
    Manager.Reset();
    SessionWorld.Reset();
    bCleared = false;
    UpdateDisplay();
}

// 느린 화면 갱신과 엔진 프레임 수집을 분리한다.
EActiveTimerReturnType SPerformanceToolkitWidget::RefreshPerformanceMetrics(double Now, float Delta)
{
    if (Now >= NextRefresh)
    {
        NextRefresh = Now + RefreshSeconds;
        UWorld* World = ResolveWorld();
        if (World != SessionWorld.Get() || SessionWorld.IsStale() || (World && !Monitor.IsMonitoring()))
        {
            EndSession(false);
            if (World)
            {
                SessionWorld = World;
                Monitor.StartMonitoring(World);
            }
        }
        Monitor.SetSampleInterval(SampleSeconds);
        UpdateDisplay();
    }
    return EActiveTimerReturnType::Continue;
}

// 생성 실적과 현재 남은 개체를 구분한다.
void SPerformanceToolkitWidget::UpdateDisplay()
{
    Display = Monitor.GetMetrics();
    if (!SessionWorld.IsValid())
    {
        Status = FText::FromString(TEXT("단일 로컬 PIE 대기 중"));
        return;
    }
    const int32 Requested = Manager.IsValid() ? Manager->GetRequestedCount() : 0;
    const int32 Spawned = Manager.IsValid() ? Manager->GetSpawnedCount() : 0;
    const int32 Active = Display.ActiveTestMonsterCount.Get(0);
    const TCHAR* State = Active ? (bCleared ? TEXT("제거 미완료") : TEXT("실행 중")) :
        bCleared ? TEXT("정리 완료") : !Requested ? TEXT("준비") : Spawned ? TEXT("종료") : TEXT("생성 실패");
    Status = FText::FromString(FString::Printf(TEXT("%s  |  요청 %d  성공 %d  실패 %d  활성 %d"),
        State, Requested, Spawned, Requested - Spawned, Active));
}

// 선택한 클래스의 폰 여부와 기본 메시 지원을 확인한다.
void SPerformanceToolkitWidget::SelectClass(const UClass* Class)
{
    Settings.MonsterClass = TSoftClassPtr<AActor>(FSoftObjectPath(Class));
    const AActor* Default = Class ? Cast<AActor>(Class->GetDefaultObject()) : nullptr;
    bPawn = IsValid(Default) && Default->IsA<APawn>();
    bHasMesh = IsValid(Default) && IsValid(Default->FindComponentByClass<USkeletalMeshComponent>());
    Settings.bEnableAI = Settings.bEnableAnimation = true;
}

// 버튼에서 고빈도 개체 순회 없이 마지막 활성 표본을 사용한다.
bool SPerformanceToolkitWidget::CanSpawn() const
{
    UWorld* World = SessionWorld.Get();
    if (!World || World != ResolveWorld() || Settings.MonsterClass.IsNull() ||
        Display.ActiveTestMonsterCount.Get(0) > 0)
    {
        return false;
    }
    APlayerController* Player = World->GetFirstPlayerController();
    return IsValid(Player) && IsValid(Player->GetPawn());
}

// 관리자를 한 번만 만들고 실제 생성은 런타임에 위임한다.
FReply SPerformanceToolkitWidget::OnSpawnMonstersClicked()
{
    if (CanSpawn())
    {
        if (!Manager.IsValid())
        {
            Manager = SessionWorld->SpawnActor<AMonsterStressTestManager>();
        }
        if (Manager.IsValid())
        {
            bCleared = false;
            Manager->SpawnTestMonsters(Settings);
            Monitor.SetManager(Manager.Get());
            UpdateDisplay();
        }
        else
        {
            Status = FText::FromString(TEXT("관리자 생성 실패"));
        }
    }
    return FReply::Handled();
}

// 직접 생성한 배치만 정리하고 결과를 즉시 반영한다.
FReply SPerformanceToolkitWidget::OnClearMonstersClicked()
{
    if (Manager.IsValid() && SessionWorld.IsValid() && SessionWorld.Get() == ResolveWorld())
    {
        Manager->ClearTestMonsters();
        bCleared = true;
        Monitor.SetManager(Manager.Get());
        UpdateDisplay();
    }
    return FReply::Handled();
}
