#include "Modules/ModuleManager.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "Widgets/Docking/SDockTab.h"
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"
#include "SPerformanceToolkitWidget.h"

// 창 메뉴의 단일 도킹 탭을 관리한다.
class FPerformanceToolkitEditorModule final : public IModuleInterface
{
    const FName TabId = TEXT("PerformanceToolkit");

    // 명령줄 작업에서는 슬레이트를 초기화하지 않는다.
    virtual void StartupModule() override
    {
        if (!IsRunningCommandlet())
        {
            FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TabId,
                FOnSpawnTab::CreateRaw(this, &FPerformanceToolkitEditorModule::OpenTab))
                .SetDisplayName(FText::FromString(TEXT("Performance Toolkit")))
                .SetGroup(WorkspaceMenu::GetMenuStructure().GetDeveloperToolsProfilingCategory());
        }
    }

    // 모듈 코드가 해제되기 전에 위젯과 생성 콜백을 분리한다.
    virtual void ShutdownModule() override
    {
        if (!IsRunningCommandlet() && FSlateApplication::IsInitialized())
        {
            auto Tabs = FGlobalTabmanager::Get();
            Tabs->UnregisterNomadTabSpawner(TabId);
            if (auto Tab = Tabs->FindExistingLiveTab(FTabId(TabId)))
            {
                Tab->SetContent(SNullWidget::NullWidget);
                Tab->RequestCloseTab();
            }
        }
    }

    // 탭 수명 동안 하나의 측정 세션을 유지한다.
    TSharedRef<SDockTab> OpenTab(const FSpawnTabArgs&)
    {
        return SNew(SDockTab).TabRole(ETabRole::NomadTab)[SNew(SPerformanceToolkitWidget)];
    }
};

IMPLEMENT_MODULE(FPerformanceToolkitEditorModule, PerformanceToolkitEditor)
