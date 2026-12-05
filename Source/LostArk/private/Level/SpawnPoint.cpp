// Fill out your copyright notice in the Description page of Project Settings.


#include "Level/SpawnPoint.h"
#include "Level/Crystal.h"

// Sets default values
ASpawnPoint::ASpawnPoint()
{
	// 스폰 지점은 배치된 위치와 회전만 제공하므로 기본 Tick을 비활성화한다.
	PrimaryActorTick.bCanEverTick = false;

}

// Called when the game starts or when spawned
void ASpawnPoint::BeginPlay()
{
	Super::BeginPlay();
	
}

// Tick이 활성화된 경우 상위 액터의 처리를 실행한다.
void ASpawnPoint::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

