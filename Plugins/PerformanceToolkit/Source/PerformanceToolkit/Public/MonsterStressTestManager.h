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
