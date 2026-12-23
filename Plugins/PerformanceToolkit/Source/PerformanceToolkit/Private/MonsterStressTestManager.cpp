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
