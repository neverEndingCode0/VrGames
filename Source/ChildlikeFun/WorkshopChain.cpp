#include "WorkshopGameMode.h"

#include "Camera/CameraComponent.h"
#include "ToyScene.h"
#include "WorkshopProgress.h"

void AWorkshopPawn::ResetChain(UChildlikeToyScene& Toys)
{
    PutToyBack(Toys);
    Trials.Leave(Toys);
    bHoldingBridge = bBridgeByHand = false;
    ChainMotionSlot = INDEX_NONE;
    ChainProgress = 0;
    ChainStillTime = 0;
    ChainStage = EChainStage::SetBridge;
    Toys.SetUpChain(ChainLayout);
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE CHAIN READY LAYOUT %d"), ChainLayout + 1);
}

void AWorkshopPawn::LeaveChain(UChildlikeToyScene& Toys)
{
    if (ChainStage != EChainStage::Closed)
    {
        ChainStage = EChainStage::Closed;
        bHoldingBridge = bBridgeByHand = false;
        ChainMotionSlot = INDEX_NONE;
        Toys.HideChain();
        Toys.ReturnToTable(2);
#if PLATFORM_ANDROID
        StopEmulatorToyMotion();
#endif
    }
}

int32 AWorkshopPawn::FindBridgeSlot(const UChildlikeToyScene& Toys, FVector Origin, FVector Direction) const
{
    const bool bAim = !Direction.IsNearlyZero();
    double Best = FMath::Square(bAim ? 3.55 : 5.6);
    int32 Result = INDEX_NONE;
    for (int32 Slot = 0; Slot < Toys.ChainSlotCount; ++Slot)
    {
        FVector Center = Toys.GetBridgeSlot(Slot).GetLocation() - FVector(0, 0, bAim ? 3.3 : 0.0);
        const FVector Delta = Center - Origin;
        const double AlongView = Delta | Direction;
        if (bAim && AlongView <= 0)
        {
            continue;
        }
        const double Error = (Delta - Direction * AlongView).SizeSquared();
        if (Error < Best)
        {
            Result = Slot;
            Best = Error;
        }
    }
    return Result;
}

void AWorkshopPawn::PlaceChainBridge(UChildlikeToyScene& Toys, int32 Slot)
{
    if (ChainStage != EChainStage::SetBridge || Slot < 0 || Slot >= Toys.ChainSlotCount)
    {
        return;
    }

#if PLATFORM_ANDROID
    if (bEmulatorGaze)
    {
        if (!HandMovements.IsEmpty())
        {
            return;
        }
        BeginEmulatorHandMotion();
        ChainMotionSlot = Slot;
        const FQuat Rotation = FRotator(-9, -19, 13).Quaternion();
        const FVector From = Toys.GetBridgeLocation() + FVector(0, 0, 1.9);
        QueueSimulatorMove(1, From + FVector(0, 0, 12.0), Rotation, 0.23f);
        QueueSimulatorMove(1, From, Rotation, 0.14f, EHandAction::TakeBridge);
        return;
    }
#endif
    FinishBridgePlacement(Toys, Slot);
}

void AWorkshopPawn::FinishBridgePlacement(UChildlikeToyScene& Toys, int32 Slot)
{
    bHoldingBridge = bBridgeByHand = false;
    ChainMotionSlot = INDEX_NONE;
    Toys.SetBridgeDown(Slot);
    ChainStage = Slot == INDEX_NONE ? EChainStage::SetBridge : EChainStage::Ready;
    if (Slot != INDEX_NONE)
    {
        PlayFeedback(EFeedback::Touch, Toys.GetBridgeLocation());
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE CHAIN PLACED SLOT %d"), Slot);
    }
}

bool AWorkshopPawn::UseChainGrip(UChildlikeToyScene& Toys, bool bPinching, bool bReleased, bool bWithHand)
{
    if (ChainStage == EChainStage::Closed || bEmulatorGaze)
    {
        return false;
    }
    const FGripMotion& Right = Grips[1];
    if (bHoldingBridge && bReleased && bBridgeByHand == bWithHand && Right.Source != EGripSource::None)
    {
        FinishBridgePlacement(Toys, FindBridgeSlot(Toys, Right.Pose.GetLocation(), FVector::ZeroVector));
        return true;
    }
    if (!bHoldingBridge && bPinching && (ChainStage == EChainStage::SetBridge || ChainStage == EChainStage::Ready)
        && Right.Source != EGripSource::None && FVector::DistSquared(Right.Pose.GetLocation(), Toys.GetBridgeLocation()) < FMath::Square(6.6))
    {
        bHoldingBridge = true;
        bBridgeByHand = bWithHand;
        ChainStage = EChainStage::SetBridge;
        Toys.GrabBridge(Right.Pose);
        PlayFeedback(EFeedback::Touch, Toys.GetBridgeLocation());
        return true;
    }
    return false;
}

void AWorkshopPawn::UpdateChain(UChildlikeToyScene& Toys, float Dt)
{
    if (ChainStage == EChainStage::Closed || ChainStage == EChainStage::Rung || ChainStage == EChainStage::Missed)
    {
        return;
    }
    const int32 Connected = Toys.GetChainProgress();
    if (Connected > ChainProgress)
    {
        ChainStage = EChainStage::Tumbling;
        ChainProgress = Connected;
        ChainStillTime = 0;
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE CHAIN TILES %d / %d"), Connected, Toys.ChainTileCount);
    }

    if (ChainStage == EChainStage::Tumbling)
    {
        if (ChainProgress == Toys.ChainTileCount && Toys.DidBellRing())
        {
            ChainStage = EChainStage::Rung;
            PlayFeedback(EFeedback::Bell, Toys.GetBellLocation());
            if (bJourneyActive && Journey->Chapter == EWorkshopChapter::Bridge)
            {
                Journey->Chapter = EWorkshopChapter::House;
                SaveJourney();
            }
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE CHAIN BELL RUNG LAYOUT %d"), ChainLayout + 1);
        }
        else
        {
            ChainStillTime += Dt;
            if (ChainStillTime > 1.34f)
            {
                ChainStage = EChainStage::Missed;
                PlayFeedback(EFeedback::Miss, Toys.GetBellLocation());
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE CHAIN STOPPED AT %d"), ChainProgress);
            }
        }
    }
    else if (Toys.GetCarLocation().Z < 71.0)
    {
        ChainStage = EChainStage::Missed;
        PlayFeedback(EFeedback::Miss, Toys.GetCarLocation());
    }
}
