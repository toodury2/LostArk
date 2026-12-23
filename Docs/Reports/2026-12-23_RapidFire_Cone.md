# RapidFire 전방 부채꼴 파티클 구현

2026-12-23 · UE 5.8 · 애셋 및 BP 저장 확인, 새 C++ 실행 미검증

## 변경 파일

- 원본 Content/ParagonMurdock/FX/Particles/Abilities/SpreadShot/FX/P_SpreadShotImpact_Radial.uasset은 변경하지 않았다. 전후 SHA-256은 3AEF0D45373B9F3D07CC11726037373C0DFA9FAA152564798DE5F4416BD292A0이다.
- 신규 Content/Effects/P_RapidFireImpact_Cone.uasset은 EditorAssetLibrary.duplicate_asset으로 복제한 실제 Cascade 시스템이다. 원본의 스파크, 섬광, 연기 및 메시 리소스를 공유한다. M_Spark_VelocityLerp_Pellets_Inst, M_Hotdog_VLerp_DirectionTint, M_MuzzleFlare 등은 편집하지 않았다.
- Content/Blueprints/Player/BP_LostArkCharacter.uasset의 RapidFireAttackEffect를 P_SpreadShotImpact_Radial에서 /Game/Effects/P_RapidFireImpact_Cone으로 교체했다. 저장 전 디스크 내용을 Saved/RapidCone_Player.before에 보존했다. 원래 사용자 변경이 있던 BP이며 편집 시점 파일 해시와 기존 참조를 확인하고 저장했다. BombMuzzleEffect는 P_Murdock_Spreadshot으로 유지된다.
- Source/LostArk/private/Combat/RapidFireConeModule.h 및 .cpp를 추가했다. URapidFireConeModule은 캐릭터별 임시 시스템의 CPU 및 GPU 초기 생성 목록에서 각 입자의 수명에 맞게 방향과 속도를 결정한다.
- Source/LostArk/public/Player/LostArkCharacter.h 및 private/Player/LostArkCharacter.cpp에 PlayRapidFireCone, RapidFireConeSource, RapidFireConeTemplate, RapidFireEffects를 추가하고 ExecuteRapidFire의 효과 분기를 변경했다. 입력, 피해, MP, 쿨다운, BombGun과 기존 Niagara 시스템은 변경하지 않았다.

## 에셋과 게임 동작

복제본의 12개 초기 색상 모듈에서 원래 RGB 최댓값을 밝기로 유지하고 녹색과 파란색을 각각 빨강의 1.5%, 0.8%로 조정했다. 기존 알파 및 시간별 색상 곡선은 유지한다. 구형 분포의 후방 및 수직 방향과 방사 속도를 차단하고 초기 속도 분포를 전방으로 바꿨다. EmitterLoops는 1, 버스트당 상한은 16개다. 원본의 12개 필수 모듈도 1회 설정이었다.

첫 발과 이후 기본 0.5초마다 기존 ExecuteRapidFire에서 한 번씩 생성한다. 캐릭터 중심과 RapidFireDirection을 사용해 총구의 좌우 오차를 피했다. 현재 RapidFireAttackRange와 RapidFireConeAngle을 각각 RapidFireRange, RapidFireConeAngle 인스턴스 파라미터로 설정한 뒤 활성화한다. 수평 방향은 전체 각도 절반의 ±범위에서 무작위로 정한다. 속도 정렬 입자는 사거리의 78~100%, 나머지 보조 입자는 1~12%에 해당하는 거리를 수명으로 나눈 초기 속도를 사용한다. 고정 바운드는 긴 사거리를 포함하도록 확장한다.

원본 또는 공유 패키지의 런타임 데이터를 수정하지 않기 위해 템플릿을 캐시하고 효과 참조가 바뀌면 다시 만든다. 종료 시 기존 StopRapidFire에서 발사 타이머를 해제하고 새 생성 요청을 차단한다. 발사된 효과는 자연 종료하며 동시에 남아 있는 컴포넌트는 최근 3개로 제한한다. 빠른 연사에서는 오래된 잔연기가 잘릴 수 있다. 원본 시스템의 가속, 드래그, 벡터 필드, 재질 자체 색상 및 스프라이트 크기로 최종 화면 경계와 색상은 달라질 수 있다. Cascade 단독 미리보기에는 캐릭터의 동적 모듈이 적용되지 않는다.

## 검증 및 에디터 확인

- 별도 에디터 명령릿에서 복제본을 다시 열어 빨강 초기값, 초기 속도와 12개 1회 설정, BP 참조를 확인했다. Saved/Logs/RapidCone.log 최종 조회는 오류 0, 경고 6이다. 인증서, Zen과 캐시, GameMode 로그 및 Paragon_Proto_Retarget 로드 경고가 있었다. ScreenAlignment 열거형의 Python 변환은 실패하여 정렬별 외형은 확인하지 못했다. 캐릭터 C++ 두 파일의 git diff --check는 통과했다.
- 요청에 따라 빌드, PIE, 자동화 테스트는 미실행이다. 신규 리플렉션 클래스가 있어 에디터 종료 후 LostArkEditor Win64 Development 정식 빌드가 필요하다. 컴파일과 런타임 연출 성공 여부는 미확인이다.
- 작업 당시 에디터가 열려 있었다. 이전 BP가 열려 있다면 이전 메모리 상태로 덮어쓰지 않도록 디스크 변경을 확인한다. BP_LostArkCharacter → Class Defaults → RapidFire → AttackEffect에서 P_RapidFireImpact_Cone을 확인한다. 기존 레벨 인스턴스가 별도로 오버라이드한 경우에만 해당 설정을 기본값으로 복구한다. 파티클 자체의 각도와 거리는 재입력하지 않는다.
- PIE에서 상단 카메라로 사거리 400/800, 전체 각도 30/60/90, 여러 방위 발사, 입력 해제 및 최대 지속시간 종료를 비교한다. 스파크의 실제 도달 거리와 잔광, 과도한 누적 여부를 점검한다.

## 신규 C++ 파일 전체 코드
### Source/LostArk/private/Combat/RapidFireConeModule.h
~~~cpp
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

~~~

### Source/LostArk/private/Combat/RapidFireConeModule.cpp
~~~cpp
#include "RapidFireConeModule.h"
#include "ParticleEmitterInstanceOwner.h"
#include "ParticleEmitterInstances.h"
#include "ParticleHelper.h"
#include "Particles/ParticleEmitter.h"
#include "Particles/ParticleSpriteEmitter.h"
#include "Particles/ParticleLODLevel.h"
#include "Particles/ParticleModuleRequired.h"
#include "Particles/TypeData/ParticleModuleTypeDataGpu.h"

// 공유 에셋의 모듈 배열은 건드리지 않고 CPU와 GPU 생성 단계의 마지막에만 연결한다.
UParticleSystem* URapidFireConeModule::CreateTemplate(UParticleSystem* Source)
{
	if (!IsValid(Source)) { return nullptr; }
	UParticleSystem* System = DuplicateObject<UParticleSystem>(Source, GetTransientPackage());
	if (!IsValid(System)) { return nullptr; }
	System->ClearFlags(RF_Public | RF_Standalone);
	System->SetFlags(RF_Transient);
	for (UParticleEmitter* Emitter : System->Emitters)
	{
		if (!IsValid(Emitter) || !Emitter->IsIn(System)) { continue; }
		for (UParticleLODLevel* Level : Emitter->LODLevels)
		{
			if (!IsValid(Level) || !Level->IsIn(System) || !IsValid(Level->RequiredModule)) { continue; }
			URapidFireConeModule* Cone = NewObject<URapidFireConeModule>(System);
			Cone->bEnabled = true;
			Cone->bSpawnModule = true;
			Cone->bLongTrail = Level->RequiredModule->ScreenAlignment == PSA_Velocity;
			if (UParticleModuleTypeDataGpu* GPU = Cast<UParticleModuleTypeDataGpu>(Level->TypeDataModule))
			{
				// GPU 이미터도 실제 입자 주입 전 초기값은 CPU에서 계산한다.
				if (IsValid(GPU) && GPU->IsIn(System) && Level->Level == 0)
				{
					GPU->EmitterInfo.SpawnModules.Add(Cone);
				}
			}
			else
			{
				Level->SpawnModules.Add(Cone);
			}
		}
	}
	return System;
}

// 수명으로 이동 거리를 나눠 수명이 다른 입자도 같은 사거리 안에서 소멸시킨다.
void URapidFireConeModule::Spawn(const FSpawnContext& Context)
{
	FBaseParticle* Particle = Context.ParticleBase;
	float Range = 0.f;
	float Angle = 0.f;
	if (!Particle || !Context.Owner.Component.GetFloatParameter(RangeParameter, Range) ||
		!Context.Owner.Component.GetFloatParameter(AngleParameter, Angle))
	{
		return;
	}

	const float HalfAngle = FMath::DegreesToRadians(Angle * 0.5f);
	const float Yaw = FMath::FRandRange(-HalfAngle, HalfAngle);
	const FVector LocalDirection(FMath::Cos(Yaw), FMath::Sin(Yaw), 0.0);
	const FMatrix& Transform = Context.Owner.EmitterToSimulation;
	const FVector Direction = FVector(Transform.TransformVector(LocalDirection)).GetSafeNormal();
	const float Fraction = bLongTrail ? FMath::FRandRange(0.78f, 1.f) : FMath::FRandRange(0.01f, 0.12f);
	const float Speed = Range * Fraction * Particle->OneOverMaxLifetime;
	Particle->Location = Transform.GetOrigin();
	Particle->Velocity = Particle->BaseVelocity = FVector3f(Direction * Speed);
}

~~~
