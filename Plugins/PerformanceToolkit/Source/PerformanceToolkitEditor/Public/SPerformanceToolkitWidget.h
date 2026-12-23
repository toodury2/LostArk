#pragma once

#include "CoreMinimal.h"
#include "MonsterStressTestManager.h"
#include "PerformanceMonitor.h"
#include "Widgets/SCompoundWidget.h"

// 단일 로컬 PIE 세션과 도킹 탭을 연결한다.
class PERFORMANCETOOLKITEDITOR_API SPerformanceToolkitWidget final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SPerformanceToolkitWidget) {}
    SLATE_END_ARGS()

    // 탭의 세 패널과 갱신 콜백을 구성한다.
    void Construct(const FArguments& Arguments);
    // 탭이 닫히면 테스트와 측정을 종료한다.
    virtual ~SPerformanceToolkitWidget() override;

private:
    // 생성 조건과 배치 결과를 표시한다.
    TSharedRef<SWidget> BuildStressTestPanel();
    // 측정값과 경고 기준을 표시한다.
    TSharedRef<SWidget> BuildPerformanceMonitorPanel();
    // 향후 기록 기능의 기본값을 안내한다.
    TSharedRef<SWidget> BuildRecordingPanel();
    // 지정한 간격에만 화면 표본과 세션을 갱신한다.
    EActiveTimerReturnType RefreshPerformanceMetrics(double Now, float Delta);
    // 모호한 다중 월드와 시뮬레이션을 제외한다.
    UWorld* ResolveWorld() const;
    // 기존 세션의 콜백과 임시 액터를 정리한다.
    void EndSession(bool bSimulating);
    // 생성 직전에도 월드 일치 여부를 검사한다.
    bool CanSpawn() const;
    // 런타임 관리자에게 새 배치를 요청한다.
    FReply OnSpawnMonstersClicked();
    // 현재 배치의 제거를 요청한다.
    FReply OnClearMonstersClicked();
    // 최신 표본과 배치 상태를 화면용으로 복사한다.
    void UpdateDisplay();
    // 클래스의 기본 컴포넌트에 맞춰 옵션을 제한한다.
    void SelectClass(const UClass* Class);

    UE::PerformanceToolkit::FPerformanceMonitor Monitor;
    FPerformanceMetrics Display;
    FMonsterStressTestSettings Settings;
    TWeakObjectPtr<UWorld> SessionWorld;
    TWeakObjectPtr<AMonsterStressTestManager> Manager;
    FDelegateHandle EndHandle;
    FText Status;
    bool bPawn = false;
    bool bHasMesh = false;
    bool bCleared = false;
    // 화면 주기와 월드 순회 주기를 분리한다.
    double NextRefresh = 0;
    float RefreshSeconds = 0.25f;
    float SampleSeconds = 1.f;
    // 목표치 대비 경고 구간을 지정한다.
    float TargetFPS = 60.f;
    float WarningPercent = 90.f;
};
