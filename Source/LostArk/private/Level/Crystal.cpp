#include "Level/Crystal.h"
#include "Level/WaveManager.h"

ACrystal::ACrystal()
{
	PrimaryActorTick.bCanEverTick = false;

	CrystalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = CrystalMesh;

	CrystalMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	CrystalMesh->SetCollisionResponseToAllChannels(ECR_Block);
}

void ACrystal::BeginPlay()
{
	CurrentHP = HP;
	Super::BeginPlay();

	OriginalMeshLocation = CrystalMesh->GetRelativeLocation();
}

float ACrystal::TakeDamage(
	float DamageAmount,
	const FDamageEvent& DamageEvent,
	AController* EventInstigator,
	AActor* DamageCauser)
{
	if (IsActorBeingDestroyed())
	{
		return 0.f;
	}

	StartShake();

	--CurrentHP;

	if (CurrentHP <= 0)
	{
		Destroy();
	}

	return DamageAmount;
}

void ACrystal::StartShake()
{
	// 연속으로 공격받으면 기존 흔들림 타이머를 지우고 새로 시작한다.
	GetWorldTimerManager().ClearTimer(ShakeEndTimerHandle);
	if (!FMath::IsFinite(ShakeDuration) || ShakeDuration <= 0.f)
	{
		// 종료 타이머가 등록될 수 없으므로 반복 흔들림을 시작하지 않는다.
		if (GetWorldTimerManager().TimerExists(ShakeTimerHandle))
		{
			EndShake();
		}
		return;
	}

	GetWorldTimerManager().ClearTimer(ShakeTimerHandle);

	GetWorldTimerManager().SetTimer(
		ShakeTimerHandle,
		this,
		&ACrystal::UpdateShake,	
		0.02f,
		true
	);

	GetWorldTimerManager().SetTimer(
		ShakeEndTimerHandle,
		this,
		&ACrystal::EndShake,
		ShakeDuration,
		false
	);
}

void ACrystal::UpdateShake()
{
	const FVector ShakeOffset(
		FMath::RandRange(-ShakeStrength, ShakeStrength),
		FMath::RandRange(-ShakeStrength, ShakeStrength),
		0.f
	);

	CrystalMesh->SetRelativeLocation(
		OriginalMeshLocation + ShakeOffset
	);
}

void ACrystal::EndShake()
{
	GetWorldTimerManager().ClearTimer(ShakeTimerHandle);

	CrystalMesh->SetRelativeLocation(OriginalMeshLocation);
}

void ACrystal::Destroyed()
{
	Super::Destroyed();

	if (WaveManager)
	{
		WaveManager->OnCrystalDestroyed();
	}
}
