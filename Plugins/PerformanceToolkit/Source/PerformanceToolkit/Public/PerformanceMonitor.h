#pragma once

#include "CoreMinimal.h"

class AMonsterStressTestManager;

// 값이 없는 항목은 측정 불가 또는 첫 표본 대기를 의미한다.
struct PERFORMANCETOOLKIT_API FPerformanceMetrics
{
    TOptional<double> FPS, AverageFPS, FrameTimeMs;
    // 에디터 프로세스의 엔진 타이밍과 물리 메모리다.
    TOptional<double> GameThreadTimeMs, RenderThreadTimeMs, GPUTimeMs, MemoryUsageMB;
    // 선택된 월드와 테스트 관리자 범위의 개체 수다.
    TOptional<int32> ActiveActorCount, ActiveTestMonsterCount;
    double ElapsedTime = 0;
};

namespace UE::PerformanceToolkit
{
// 게임 스레드에서 엔진 프레임과 저빈도 월드 통계를 수집한다.
class PERFORMANCETOOLKIT_API FPerformanceMonitor final
{
public:
    // 콜백 소유권이 복제되지 않도록 한다.
    FPerformanceMonitor() = default;
    // 등록된 객체의 복사를 금지한다.
    FPerformanceMonitor(const FPerformanceMonitor&) = delete;
    // 대입으로 기존 핸들을 잃지 않도록 한다.
    FPerformanceMonitor& operator=(const FPerformanceMonitor&) = delete;
    // 등록된 프레임 콜백을 정리한다.
    ~FPerformanceMonitor();
    // 중복 등록을 막고 새 월드 측정을 시작한다.
    void StartMonitoring(UWorld* World);
    // 이전 월드의 표본과 참조를 폐기한다.
    void StopMonitoring();
    // 평균 계산의 시작점을 초기화한다.
    void ResetMetrics();
    // 프레임 종료 시 최신 표본을 만든다.
    void UpdateMetrics();
    // 월드 순회와 메모리 조회의 최소 간격을 지정한다.
    void SetSampleInterval(double Seconds);
    // 테스트 개체 수를 제공할 관리자를 지정한다.
    void SetManager(AMonsterStressTestManager* Manager);
    // 읽기 전용 스냅샷을 제공한다.
    const FPerformanceMetrics& GetMetrics() const { return Metrics; }
    // 콜백 등록 상태를 반환한다.
    bool IsMonitoring() const { return FrameHandle.IsValid(); }

private:
    FPerformanceMetrics Metrics;
    TWeakObjectPtr<UWorld> ObservedWorld;
    TWeakObjectPtr<AMonsterStressTestManager> TestManager;
    FDelegateHandle FrameHandle;
    // 실제 경과 시간으로 평균을 구하고 느린 표본만 별도로 제한한다.
    double LastFrame = 0, LastSample = 0, SampleInterval = 1;
    uint64 FrameCount = 0;
};

}
