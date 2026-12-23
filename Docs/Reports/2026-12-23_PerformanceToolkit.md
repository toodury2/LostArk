# Performance Toolkit 구현 보고서

2026-12-23 · LostArk · Unreal Engine 5.8 · 정적 검토

## 변경 범위

프로젝트 루트의 AGENTS.md, LostArk.uproject의 EngineAssociation 5.8과 LostArk 모듈, Source/LostArkEditor.Target.cs의 LostArkEditor 타깃, Plugins 및 Docs/Reports 구성을 확인했다. 신규 프로젝트 플러그인 파일 12개와 이 보고서를 추가했다. 기존 코드, 설정, .uproject, 엔진, 레벨과 블루프린트에 변경을 가하지 않았다. 기존 설정값 이전이나 재입력은 없다. 커밋과 푸시는 하지 않았다.

Plugins/PerformanceToolkit/PerformanceToolkit.uplugin에서 EnabledByDefault를 켰다. 프로젝트별 비활성화 설정이 있으면 에디터에서 플러그인을 켜야 한다. 아래 경로는 Plugins/PerformanceToolkit/Source 기준이다.

| 신규 경로 | 책임 |
|---|---|
| PerformanceToolkit/PerformanceToolkit.Build.cs 및 Private/PerformanceToolkit.cpp | Default 런타임 모듈. Core, CoreUObject, Engine을 공개하고 NavigationSystem, AIModule, RenderCore, RHI를 내부에서 사용한다. |
| PerformanceToolkit/Public/PerformanceMonitor.h 및 Private/PerformanceMonitor.cpp | FPerformanceMetrics의 선택적 표본, UE::PerformanceToolkit::FPerformanceMonitor의 시작·정지·초기화·집계. UnrealEd 내부의 동명 클래스와 분리했다. |
| PerformanceToolkit/Public/MonsterStressTestManager.h 및 Private/MonsterStressTestManager.cpp | FMonsterStressTestSettings의 검증과 AMonsterStressTestManager의 생성·추적·제거. 설정은 탭 수명의 일반 구조체이며 저장된 BP 프로퍼티가 없다. |
| PerformanceToolkitEditor/PerformanceToolkitEditor.Build.cs 및 Private/PerformanceToolkitEditor.cpp | PostEngineInit 에디터 모듈. Slate, SlateCore, 런타임 모듈과 UnrealEd, PropertyEditor, WorkspaceMenuStructure 사용. 프로파일링 메뉴에 Nomad 탭을 등록하고 종료 시 해제한다. |
| PerformanceToolkitEditor/Public/SPerformanceToolkitWidget.h 및 Private/SPerformanceToolkitWidget.cpp | SPerformanceToolkitWidget의 세션 연결, 버튼 요청, 상태 표시 및 EndPIE 처리. |
| PerformanceToolkitEditor/Private/PerformanceToolkitPanels.cpp | 테스트, 모니터, 기록 패널의 Slate 배치와 값 바인딩. |

## 측정 정의와 해석

설치 경로 C:/Program Files/Epic Games/UE_5.8/Engine/Source 아래의 Runtime/Core/Public/Misc/CoreDelegates.h, Runtime/RenderCore/Public/RenderTimer.h, Runtime/RHI/Public/DynamicRHI.h 및 Private/GPUProfiler.cpp, Runtime/Engine/Private/World.cpp를 대조했다. 시각적 stat 출력은 읽지 않는다.

| 항목 | 출처와 단위 |
|---|---|
| FPS, FrameTimeMs | FCoreDelegates::OnEndFrame에서 FPlatformTime::Seconds()의 연속 차이 Δ를 구해 1/Δ와 1000Δ를 표시한다. 첫 프레임은 기준점이다. |
| AverageFPS, ElapsedTime | 연결 후 유효 프레임 간격 수를 누적 실제 초로 나눈다. 생성 전 대기와 생성 부하도 포함한다. 배치별 평균은 제공하지 않는다. |
| GameThreadTimeMs, RenderThreadTimeMs | GGameThreadTime, GRenderThreadTime을 FPlatformTime::ToMilliseconds로 변환한다. 뷰포트가 갱신한 유휴 제외 엔진 시간이다. |
| GPUTimeMs | RHIGetGPUFrameCycles()의 최근 GPU 프레임 주기를 ms로 변환한다. 비동기 결과이므로 표시 프레임과 다를 수 있다. |
| MemoryUsageMB | FPlatformMemory::GetStats().UsedPhysical / 1,000,000. 에디터와 PIE를 합친 프로세스 물리 메모리다. |
| ActiveActorCount | 선택 월드의 TActorIterator 순회에서 유효하고 파괴 중이 아닌 액터. 관리자, 컨트롤러 등도 포함한다. GetActorCount는 배열 길이를 합산하므로 사용하지 않았다. |
| ActiveTestMonsterCount | 관리자 약한 참조 중 유효하고 파괴 중이 아닌 액터. 사망 연출 중 아직 파괴되지 않은 액터도 포함한다. |

프레임은 에디터 전체 기준이며 게임 단독 시간과 다르다. 일시정지나 백그라운드 제한도 영향을 준다. 뷰포트 갱신 중단 시 마지막 스레드·GPU 값이 남을 수 있다. 미수집 및 0인 시간 주기와 메모리는 N/A다. 개체 수 0은 유효하다. 화면 기본 0.25초(0.05~5), 메모리·개체 기본 1초(0.25~60)다. 활성 타이머는 0.05초마다 갱신 시점을 확인한다. 현재 FPS와 프레임 시간은 기본 60 FPS 이상 녹색, 목표의 90% 이상 목표 미만 노란색, 그 아래 빨간색이다. 두 기준은 탭에서 변경한다.

## 테스트와 기존 게임 연결

- Source/LostArk/private/Level/Crystal.cpp의 OnCrystalDestroyed 호출과 Level/WaveManager.cpp의 SpawnMonsterWave, SetWaveManager, OnMonsterKilled 경로를 확인했다. 새 관리자는 기존 웨이브 등록 함수를 호출하지 않는다. Player/LostArkCharacter.cpp의 MinimapCapture, 폭탄 생성 및 Player/LostArkHUD.cpp의 UpdateBombCooldown 등 기존 경로에 개입하지 않는다.
- Monster/BaseMonster.cpp의 ABaseMonster는 ACharacter 기반이고 자동 AI 빙의와 BeginPlay의 FindTarget, Tick의 MoveToTarget 및 Attack을 사용한다. 실제 플레이어에게 피해를 줄 수 있다. 별도 테스트 맵 사용을 권장한다. 일반 게임 몬스터도 기존 로직에 따라 테스트 개체와 상호작용한다.
- ResolveWorld는 시작된 단일 로컬 PIE 월드만 허용한다. 시뮬레이션, 다중 PIE, 네트워크, 별도 프로세스와 원격 실행은 지원하지 않는다. 탭 종료 또는 EndPIE에서 StopMonitoring과 관리자 정리를 수행한다. 월드 해체 중에는 엔진에 정리를 맡긴다.
- 기본 클래스는 미선택이다. MonsterCount 기본 100, 범위 1~500, 프리셋 10/50/100/200/500이다. SpawnRadius 기본 2000 cm, 범위 1~1,000,000 cm다. RandomSeed 기본 12345로 FRandomStream 원판 후보를 재현한다. 플레이어 위치, 내비게이션, 충돌 및 AI 결과까지 결정적이지는 않다.
- SpawnTestMonsters는 첫 플레이어 폰 중심으로 요청당 후보 하나를 검사한다. 폰은 ProjectPointToNavigation 범위 (100,100,500) cm와 반경을 검사하고 GetDefaultHalfHeight에 2 cm를 더한다. 플레이어 자동 빙의 폰은 거부한다. 일반 액터는 플레이어 높이에 배치하므로 자체 배치 조건이 적합한 클래스만 선택한다. DontSpawnIfColliding으로 충돌을 피하며 재시도하지 않는다. 요청·초기화 성공·실패·현재 활성 수를 구분하고 실패 원인을 Output Log에 집계한다. 기존 배치가 남으면 추가 생성하지 않는다.
- ApplyTestSettings는 AI 기본 켜짐에서 폰의 AAIController를 확인하고 필요하면 SpawnDefaultController를 호출한다. 끄면 생성 직후 폰 Tick, AI 이동 요청과 Brain 로직을 중지한다. BeginPlay 및 임의 타이머, 커스텀 컴포넌트까지 차단하지 않는다. 폰 이외에는 비활성화한다. Enable Attack은 기본 체크 상태로 고정했다. 독립 제어에는 별도 프로젝트 어댑터가 필요하다.
- Enable Animation 기본 켜짐은 원본을 유지한다. 기본 스켈레탈 메시가 확인될 때만 변경 가능하며 끄면 bPauseAnims를 지정한다. 생성 몽타주 종료와 공격 노티파이도 지연될 수 있어 AI와 애니메이션 비용이 완전히 분리되지 않는다.
- ClearTestMonsters는 직접 생성한 액터만 제거한다. 자체 생성된 이펙트나 사용자 정의 컨트롤러의 수명은 해당 클래스에 달려 있다. 저빈도 집계 사이에는 파괴 반영이 지연될 수 있다.
- 동기 클래스 로드, 한 프레임의 대량 생성, 내비게이션 투영, 충돌 검사와 기존 BaseMonster의 상호 캡슐 무시 목록 순회가 순간 부하를 만든다. 후자는 개체 수에 따라 전체 작업량이 제곱에 가깝게 증가할 수 있다. 주기적인 월드 순회와 Slate 갱신도 측정 비용에 포함된다.

## 남은 검증과 에디터 절차

정적 검토에서 플러그인 JSON 파싱, 등록 모듈, 공개 API 선언, 참조 방향과 정리 경로를 확인했다. 전체 git status는 기존 Content/Effects/NS_GroundSmash.uasset의 Git LFS 임시 파일 접근 거부로 실패해 변경 대상 경로만 조회했다. 해당 애셋은 수정하지 않았다.

사용자 요청에 따라 정식 빌드, UHT, 블루프린트 컴파일, PIE, 자동화 테스트, 패키징은 전부 **미실행**이다. 컴파일 성공, 메뉴 노출, 성능 수치 정확도와 실제 정리 결과는 확인되지 않았다.

1. 에디터 종료 후 UE 5.8에서 LostArkEditor Win64 Development를 정식 빌드한다. 플러그인 활성화와 창 메뉴의 프로파일링 그룹에서 Performance Toolkit 탭을 확인한다.
2. PIE 전 생성 차단과 N/A를 확인한다. 플레이어와 NavMesh가 있는 단일 PIE에서 탭을 열고 /Game/Blueprints/Monster/BP_NormalMonster 또는 BP_RareMonster를 선택한다. 파일 존재만 확인했으며 실제 부모 클래스와 저장 설정은 에디터에서 확인해야 한다.
3. 10개부터 시작해 각 프리셋을 정리 후 반복한다. 실패 수와 로그, 사망 후 활성 수 감소, 기존 웨이브 보존, AI·애니메이션 설정, 입력·공격·BombGun·Crystal·HUD·미니맵을 확인한다.
4. stat unit 및 Insights와 측정 범위를 맞춰 비교한다. 탭 닫기, 다시 열기, PIE 종료와 재시작, 다중 PIE 차단, NavMesh 누락과 밀집 충돌을 점검한다.
5. 다음 단계에서 워밍업 10초, 측정 60초, 반복 3회의 실행과 기록 시작·중지, CSV 내보내기, 초기화, 결과 비교와 회귀 탐지를 구현한다. 현재 해당 설정과 버튼은 비활성이고 시드만 수동 테스트에 적용된다.

## 부록 · 생성 파일 전체 코드

### Plugins/PerformanceToolkit/PerformanceToolkit.uplugin

~~~
{
    "FileVersion": 3,
    "Version": 1,
    "VersionName": "0.1",
    "FriendlyName": "Performance Toolkit",
    "Category": "Profiling",
    "EnabledByDefault": true,
    "CanContainContent": false,
    "Modules": [
        { "Name": "PerformanceToolkit", "Type": "Runtime", "LoadingPhase": "Default" },
        { "Name": "PerformanceToolkitEditor", "Type": "Editor", "LoadingPhase": "PostEngineInit" }
    ]
}

~~~

### Plugins/PerformanceToolkit/Source/PerformanceToolkit/PerformanceToolkit.Build.cs

~~~
using UnrealBuildTool;

// 게임 월드 계측과 테스트 액터에 필요한 모듈을 연결한다.
public class PerformanceToolkit : ModuleRules
{
    // 외부 헤더에서 사용하지 않는 의존성은 내부로 제한한다.
    public PerformanceToolkit(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new[] { "NavigationSystem", "AIModule", "RenderCore", "RHI" });
    }
}

~~~

### Plugins/PerformanceToolkit/Source/PerformanceToolkit/Private/MonsterStressTestManager.cpp

~~~
#include "MonsterStressTestManager.h"
#include "AIController.h"
#include "BrainComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "NavigationSystem.h"

// 수치 입력을 검증하고 지원하지 않는 공격 변경을 막는다.
void FMonsterStressTestSettings::Validate()
{
    MonsterCount = FMath::Clamp(MonsterCount, 1, 500);
    SpawnRadius = FMath::IsFinite(SpawnRadius) ? FMath::Clamp(SpawnRadius, 1.f, 1000000.f) : 2000.f;
    bEnableAttack = true;
}

// 별도 틱 없이 요청 시에만 동작한다.
AMonsterStressTestManager::AMonsterStressTestManager()
{
    PrimaryActorTick.bCanEverTick = false;
}

// 유효한 테스트 액터만 집계하며 다른 월드의 액터는 검색하지 않는다.
int32 AMonsterStressTestManager::GetActiveMonsterCount() const
{
    int32 Count = 0;
    for (const auto& Entry : Monsters)
    {
        if (Entry.IsValid() && !Entry->IsActorBeingDestroyed())
        {
            ++Count;
        }
    }
    return Count;
}

// 제거가 거절된 액터는 다음 정리 요청을 위해 남겨 둔다.
void AMonsterStressTestManager::ClearTestMonsters()
{
    for (int32 Index = Monsters.Num() - 1; Index >= 0; --Index)
    {
        AActor* Actor = Monsters[Index].Get();
        if (!Actor || Actor->IsActorBeingDestroyed() || Actor->Destroy())
        {
            Monsters.RemoveAtSwap(Index);
        }
    }
}

// 월드 자체가 종료 중이면 엔진의 일괄 정리에 맡긴다.
void AMonsterStressTestManager::EndPlay(const EEndPlayReason::Type Reason)
{
    if (GetWorld() && !GetWorld()->bIsTearingDown)
    {
        ClearTestMonsters();
    }
    Monsters.Reset();
    Super::EndPlay(Reason);
}

// 기본 AI를 확보하거나 폰 자체의 판단과 컨트롤러 로직을 중단한다.
bool AMonsterStressTestManager::ApplyTestSettings(AActor& Actor, const FMonsterStressTestSettings& Settings)
{
    if (APawn* Pawn = Cast<APawn>(&Actor))
    {
        if (Settings.bEnableAI && !IsValid(Pawn->GetController()))
        {
            Pawn->SpawnDefaultController();
        }
        if (!IsValid(Pawn))
        {
            return false;
        }
        AAIController* Controller = Cast<AAIController>(Pawn->GetController());
        if (Settings.bEnableAI && !IsValid(Controller))
        {
            return false;
        }
        if (!Settings.bEnableAI)
        {
            Pawn->SetActorTickEnabled(false);
            if (IsValid(Controller))
            {
                Controller->StopMovement();
                if (UBrainComponent* Brain = Controller->GetBrainComponent(); IsValid(Brain))
                {
                    Brain->StopLogic(TEXT("Performance Toolkit"));
                }
            }
        }
    }
    if (IsValid(&Actor) && !Settings.bEnableAnimation)
    {
        TInlineComponentArray<USkeletalMeshComponent*> Meshes(&Actor);
        for (USkeletalMeshComponent* Mesh : Meshes)
        {
            if (IsValid(Mesh))
            {
                Mesh->bPauseAnims = true;
            }
        }
    }
    return IsValid(&Actor) && !Actor.IsActorBeingDestroyed();
}

// 플레이어 주변 원판에서 시드로 후보를 뽑고 폰은 내비게이션 위에 배치한다.
void AMonsterStressTestManager::SpawnTestMonsters(FMonsterStressTestSettings Settings)
{
    UWorld* World = GetWorld();
    if (!IsValid(World) || World->WorldType != EWorldType::PIE || World->bIsTearingDown ||
        !World->HasBegunPlay() || World->GetNetMode() != NM_Standalone || IsTestActive())
    {
        return;
    }
    Settings.Validate();
    Monsters.Reset(Settings.MonsterCount);
    RequestedCount = Settings.MonsterCount;
    SpawnedCount = 0;

    UClass* Class = Settings.MonsterClass.LoadSynchronous();
    APlayerController* Player = World->GetFirstPlayerController();
    APawn* Anchor = IsValid(Player) ? Player->GetPawn() : nullptr;
    if (!IsValid(Anchor) || !IsValid(Class) || !Class->IsChildOf(AActor::StaticClass()) ||
        Class->IsChildOf(StaticClass()) || Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
    {
        UE_LOG(LogTemp, Warning, TEXT("Performance Toolkit: 플레이어 또는 클래스 오류로 %d개 생성 실패"), RequestedCount);
        return;
    }

    const APawn* Template = Cast<APawn>(Class->GetDefaultObject());
    if (Template && Template->AutoPossessPlayer != EAutoReceiveInput::Disabled)
    {
        UE_LOG(LogTemp, Warning, TEXT("Performance Toolkit: 플레이어 자동 빙의 폰은 지원하지 않습니다."));
        return;
    }
    UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    const FVector Center = Anchor->GetActorLocation();
    FRandomStream Stream(Settings.RandomSeed);
    int32 NavigationFailures = 0;
    int32 InitializationFailures = 0;
    FActorSpawnParameters Parameters;
    Parameters.ObjectFlags = RF_Transient;
    Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;

    for (int32 Index = 0; Index < RequestedCount; ++Index)
    {
        const float Angle = Stream.FRand() * TWO_PI;
        FVector Position = Center + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0) *
            (Settings.SpawnRadius * FMath::Sqrt(Stream.FRand()));
        if (Template)
        {
            FNavLocation Point;
            if (!IsValid(Navigation) || !Navigation->ProjectPointToNavigation(Position, Point,
                FVector(100, 100, 500), &Template->GetNavAgentPropertiesRef()) ||
                FVector::Dist2D(Point.Location, Center) > Settings.SpawnRadius)
            {
                ++NavigationFailures;
                continue;
            }
            Position = Point.Location + FVector(0, 0, Template->GetDefaultHalfHeight() + 2.f);
        }
        AActor* Actor = World->SpawnActor<AActor>(Class, Position, FRotator::ZeroRotator, Parameters);
        if (IsValid(Actor))
        {
            Monsters.Add(Actor);
            if (ApplyTestSettings(*Actor, Settings))
            {
                ++SpawnedCount;
            }
            else
            {
                ++InitializationFailures;
                if (IsValid(Actor))
                {
                    Actor->Destroy();
                }
            }
        }
    }
    if (RequestedCount != SpawnedCount)
    {
        UE_LOG(LogTemp, Warning, TEXT("Performance Toolkit: %d/%d 성공, 내비게이션 %d, 초기화 %d, 충돌 등 생성 실패 %d"),
            SpawnedCount, RequestedCount, NavigationFailures, InitializationFailures,
            RequestedCount - SpawnedCount - NavigationFailures - InitializationFailures);
    }
}

~~~

### Plugins/PerformanceToolkit/Source/PerformanceToolkit/Private/PerformanceMonitor.cpp

~~~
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

~~~

### Plugins/PerformanceToolkit/Source/PerformanceToolkit/Private/PerformanceToolkit.cpp

~~~
#include "Modules/ModuleManager.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, PerformanceToolkit)

~~~

### Plugins/PerformanceToolkit/Source/PerformanceToolkit/Public/MonsterStressTestManager.h

~~~
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MonsterStressTestManager.generated.h"

// 탭에서 전달하는 일회성 설정이다. 클래스는 블루프린트 재컴파일에 대비해 경로로 보관한다.
struct PERFORMANCETOOLKIT_API FMonsterStressTestSettings
{
    TSoftClassPtr<AActor> MonsterClass;
    int32 MonsterCount = 100;
    float SpawnRadius = 2000.f;
    // 공격은 원래 동작만 지원한다.
    bool bEnableAI = true;
    bool bEnableAttack = true;
    bool bEnableAnimation = true;
    int32 RandomSeed = 12345;

    // 외부 호출에서도 안전한 생성 범위를 적용한다.
    void Validate();
};

// 직접 생성한 액터만 약한 참조로 보관하는 임시 관리자다.
UCLASS(NotPlaceable, Transient, NotBlueprintable)
class PERFORMANCETOOLKIT_API AMonsterStressTestManager final : public AActor
{
    GENERATED_BODY()

public:
    // 프레임마다 실행할 작업이 없는 관리자를 구성한다.
    AMonsterStressTestManager();
    // 기존 배치가 없을 때만 새 배치를 생성한다.
    void SpawnTestMonsters(FMonsterStressTestSettings Settings);
    // 추적 중인 테스트 액터에만 제거를 요청한다.
    void ClearTestMonsters();
    // 파괴 중인 액터를 제외한 수를 계산한다.
    int32 GetActiveMonsterCount() const;
    // 중복 배치 여부를 검사한다.
    bool IsTestActive() const { return GetActiveMonsterCount() > 0; }
    // 마지막 요청 수를 반환한다.
    int32 GetRequestedCount() const { return RequestedCount; }
    // 마지막 배치에서 초기화까지 성공한 수를 반환한다.
    int32 GetSpawnedCount() const { return SpawnedCount; }

private:
    // 관리자 종료 시 테스트 액터를 정리한다.
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    // 폰의 제어 상태와 메시 재생 옵션을 적용한다.
    bool ApplyTestSettings(AActor& Actor, const FMonsterStressTestSettings& Settings);

    TArray<TWeakObjectPtr<AActor>> Monsters;
    // 생성 후 사망해도 마지막 요청의 성공 통계는 보존한다.
    int32 RequestedCount = 0;
    int32 SpawnedCount = 0;
};

~~~

### Plugins/PerformanceToolkit/Source/PerformanceToolkit/Public/PerformanceMonitor.h

~~~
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

~~~

### Plugins/PerformanceToolkit/Source/PerformanceToolkitEditor/PerformanceToolkitEditor.Build.cs

~~~
using UnrealBuildTool;

// 에디터 탭과 클래스 선택기에 필요한 모듈을 연결한다.
public class PerformanceToolkitEditor : ModuleRules
{
    // 외부 헤더에서 사용하지 않는 의존성은 내부로 제한한다.
    public PerformanceToolkitEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "Slate", "SlateCore", "PerformanceToolkit" });
        PrivateDependencyModuleNames.AddRange(new[] { "UnrealEd", "PropertyEditor", "WorkspaceMenuStructure" });
    }
}

~~~

### Plugins/PerformanceToolkit/Source/PerformanceToolkitEditor/Private/PerformanceToolkitEditor.cpp

~~~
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

~~~

### Plugins/PerformanceToolkit/Source/PerformanceToolkitEditor/Private/PerformanceToolkitPanels.cpp

~~~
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

~~~

### Plugins/PerformanceToolkit/Source/PerformanceToolkitEditor/Private/SPerformanceToolkitWidget.cpp

~~~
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

~~~

### Plugins/PerformanceToolkit/Source/PerformanceToolkitEditor/Public/SPerformanceToolkitWidget.h

~~~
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

~~~
