#include "PerformanceMonitor.h"
#include "MonsterStressTestManager.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Misc/CoreDelegates.h"
#include "HAL/PlatformMemory.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"

namespace UE::PerformanceToolkit
{
// 객체 수명이 끝나기 전에 원시 포인터 콜백을 제거한다.
FPerformanceMonitor::~FPerformanceMonitor()
{
    StopMonitoring();
}

// 시작 직후의 불완전한 프레임은 다음 표본의 기준으로만 사용한다.
void FPerformanceMonitor::StartMonitoring(UWorld* World)
{
    StopMonitoring();
    if (IsValid(World) && World->WorldType == EWorldType::PIE)
    {
        ObservedWorld = World;
        FrameHandle = FCoreDelegates::OnEndFrame.AddRaw(this, &FPerformanceMonitor::UpdateMetrics);
    }
}

// 월드 교체 시 이전 측정값이 노출되지 않도록 한다.
void FPerformanceMonitor::StopMonitoring()
{
    FCoreDelegates::OnEndFrame.Remove(FrameHandle);
    FrameHandle.Reset();
    ObservedWorld.Reset();
    TestManager.Reset();
    ResetMetrics();
}

// 누적 프레임과 시간 기준을 함께 비운다.
void FPerformanceMonitor::ResetMetrics()
{
    Metrics = {};
    LastFrame = LastSample = 0;
    FrameCount = 0;
}

// 비용이 큰 조회가 매 프레임 실행되지 않도록 제한한다.
void FPerformanceMonitor::SetSampleInterval(double Seconds)
{
    SampleInterval = FMath::Clamp(Seconds, 0.25, 60.0);
}

// 생성과 정리 직후 개체 수를 동기화한다.
void FPerformanceMonitor::SetManager(AMonsterStressTestManager* Manager)
{
    TestManager = Manager;
    Metrics.ActiveTestMonsterCount = IsValid(Manager) ? Manager->GetActiveMonsterCount() : 0;
}

// 엔진이 제공하지 않은 주기 수는 유효한 시간으로 간주하지 않는다.
static TOptional<double> ReadCycleTime(uint32 Cycles)
{
    return Cycles ? TOptional<double>(FPlatformTime::ToMilliseconds(Cycles)) : TOptional<double>();
}

// 시간 배율의 영향을 피하기 위해 엔진 프레임 종료 사이의 실제 시간을 잰다.
void FPerformanceMonitor::UpdateMetrics()
{
    UWorld* World = ObservedWorld.Get();
    if (!World || World->bIsTearingDown)
    {
        StopMonitoring();
        return;
    }

    const double Now = FPlatformTime::Seconds();
    const double Delta = Now - LastFrame;
    if (LastFrame > 0 && Delta > 0)
    {
        Metrics.ElapsedTime += Delta;
        Metrics.AverageFPS = ++FrameCount / Metrics.ElapsedTime;
        Metrics.FPS = 1.0 / Delta;
        Metrics.FrameTimeMs = Delta * 1000;
        Metrics.GameThreadTimeMs = ReadCycleTime(GGameThreadTime);
        Metrics.RenderThreadTimeMs = ReadCycleTime(GRenderThreadTime);
        Metrics.GPUTimeMs = ReadCycleTime(RHIGetGPUFrameCycles());
    }
    LastFrame = Now;

    if (LastSample == 0 || Now - LastSample >= SampleInterval)
    {
        LastSample = Now;
        const uint64 Bytes = FPlatformMemory::GetStats().UsedPhysical;
        Metrics.MemoryUsageMB = Bytes ? TOptional<double>(Bytes / 1000000.0) : TOptional<double>();
        int32 Count = 0;
        for (TActorIterator<AActor> It(World); It; ++It)
        {
            if (IsValid(*It) && !It->IsActorBeingDestroyed())
            {
                ++Count;
            }
        }
        Metrics.ActiveActorCount = Count;
        Metrics.ActiveTestMonsterCount = TestManager.IsValid() ? TestManager->GetActiveMonsterCount() : 0;
    }
}

}
