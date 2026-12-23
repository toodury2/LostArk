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
