#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "WorkshopProgress.generated.h"

UENUM()
enum class EWorkshopChapter : uint8 { Toys, Bridge, House, Complete };

UCLASS()
class UWorkshopJourneySave : public USaveGame
{
    GENERATED_BODY()

public:
    UPROPERTY(SaveGame)
    EWorkshopChapter Chapter = EWorkshopChapter::Toys;

    UPROPERTY(SaveGame)
    int32 NextToyRound = 0;

    UPROPERTY(SaveGame)
    float ToySeconds = 0.0f;

    UPROPERTY(SaveGame)
    float HouseSeconds = 0.0f;

    UPROPERTY(SaveGame)
    uint8 PreferredShowcaseCamera = 0;

    UPROPERTY(SaveGame)
    int32 BestManualRaceMilliseconds = 0;

    UPROPERTY(SaveGame)
    int32 BestAssistedRaceMilliseconds = 0;

    UPROPERTY(SaveGame)
    uint8 ParkStars = 0;
};

USTRUCT()
struct FWorkshopSavedPiece
{
    GENERATED_BODY()

    UPROPERTY(SaveGame)
    FTransform Pose;

    UPROPERTY(SaveGame)
    uint8 Kind = 0;

    UPROPERTY(SaveGame)
    uint8 Color = 0;
};

UCLASS()
class UWorkshopLayoutSave : public USaveGame
{
    GENERATED_BODY()

public:
    UPROPERTY(SaveGame)
    TArray<FWorkshopSavedPiece> Pieces;

    UPROPERTY(SaveGame)
    TArray<int32> PlacementGroups;

    UPROPERTY(SaveGame)
    int32 LastRoom = 0;
};
