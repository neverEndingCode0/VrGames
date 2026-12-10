#include "WorkshopGameMode.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "ToyScene.h"
#include "WorkshopProgress.h"

namespace
{
constexpr auto JourneySlot = TEXT("ChildlikeJourney");
}

void AWorkshopPawn::LoadJourney()
{
    Journey = Cast<UWorkshopJourneySave>(UGameplayStatics::LoadGameFromSlot(JourneySlot, 0));
    if (!Journey)
    {
        Journey = NewObject<UWorkshopJourneySave>(this);
        return;
    }
    if (Journey->Chapter > EWorkshopChapter::Complete)
    {
        Journey->Chapter = EWorkshopChapter::Toys;
    }
    Journey->NextToyRound = FMath::Clamp(Journey->NextToyRound, 0, FWorkshopTrials::RoundCount - 1);
    Journey->ToySeconds = FMath::IsFinite(Journey->ToySeconds) ? FMath::Clamp(Journey->ToySeconds, 0.0f, 86400.0f) : 0.0f;
    Journey->HouseSeconds = FMath::IsFinite(Journey->HouseSeconds) ? FMath::Clamp(Journey->HouseSeconds, 0.0f, 86400.0f) : 0.0f;
    if (Journey->PreferredShowcaseCamera > uint8(EShowcaseCamera::Overview))
    {
        Journey->PreferredShowcaseCamera = uint8(EShowcaseCamera::Fixed);
    }
    Journey->BestManualRaceMilliseconds = FMath::Clamp(Journey->BestManualRaceMilliseconds, 0, 86400000);
    Journey->BestAssistedRaceMilliseconds = FMath::Clamp(Journey->BestAssistedRaceMilliseconds, 0, 86400000);
    Journey->ParkStars &= UChildlikeToyScene::AllParkStars;
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE JOURNEY LOADED CHAPTER %d ROUND %d"), int32(Journey->Chapter), Journey->NextToyRound + 1);
}

void AWorkshopPawn::SaveJourney()
{
    bJourneySaveFailed = !UGameplayStatics::SaveGameToSlot(Journey, JourneySlot, 0);
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE JOURNEY CHECKPOINT CHAPTER %d ROUND %d SAVED %d"),
        int32(Journey->Chapter), Journey->NextToyRound + 1, !bJourneySaveFailed);
}

void AWorkshopPawn::ResumeJourney(UChildlikeToyScene& Toys)
{
    LeaveJourney(Toys);
    bJourneyActive = true;
    switch (Journey->Chapter)
    {
    case EWorkshopChapter::Toys:
        Trials.Start(Toys, Journey->NextToyRound, Journey->ToySeconds);
        break;
    case EWorkshopChapter::Bridge:
        ChainLayout = 0;
        ResetChain(Toys);
        break;
    case EWorkshopChapter::House:
        ActivateBuilderAction(Toys, EPlayAction::ShowcaseChoose, int32(EShowcaseLayout::Waves));
        break;
    case EWorkshopChapter::Complete:
        bJourneySummary = true;
        break;
    }
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE JOURNEY OPEN CHAPTER %d"), int32(Journey->Chapter));
}

void AWorkshopPawn::LeaveJourney(UChildlikeToyScene& Toys)
{
    bJourneyActive = bJourneySummary = false;
    PutToyBack(Toys);
    LeaveChain(Toys);
    Trials.Leave(Toys);
    if (BuilderPanel == EBuilderPanel::Showcase)
    {
        ActivateBuilderAction(Toys, EPlayAction::BuilderExit, INDEX_NONE);
        BuilderPanel = EBuilderPanel::Closed;
    }
    if (bJourneySaveFailed)
    {
        SaveJourney();
    }
    bPlayCardVisible = false;
    PlayCardReadyAt = GetWorld()->GetTimeSeconds() + 0.64;
}

void AWorkshopPawn::ReturnToPark(UChildlikeToyScene& Toys)
{
    ExitTableGame(Toys);
    ExitRace(Toys);
    LeaveJourney(Toys);
    if (BuilderPanel != EBuilderPanel::Closed)
    {
        ActivateBuilderAction(Toys, EPlayAction::BuilderExit, INDEX_NONE);
    }
    HidePlayCard();
}
