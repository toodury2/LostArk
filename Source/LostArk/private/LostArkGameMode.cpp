// Copyright Epic Games, Inc. All Rights Reserved.

#include "LostArkGameMode.h"
#include "Player/LostArkCharacter.h"
#include "UObject/ConstructorHelpers.h"

#include "Level/Crystal.h"

ALostArkGameMode::ALostArkGameMode()
{
    static ConstructorHelpers::FClassFinder<APawn> PlayerPawnBPClass(
        TEXT("/Game/TopDown/Blueprints/BP_TopDownCharacter")
    );

    UE_LOG(LogTemp, Log, TEXT("Resolving the native GameMode fallback pawn class."));

    if (PlayerPawnBPClass.Succeeded())
    {
        UE_LOG(LogTemp, Log, TEXT("Fallback pawn Blueprint resolved."));
        DefaultPawnClass = PlayerPawnBPClass.Class;
    }

    UE_LOG(LogTemp, Log, TEXT("Native default pawn class: %s"), *GetNameSafe(DefaultPawnClass.Get()));
}