#include "WorkshopGameMode.h"

#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "ToyScene.h"
#include "WorkshopProgress.h"

FString AWorkshopPawn::RaceTimeCaption(const UChildlikeToyScene& Toys) const
{
    if (Toys.IsRaceFinished() && (Toys.GetRaceTargetLaps() == 1 || Toys.GetRaceRecoveries() > 0))
    {
        return FString::Printf(TEXT("%.2f 秒 · 回赛道 %d 次"),Toys.GetRaceSeconds(),Toys.GetRaceRecoveries());
    }
    if (Toys.IsRaceFinished())
    {
        const bool bAssisted = Toys.DidRaceUseAssist();
        const int32 Best = bAssisted ? Journey->BestAssistedRaceMilliseconds : Journey->BestManualRaceMilliseconds;
        const TCHAR* Mode = bAssisted ? TEXT("辅助") : TEXT("手动");
        return FString::Printf(TEXT("%s %.2f 秒 · 最佳 %.2f"), Mode, Toys.GetRaceSeconds(), Best / 1000.0);
    }
    if (Toys.GetRaceLaps() > 0)
    {
        return FString::Printf(TEXT("%d / %d 圈 · %.1f 秒 · 上圈 %.1f"),
            Toys.GetRaceLaps(), Toys.GetRaceTargetLaps(), Toys.GetRaceSeconds(), Toys.GetRaceLastLapSeconds());
    }
    return Toys.GetRaceRecoveries() > 0
        ? FString::Printf(TEXT("%d / %d 圈 · %.1f 秒 · 回赛道 %d 次"),Toys.GetRaceLaps(),Toys.GetRaceTargetLaps(),
            Toys.GetRaceSeconds(),Toys.GetRaceRecoveries())
        : FString::Printf(TEXT("%d / %d 圈 · %.1f 秒"),Toys.GetRaceLaps(),Toys.GetRaceTargetLaps(),Toys.GetRaceSeconds());
}

void AWorkshopPawn::EnterRace(UChildlikeToyScene& Toys)
{
    if (bControllingRace)
    {
        return;
    }
    ExitTableGame(Toys);
    if (bJourneyActive)
    {
        LeaveJourney(Toys);
    }
    if (BuilderPanel != EBuilderPanel::Closed)
    {
        ActivateBuilderAction(Toys, EPlayAction::BuilderExit, INDEX_NONE);
    }
    LeaveChain(Toys);
    PutToyBack(Toys);
    Trials.Leave(Toys);

    RaceReturnView = GetActorTransform();
    Toys.OpenRace();
    bControllingRace = true;
    bRaceAssist = bEmulatorGaze || Hands[0].bTracked || Hands[1].bTracked;
    ActivateRaceAction(Toys, EPlayAction::RaceReset, INDEX_NONE);

    const FVector Eye = UChildlikeToyScene::GetRaceView();
    const FRotator Look = (UChildlikeToyScene::GetRaceCenter() - Eye).Rotation();
    const double Turn = FMath::FindDeltaAngleDegrees(Camera->GetComponentRotation().Yaw, Look.Yaw);
    SetActorRotation(FRotator(0, GetActorRotation().Yaw + Turn, 0));
    ViewPitch = Look.Pitch - Camera->GetRelativeRotation().Pitch;
    ApplyViewPitch();
    AddActorWorldOffset(Eye - Camera->GetComponentLocation());
    FadeRoomView(0.0f);
    bPlayCardVisible = bWallFade = false;
    RoomViewBounds = FBox(ForceInit);
}

void AWorkshopPawn::ExitRace(UChildlikeToyScene& Toys)
{
    if (!bControllingRace)
    {
        return;
    }
    Toys.CloseRace();
    bControllingRace = bRaceTriggerHeld = false;
    RaceRemoteThrottle = RaceRemoteSteer = RaceSteerUntil = 0.0;
    RaceAppliedSteering = RaceStick = 0.0;
    RaceTrigger = 0.0f;
    ViewPitch = 0.0;
    ViewRig->SetRelativeTransform(FTransform::Identity);
    SetActorTransform(RaceReturnView);
    HidePlayCard();
}

void AWorkshopPawn::ActivateRaceAction(UChildlikeToyScene& Toys, EPlayAction Action, int32 Payload)
{
    switch (Action)
    {
    case EPlayAction::StartRace: EnterRace(Toys); break;
    case EPlayAction::LeaveRace: ExitRace(Toys); break;
    case EPlayAction::RaceGo:
        RaceRemoteThrottle = 1.0;
        bRaceBraking = false;
        break;
    case EPlayAction::RaceReverse:
        RaceRemoteThrottle = -0.52;
        bRaceBraking = false;
        break;
    case EPlayAction::RaceBrake:
        RaceRemoteThrottle = 0.0;
        bRaceBraking = true;
        break;
    case EPlayAction::RaceSteer:
        RaceRemoteSteer = FMath::Clamp(Payload, -1, 1);
        RaceSteerUntil = GetWorld()->GetTimeSeconds() + 0.59;
        break;
    case EPlayAction::RaceAssist: bRaceAssist = !bRaceAssist; break;
    case EPlayAction::RacePractice:
        if (Toys.GetRaceSeconds() > 0.0 && !Toys.IsRaceFinished())
        {
            break;
        }
        Toys.SetRacePractice(Toys.GetRaceTargetLaps() != 1);
        RaceRemoteThrottle = RaceRemoteSteer = RaceSteerUntil = RaceAppliedSteering = 0.0;
        bRaceBraking = bNewRaceRecord = false;
        HeardRaceLaps = 0;
        break;
    case EPlayAction::RaceRecover:
        if (Toys.RecoverRace())
        {
            RaceRemoteThrottle = RaceRemoteSteer = RaceSteerUntil = RaceAppliedSteering = 0.0;
            bRaceBraking = true;
            PlayFeedback(EFeedback::Touch,Toys.GetCarLocation());
        }
        break;
    case EPlayAction::RaceReset:
        Toys.ResetRace();
        RaceRemoteThrottle = RaceRemoteSteer = RaceSteerUntil = 0.0;
        RaceAppliedSteering = RaceStick = 0.0;
        RaceTrigger = 0.0f;
        bRaceBraking = bRaceTriggerHeld = false;
        bNewRaceRecord = false;
        HeardRaceLaps = 0;
        break;
    default: break;
    }
}

void AWorkshopPawn::ReadRaceStick(const FInputActionValue& Value)
{
    const float Stick = Value.Get<float>();
    RaceStick = FMath::Abs(Stick) < 0.12f ? 0.0f : Stick;
}

void AWorkshopPawn::ReadRaceThrottle(const FInputActionValue& Value)
{
    if (bControllingRace && bRaceTriggerHeld && bUsingXR && !bEmulatorGaze)
    {
        RaceTrigger = FMath::Clamp(Value.Get<float>(), 0.0f, 1.0f);
    }
}

void AWorkshopPawn::UpdateRace(UChildlikeToyScene& Toys, float Dt)
{
    const APlayerController* RacePlayerController = Cast<APlayerController>(GetController());
    const bool bForward = RacePlayerController && (RacePlayerController->IsInputKeyDown(EKeys::W) || RacePlayerController->IsInputKeyDown(EKeys::Up));
    const bool bReverse = RacePlayerController && (RacePlayerController->IsInputKeyDown(EKeys::S) || RacePlayerController->IsInputKeyDown(EKeys::Down));
    const bool bLeft = RacePlayerController && (RacePlayerController->IsInputKeyDown(EKeys::A) || RacePlayerController->IsInputKeyDown(EKeys::Left));
    const bool bRight = RacePlayerController && (RacePlayerController->IsInputKeyDown(EKeys::D) || RacePlayerController->IsInputKeyDown(EKeys::Right));
    const double Throttle = bForward ? 1.0 : bReverse ? -0.52 : bRaceTriggerHeld ? RaceTrigger : RaceRemoteThrottle;
    const double Knob = GetWorld()->GetTimeSeconds() < RaceSteerUntil ? RaceRemoteSteer : 0.0;
    const double Steering = FMath::Clamp(RaceStick + Knob + double(bRight) - double(bLeft), -1.0, 1.0);
    RaceAppliedSteering = FMath::Lerp(RaceAppliedSteering,Steering,1.0-FMath::Exp(-15.0*Dt));
    const bool bBrake = (bRaceBraking && !bForward && !bReverse && !bRaceTriggerHeld) || (bUsingXR && bLeftPinching);
    Toys.DriveRace(Dt,Throttle,RaceAppliedSteering,bBrake,bRaceAssist
        && FMath::Abs(Steering) < .08 && FMath::Abs(RaceAppliedSteering) < .08);

    const FTransform Eye = Camera->GetComponentTransform();
    const FVector Chest = Eye.TransformPosition(FVector(64, -22, -19));
    const bool bUseLeftGrip = bUsingXR && (Grips[0].Source == EGripSource::Controller || Grips[0].Source == EGripSource::Hand);
    const FVector Location = bUseLeftGrip ? Grips[0].Pose.GetLocation() : Chest;
    Toys.PlaceRaceRemote(FTransform(FRotator(0.0, Eye.Rotator().Yaw, 0.0), Location), bBrake ? 0.0 : Throttle, RaceAppliedSteering);
    const int32 Laps = Toys.GetRaceLaps();
    if (Laps < HeardRaceLaps)
    {
        bNewRaceRecord = false;
    }
    if (Laps > HeardRaceLaps)
    {
        if (Toys.IsRaceFinished() && Toys.GetRaceTargetLaps() == Toys.RaceLapGoal && Toys.GetRaceRecoveries() == 0)
        {
            const int32 Time = FMath::Max(1, FMath::RoundToInt(FMath::Min(Toys.GetRaceSeconds(), 86400.0) * 1000.0));
            int32& Record = Toys.DidRaceUseAssist() ? Journey->BestAssistedRaceMilliseconds : Journey->BestManualRaceMilliseconds;
            if (Record == 0 || Time < Record)
            {
                Record = Time;
                SaveJourney();
                bNewRaceRecord = !bJourneySaveFailed;
            }
        }
        PlayFeedback(Toys.IsRaceFinished() ? EFeedback::Bell : EFeedback::Progress, Location);
    }
    HeardRaceLaps = Laps;
}
