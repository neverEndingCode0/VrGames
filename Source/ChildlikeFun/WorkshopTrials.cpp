#include "WorkshopTrials.h"

#include "Kismet/GameplayStatics.h"
#include "ToyScene.h"

namespace
{
constexpr auto RecordSlot = TEXT("ChildlikeTrials");
constexpr int32 TrialToys[] = {2, 1, 0, 3};
constexpr float RequiredSleep = 0.6f;
}

void FWorkshopTrials::LoadRecord()
{
    if (!UGameplayStatics::DoesSaveGameExist(RecordSlot, 0))
    {
        return;
    }
    if (const UWorkshopTrialRecord* Record = Cast<UWorkshopTrialRecord>(UGameplayStatics::LoadGameFromSlot(RecordSlot, 0)))
    {
        BestMilliseconds = FMath::Max(0, Record->BestMilliseconds);
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE TRIAL RECORD LOADED %.2fs"), GetBestSeconds());
    }
}

int32 FWorkshopTrials::GetToy() const
{
    return TrialToys[Round];
}

void FWorkshopTrials::Start(UChildlikeToyScene& Toys, int32 StartRound, float CheckpointSeconds)
{
    bStandaloneTop = bPrecisionTop = false;
    Round = FMath::Clamp(StartRound, 0, RoundCount - 1);
    RunSeconds = FMath::Max(0.0f, CheckpointSeconds);
    bNewRecord = false;
    Retry(Toys);
}

void FWorkshopTrials::StartTopChallenge(UChildlikeToyScene& Toys, bool bPrecision)
{
    Start(Toys,1);
    bStandaloneTop = true;
    bPrecisionTop = bPrecision;
}

void FWorkshopTrials::Retry(UChildlikeToyScene& Toys)
{
    Phase = EPhase::Playing;
    Progress = 0;
    SpinSeconds = SleepSeconds = RecentWheelRPM = 0;
    bMissedGate = bCarWasRollingOnTable = false;
    if (GetToy() == 2)
    {
        Toys.StageCarForTrial();
        Toys.ShowCarGates(0);
    }
    else
    {
        Toys.Reset(GetToy());
        if (GetToy() == 3)
        {
            Toys.StartCubePractice(2);
        }
    }
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE TRIAL START %d TOY %d"), Round + 1, GetToy());
}

void FWorkshopTrials::Next(UChildlikeToyScene& Toys)
{
    check(Phase == EPhase::Cleared);
    if (GetToy() == 2)
    {
        Toys.ShowCarGates(INDEX_NONE);
        Toys.Reset(2);
    }
    if (Round + 1 < RoundCount)
    {
        ++Round;
        Retry(Toys);
        return;
    }

    Phase = EPhase::Results;
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE TRIALS COMPLETE %.2fs BEST %.2fs"), RunSeconds, GetBestSeconds());
}

void FWorkshopTrials::SaveBestTime()
{
    const int32 Milliseconds = FMath::Max(1, FMath::RoundToInt(RunSeconds * 1000.0f));
    if (BestMilliseconds == 0 || Milliseconds < BestMilliseconds)
    {
        UWorkshopTrialRecord* Record = NewObject<UWorkshopTrialRecord>();
        Record->BestMilliseconds = Milliseconds;
        bNewRecord = UGameplayStatics::SaveGameToSlot(Record, RecordSlot, 0);
        if (bNewRecord)
        {
            BestMilliseconds = Milliseconds;
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("CHILDLIKE TRIAL RECORD COULD NOT BE SAVED"));
        }
    }
}

void FWorkshopTrials::Leave(UChildlikeToyScene& Toys)
{
    if (Phase == EPhase::Playing || Phase == EPhase::Cleared)
    {
        Toys.ReturnToTable(GetToy());
    }
    Toys.ShowCarGates(INDEX_NONE);
    Phase = EPhase::Free;
    bStandaloneTop = bPrecisionTop = false;
}

FWorkshopTrials::EEvent FWorkshopTrials::Update(UChildlikeToyScene& Toys, int32 HeldToy, float Dt)
{
    if (Phase != EPhase::Playing || bMissedGate)
    {
        return EEvent::None;
    }
    RunSeconds += FMath::Min(Dt, 0.15f);
    const int32 PreviousProgress = Progress;
    bool bCompleted = false;
    switch (GetToy())
    {
    case 0:
        if (HeldToy != 0)
        {
            SleepSeconds = 0;
        }
        else if (Toys.IsYoYoSleeping())
        {
            SleepSeconds += Dt;
        }
        else if (Toys.IsYoYoInHand())
        {
            Progress += SleepSeconds >= RequiredSleep;
            SleepSeconds = 0;
            bCompleted = Progress >= YoYoReturns;
        }
        break;
    case 1:
        SpinSeconds = Toys.IsTopSpinningOnTable() && HeldToy != 1 && Toys.IsTopInTarget(bPrecisionTop)
            ? SpinSeconds + Dt : 0.0f;
        bCompleted = SpinSeconds >= TopSeconds;
        break;
    case 2:
        {
            const FVector Car = Toys.GetCarLocation();
            const bool bOnWheels = HeldToy != 2 && Toys.IsCarOnTable();
            RecentWheelRPM = FMath::Max(Toys.GetCarWheelRPM(), RecentWheelRPM - 150.0f * Dt);
            if (!bMissedGate && bOnWheels && bCarWasRollingOnTable && RecentWheelRPM > 10.0f)
            {
                while (Progress < CarGateCount)
                {
                    const FVector Gate = Toys.GetCarGateLocation(Progress);
                    if (LastCarPosition.Y >= Gate.Y || Car.Y < Gate.Y)
                    {
                        break;
                    }
                    const double AtGate = (Gate.Y - LastCarPosition.Y) / (Car.Y - LastCarPosition.Y);
                    const double CrossingX = FMath::Lerp(LastCarPosition.X, Car.X, AtGate);
                    if (FMath::Abs(CrossingX - Gate.X) > Toys.GetCarGateHalfWidth(Progress))
                    {
                        bMissedGate = true;
                        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE TRIAL MISSED CAR GATE %d"), Progress + 1);
                        return EEvent::Missed;
                    }
                    ++Progress;
                    Toys.ShowCarGates(Progress);
                }
            }
            if (!bMissedGate && Progress < CarGateCount && HeldToy != 2
                && (Car.Z < 71.0 || (bOnWheels && Car.Y > Toys.GetCarGateLocation(Progress).Y + 4.0)))
            {
                bMissedGate = true;
                return EEvent::Missed;
            }
            LastCarPosition = Car;
            bCarWasRollingOnTable = bOnWheels;
            bCompleted = Progress >= CarGateCount;
            break;
        }
    case 3:
        bCompleted = Toys.IsCubePracticeComplete();
        break;
    default: break;
    }

    if (bCompleted)
    {
        Phase = EPhase::Cleared;
        if (Round + 1 == RoundCount)
        {
            SaveBestTime();
        }
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE TRIAL CLEARED %d TOY %d TIME %.2f"), Round + 1, GetToy(), RunSeconds);
        return EEvent::Cleared;
    }
    if (PreviousProgress != Progress)
    {
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE TRIAL PROGRESS %d %d"), GetToy(), Progress);
        return EEvent::Progress;
    }
    return EEvent::None;
}
