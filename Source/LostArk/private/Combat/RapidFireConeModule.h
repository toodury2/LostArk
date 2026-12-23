#pragma once

#include "CoreMinimal.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleModule.h"
#include "RapidFireConeModule.generated.h"

// 연사 전용 런타임 복제본에서 기존 입자의 수명과 재질을 유지하며 초기 궤적만 조정한다.
UCLASS(Transient, Within = ParticleSystem, NotBlueprintable)
class URapidFireConeModule final : public UParticleModule
{
	GENERATED_BODY()

public:
	// 캐릭터별로 한 번만 발사 모듈이 연결된 임시 시스템을 준비한다.
	static UParticleSystem* CreateTemplate(UParticleSystem* Source);

	// 각 발사 컴포넌트에서 받은 사거리와 전체 각도를 수평 초기 속도로 변환한다.
	virtual void Spawn(const FSpawnContext& Context) override;

	// 캐릭터와 모듈이 공유하는 Cascade 인스턴스 파라미터 이름이다.
	inline static const FName RangeParameter = TEXT("RapidFireRange");
	inline static const FName AngleParameter = TEXT("RapidFireConeAngle");

private:
	// 속도 정렬 스파크는 사거리까지 보내고 섬광과 연기는 발사 지점에 가깝게 둔다.
	bool bLongTrail = false;
};
