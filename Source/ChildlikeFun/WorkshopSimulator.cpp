#include "WorkshopGameMode.h"

#if PLATFORM_ANDROID
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ToyScene.h"

#if !UE_BUILD_SHIPPING
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
FAutoConsoleCommandWithWorldAndArgs SimulatorInput(TEXT("Childlike.SimKey"),
    TEXT("Forward local PICO Emulator keyboard input to the game."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
    {
        if (World && FParse::Param(FCommandLine::Get(), TEXT("ChildlikeSimControls")))
        {
            if (APlayerController* Controller = World->GetFirstPlayerController())
            {
                if (AWorkshopPawn* Pawn = Controller->GetPawn<AWorkshopPawn>())
                {
                    Pawn->SimulateInput(Args);
                }
            }
        }
    }));
}
#endif

void AWorkshopPawn::StartSimulatorHands()
{
    const FQuat Heading = FRotator(0, Camera->GetComponentRotation().Yaw, 0).Quaternion();
    for (int32 Hand = 0; Hand < UE_ARRAY_COUNT(SimulatedHands); ++Hand)
    {
        const double Side = Hand == 0 ? -1.0 : 1.0;
        const FVector Reach = Heading.RotateVector(FVector(59, Side * 24, -24));
        const FQuat Rotation = Heading * FRotator(8, -Side * 20, Side * 27).Quaternion();
        SimulatedHands[Hand] = FTransform(Rotation, Camera->GetComponentLocation() + Reach);
        Grips[Hand] = FGripMotion{};
    }
    bSimulatingHands = true;
    FocusedToy = INDEX_NONE;
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SIMULATOR CONTROLS READY"));
}

void AWorkshopPawn::BeginEmulatorHandMotion()
{
    if (bSimulatingHands)
    {
        return;
    }
    for (int32 Hand = 0; Hand < UE_ARRAY_COUNT(SimulatedHands); ++Hand)
    {
        SimulatedHands[Hand] = Grips[Hand].Pose;
        SimulatedHands[Hand].AddToTranslation(-Grips[Hand].Pose.GetRotation().RotateVector(PinchOffset(Hand)));
    }
    bSimulatingHands = true;
}

void AWorkshopPawn::PlayHeldToyFromGaze(UChildlikeToyScene& Toys, int32 Direction, TOptional<FVector> TopSurface)
{
    if (HeldToy == INDEX_NONE || !HandMovements.IsEmpty())
    {
        return;
    }
    BeginEmulatorHandMotion();
    SimulateToyMotion(Toys, Direction, TopSurface);
    if (!HandMovements.IsEmpty())
    {
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE WINDOW GAZE PLAY TOY %d"), HeldToy);
    }
}

void AWorkshopPawn::SwingSleepingYoYo(UChildlikeToyScene& Toys)
{
    if (HeldToy != 0 || !Toys.IsYoYoSleeping() || !HandMovements.IsEmpty())
    {
        return;
    }
    BeginEmulatorHandMotion();
    const FTransform& Grip = Grips[1].Pose;
    const FVector Anchor = Grip.GetLocation();
    const FQuat Rotation = Grip.GetRotation();
    // Keep the string paid out. The anchor motion transfers momentum to the
    // sleeping yo-yo through the same string constraint as a real hand movement.
    QueueSimulatorMove(1, Anchor + FVector(0, -24.0, 0), Rotation, 0.21f);
    QueueSimulatorMove(1, Anchor + FVector(0, 24.0, 0), Rotation, 0.39f);
    QueueSimulatorMove(1, Anchor, Rotation, 0.29f);
}

void AWorkshopPawn::StopEmulatorToyMotion()
{
    if (bEmulatorGaze)
    {
        HandMovements.Reset();
        MotionTime = 0;
        ReleaseLeftPinch();
        bSimulatingHands = false;
    }
}

void AWorkshopPawn::TakeEmulatorToy(UChildlikeToyScene& Toys, int32 Toy)
{
    if (HeldToy != INDEX_NONE || Toy == INDEX_NONE || !HandMovements.IsEmpty())
    {
        return;
    }
    BeginEmulatorHandMotion();
    ReachingToy = Toy;
    const FVector Center = Toys.GetToyCenter(Toy);
    const FVector Reach = Toy == 1 ? Center + Toys.GetTopAxis() * 5.0 : Center + FVector(0, 0, 2.7);
    const FQuat Heading = FRotator(0, Camera->GetComponentRotation().Yaw, 0).Quaternion();
    const FQuat HandRotation = Heading * FRotator(-2, -16, 15).Quaternion();
    QueueSimulatorMove(1, Reach + FVector(0, 0, 13.5), HandRotation, 0.34f);
    QueueSimulatorMove(1, Reach, HandRotation, 0.16f, EHandAction::TakeToy);
}

void AWorkshopPawn::ReturnEmulatorToy(UChildlikeToyScene& Toys)
{
    BeginEmulatorHandMotion();
    FTransform Rest = Toys.GetRestGrip(HeldToy, Grips[1].Pose.GetRotation());
    if (HeldToy == 0)
    {
        Rest.AddToTranslation(Grips[1].Pose.GetLocation() - YoYoGrip().GetLocation());
    }
    const FVector Lift(0, 0, 15.0);
    FVector Clear = Grips[1].Pose.GetLocation();
    Clear.Z = FMath::Max(Clear.Z, Rest.GetLocation().Z + Lift.Z);
    QueueSimulatorMove(1, Clear, Grips[1].Pose.GetRotation(), 0.23f);
    QueueSimulatorMove(1, Rest.GetLocation() + Lift, Rest.GetRotation(), 0.33f);
    QueueSimulatorMove(1, Rest.GetLocation(), Rest.GetRotation(), 0.24f, EHandAction::ReturnToy);
}

void AWorkshopPawn::PlaceEmulatorCar(UChildlikeToyScene& Toys, bool bBegin, bool bPushAfter, bool bTap)
{
    BeginEmulatorHandMotion();
    bTapAfterPlacement = bTap;
    const FTransform Current = Toys.GetCarPose();
    if (HeldToy == INDEX_NONE)
    {
        const FVector Reach = Current.GetLocation() + FVector(0, 0, 3.6);
        const FQuat Rotation = Grips[1].Pose.GetRotation();
        QueueSimulatorMove(1, Reach + FVector(0, 0, 10), Rotation, 0.38f);
        QueueSimulatorMove(1, Reach, Rotation, 0.18f,
            bPushAfter ? EHandAction::GripCarForPush : EHandAction::GripCarForTurn);
        return;
    }

    const FTransform Placement = Toys.GetCarTablePlacement(bBegin);
    auto Carry = [this, &Toys](const FTransform& CarPose, float Seconds, EHandAction OnArrival = EHandAction::None)
    {
        const FTransform Grip = Toys.GetGripForCarPose(CarPose);
        QueueSimulatorMove(1, Grip.GetLocation(), Grip.GetRotation(), Seconds, OnArrival);
    };
    FTransform Lift = Current;
    const double TableFront = Placement.GetLocation().X - 11.0;
    if (Current.GetLocation().Z < Placement.GetLocation().Z - 2.0 && Current.GetLocation().X > TableFront - 14.0)
    {
        Lift.SetLocation(FVector(TableFront - 16.0, Current.GetLocation().Y, Current.GetLocation().Z));
        Carry(Lift, 0.24f);
    }
    const FVector Up(0, 0, 13.0);
    const FTransform AboveTable(Placement.GetRotation(), Placement.GetLocation() + Up);
    Lift.SetLocation(FVector(Lift.GetLocation().X, Lift.GetLocation().Y,
        FMath::Max(Lift.GetLocation().Z, AboveTable.GetLocation().Z)));
    Carry(Lift, 0.32f);
    Carry(AboveTable, 0.44f);
    Carry(Placement, 0.30f, bPushAfter ? EHandAction::PlaceAndPushCar : EHandAction::PlaceCar);
}

void AWorkshopPawn::PushEmulatorCar(UChildlikeToyScene& Toys, bool bTap)
{
    const bool bCarTrial = Trials.Phase == FWorkshopTrials::EPhase::Playing && Trials.GetToy() == 2;
    const bool bChain = ChainStage != EChainStage::Closed;
    if (!HandMovements.IsEmpty() || (bCarTrial && (!Toys.IsCarOnTable() || Trials.DidMiss()))
        || (bChain && (ChainStage != EChainStage::Ready || !Toys.IsCarOnTable())))
    {
        return;
    }
    if (HeldToy == 2 || (!bCarTrial && !bChain && !Toys.CanPushCarOnTable()))
    {
        PlaceEmulatorCar(Toys, !bEmulatorTableCar, true, bTap);
        return;
    }
    BeginEmulatorHandMotion();
    const FTransform Pose = Toys.GetCarPose();
    const FVector Forward = Pose.GetRotation().GetForwardVector().GetSafeNormal2D();
    const FQuat HandRotation = FRotator(-8.0, Forward.Rotation().Yaw, 0.0).Quaternion();
    const FVector TipToPinch = HandRotation.RotateVector(PinchOffset(1) - IndexTipOffset(1));
    const FVector Rear = Pose.GetLocation() - Forward * 9.55 + FVector(0, 0, 0.25) + TipToPinch;
    const FVector Start = Rear - Forward * 8.0;
    const FVector End = Rear + Forward * 1.0;
    const FVector Lift(0, 0, 7.0);
    CarPushStart = Pose.GetLocation();
    QueueSimulatorMove(1, Start + Lift, HandRotation, 0.32f);
    QueueSimulatorMove(1, Start, HandRotation, 0.17f);
    const float PushTime = bTap ? 0.27f : bChain ? 0.081f : bCarTrial ? 0.108f : 0.155f;
    QueueSimulatorMove(1, End, HandRotation, PushTime);
    QueueSimulatorMove(1, End + Lift, HandRotation, 0.26f, EHandAction::FinishCarPush);
}

#if !UE_BUILD_SHIPPING
void AWorkshopPawn::SimulateInput(const TArray<FString>& Args)
{
    const AWorkshopGameMode* Mode = GetWorld()->GetAuthGameMode<AWorkshopGameMode>();
    UChildlikeToyScene* Toys = Mode ? Mode->GetToys() : nullptr;
    if (!bUsingXR || !Toys || Args.Num() != 1)
    {
        return;
    }

    const FString& Key = Args[0];
    if (!bSimulatingHands)
    {
        return;
    }
    if (Key == TEXT("stop") || Key == TEXT("reset") || Key == TEXT("grab"))
    {
        HandMovements.Reset();
        MotionTime = 0;
        ReleaseLeftPinch();
        if (Key == TEXT("stop"))
        {
            ReleaseHeldToy(*Toys, false);
            bSimulatingHands = false;
            FocusedToy = INDEX_NONE;
        }
        else if (Key == TEXT("reset"))
        {
            ResetToy();
            StartSimulatorHands();
        }
        else
        {
            GrabOrReleaseToy();
        }
    }
    else if (HandMovements.IsEmpty() && (Key == TEXT("play") || Key == TEXT("reverse")))
    {
        SimulateToyMotion(*Toys, Key == TEXT("reverse") ? -1 : 1);
    }
    else if (HandMovements.IsEmpty() && Key == TEXT("alternate"))
    {
        SimulateAlternateMotion(*Toys);
    }
}
#endif

void AWorkshopPawn::QueueSimulatorMove(int32 Hand, FVector Pinch, FQuat Rotation, float Seconds,
                                       EHandAction OnArrival)
{
    HandMovements.Add({FTransform(Rotation, Pinch), Seconds, Hand, OnArrival});
}

void AWorkshopPawn::SimulateToyMotion(UChildlikeToyScene& Toys, int32 Direction, TOptional<FVector> TopSurface)
{
    const FTransform Right = Grips[1].Pose;
    const FQuat Rotation = Right.GetRotation();
    if (HeldToy == 0)
    {
        if (Toys.IsYoYoInHand())
        {
            PressAction();
            FVector ThrowOrigin = Right.GetLocation();
            if (bEmulatorGaze)
            {
                // Give the string room to extend in front of the table, even with a low camera.
                ThrowOrigin.X = FMath::Min(ThrowOrigin.X, Toys.TabletopPlacement(0).X - 60.0);
                ThrowOrigin.Z = FMath::Max(ThrowOrigin.Z, 140.0);
                if (!ThrowOrigin.Equals(Right.GetLocation(), 1.0))
                {
                    QueueSimulatorMove(1, ThrowOrigin, Rotation, 0.28f);
                }
            }
            const FVector Axle = Rotation.GetRightVector();
            const FQuat WoundUp = FQuat(Axle, -0.45) * Rotation;
            const FQuat Flick = FQuat(Axle, 2.38) * Rotation;
            QueueSimulatorMove(1, ThrowOrigin + FVector(bEmulatorGaze ? 0 : -6, 0, 28), WoundUp, 0.18f);
            QueueSimulatorMove(1, ThrowOrigin + FVector(bEmulatorGaze ? 0 : 7, 0, -22), Flick, 0.083f,
                EHandAction::UnpinchRight);
        }
        else if (Toys.CanTugYoYo())
        {
            QueueSimulatorMove(1, Right.GetLocation() + FVector(0, 0, 27), Rotation, 0.165f);
        }
    }
    else if (HeldToy == 1)
    {
        PressAction();
        const FVector Spindle = TopSurface.Get(Toys.TabletopPlacement(1)) + FVector(0, 0, 11.8);
        const bool bSlow = Direction == 2;
        const double TurnDirection = Direction < 0 ? -1.0 : 1.0;
        const FQuat Ready = FQuat(FVector::UpVector, TurnDirection * (bSlow ? -0.55 : -0.78)) * Rotation;
        const FQuat Twisted = FQuat(FVector::UpVector, TurnDirection * (bSlow ? 0.86 : 1.36)) * Rotation;
        if (bEmulatorGaze)
        {
            FVector Clear = Right.GetLocation();
            const double FrontClearance = Toys.TabletopPlacement(0).X - 38.0;
            if (Clear.X > FrontClearance && Clear.Z < Spindle.Z)
            {
                Clear.X = FrontClearance;
                QueueSimulatorMove(1, Clear, Rotation, 0.25f);
            }
            const FVector Lift(0, 0, 14.0);
            Clear.Z = FMath::Max(Clear.Z, Spindle.Z + Lift.Z);
            QueueSimulatorMove(1, Clear, Rotation, 0.32f);
            QueueSimulatorMove(1, Spindle + Lift, Ready, 0.38f);
            QueueSimulatorMove(1, Spindle, Ready, 0.26f);
        }
        else
        {
            QueueSimulatorMove(1, Spindle, Ready, 0.58f);
        }
        QueueSimulatorMove(1, Spindle, Twisted, bSlow ? 0.082f : 0.064f, EHandAction::UnpinchRight);
    }
    else if (HeldToy == 2 || (HeldToy == INDEX_NONE && FocusedToy == 2))
    {
        const bool bHoldingCar = HeldToy == 2;
        const FVector Center = bHoldingCar ? Toys.TabletopPlacement(2) : Toys.GetCarLocation();
        const FVector ToPinch = bHoldingCar ? FVector::ZeroVector
            : Rotation.RotateVector(PinchOffset(1) - IndexTipOffset(1));
        const FVector Start = Center - FVector(bHoldingCar ? 12 : 24, 3, 0) + ToPinch;
        QueueSimulatorMove(1, Start, Rotation, 0.54f);
        const FVector End = Center + FVector(bHoldingCar ? 10 : 1, -3, 0) + ToPinch;
        QueueSimulatorMove(1, End, Rotation, 0.105f, bHoldingCar ? EHandAction::LetGo : EHandAction::None);
    }
    else if (HeldToy == 3)
    {
        const FTransform Cube = Toys.GetCubePose();
        const FQuat LeftRotation = Grips[0].Pose.GetRotation();
        const int32 AxisIndex = CubeFace / 2;
        FVector Axis = FVector::ZeroVector;
        FVector Radial = FVector::ZeroVector;
        Axis[AxisIndex] = CubeFace % 2 ? -1.0 : 1.0;
        Radial[(AxisIndex + 1) % 3] = 4.0;
        const FVector FaceCenter = Axis * 7.17;
        QueueSimulatorMove(0, Cube.TransformPosition(FaceCenter + Radial), LeftRotation, 0.34f, EHandAction::PinchLeft);
        constexpr int32 Segments = 6;
        for (int32 I = 1; I <= Segments; ++I)
        {
            const double Angle = Direction * UE_HALF_PI * double(I) / Segments;
            const FVector Edge = Cube.TransformPosition(FaceCenter + FQuat(Axis, Angle).RotateVector(Radial));
            QueueSimulatorMove(0, Edge, LeftRotation, 0.035f, I == Segments ? EHandAction::UnpinchLeft : EHandAction::None);
        }
    }
}

void AWorkshopPawn::SimulateAlternateMotion(UChildlikeToyScene& Toys)
{
    const FTransform& Right = Grips[1].Pose;
    if (HeldToy == 0 && Toys.IsYoYoSleeping())
    {
        FVector Lower = Right.GetLocation();
        Lower.Z = 74.0;
        QueueSimulatorMove(1, Lower, Right.GetRotation(), 0.46f);
    }
    else if (HeldToy == INDEX_NONE && FocusedToy == 2)
    {
        const FQuat Rotation = Right.GetRotation();
        const FVector ToPinch = Rotation.RotateVector(PinchOffset(1) - IndexTipOffset(1));
        const FVector Roof = Toys.GetCarLocation() + FVector(-2.8, -1.2, 6.05) + ToPinch;
        QueueSimulatorMove(1, Roof + FVector(0, 0, 8), Rotation, 0.52f);
        QueueSimulatorMove(1, Roof, Rotation, 0.19f);
        QueueSimulatorMove(1, Roof + FVector(6.0, 2.5, 0), Rotation, 0.47f);
        QueueSimulatorMove(1, Roof + FVector(6.0, 2.5, 8), Rotation, 0.16f);
    }
    else if (HeldToy == 3)
    {
        const FTransform Cube = Toys.GetCubePose();
        const FQuat Rotation = Grips[0].Pose.GetRotation();
        const FVector ToPinch = Rotation.RotateVector(PinchOffset(0) - IndexTipOffset(0));
        QueueSimulatorMove(0, Cube.TransformPosition({5, 0, 17}) + ToPinch, Rotation, 0.34f);
        QueueSimulatorMove(0, Cube.TransformPosition({5, 0, 7.26}) + ToPinch, Rotation, 0.17f);
        QueueSimulatorMove(0, Cube.TransformPosition({4.24, 2.65, 7.26}) + ToPinch, Rotation, 0.042f);
        QueueSimulatorMove(0, Cube.TransformPosition({2.19, 4.49, 7.26}) + ToPinch, Rotation, 0.042f);
        QueueSimulatorMove(0, Cube.TransformPosition({1.35, 5.3, 15.0}) + ToPinch, Rotation, 0.075f);
    }
}

AWorkshopPawn::EHandAction AWorkshopPawn::MoveSimulatorHands(float Dt)
{
    if (!bSimulatingHands || HandMovements.IsEmpty())
    {
        return EHandAction::None;
    }

    const FHandMovement& Movement = HandMovements[0];
    FTransform& Pose = SimulatedHands[Movement.Hand];
    const FVector Pinch = PinchOffset(Movement.Hand);
    if (MotionTime <= 0)
    {
        MotionStart = Pose;
        MotionStart.SetLocation(Pose.TransformPositionNoScale(Pinch));
    }
    MotionTime += Dt;
    Pose.Blend(MotionStart, Movement.Target, FMath::Min(MotionTime / Movement.Duration, 1.0f));
    Pose.AddToTranslation(-Pose.GetRotation().RotateVector(Pinch));
    if (MotionTime < Movement.Duration)
    {
        return EHandAction::None;
    }

    const EHandAction Action = Movement.OnArrival;
    if (Action == EHandAction::UnpinchRight || Action == EHandAction::LetGo)
    {
        // Sample the hand trajectory at release so a slow frame cannot discard a short throw.
        constexpr float SampleFraction = 0.1f;
        FTransform BeforeRelease;
        BeforeRelease.Blend(MotionStart, Movement.Target, 1.0f - SampleFraction);
        const double SampleSeconds = SampleFraction * Movement.Duration;
        SimulatorReleaseVelocity = ((Movement.Target.GetLocation() - MotionStart.GetLocation())
            / Movement.Duration).GetClampedToMaxSize(750.0);
        FQuat Rotation = (Movement.Target.GetRotation() * BeforeRelease.GetRotation().Inverse()).GetNormalized();
        Rotation.EnforceShortestArcWith(FQuat::Identity);
        FVector Axis;
        double Angle;
        Rotation.ToAxisAndAngle(Axis, Angle);
        SimulatorReleaseAngularVelocity = (Axis * (Angle / SampleSeconds)).GetClampedToMaxSize(110.0);
    }
    HandMovements.RemoveAt(0, EAllowShrinking::No);
    MotionTime = 0;
    return Action;
}

void AWorkshopPawn::FinishSimulatorMotion(UChildlikeToyScene& Toys, EHandAction Action)
{
    if (Action == EHandAction::UnpinchRight || Action == EHandAction::LetGo)
    {
        Grips[1].LinearVelocity = SimulatorReleaseVelocity;
        Grips[1].AngularVelocity = SimulatorReleaseAngularVelocity;
    }
    switch (Action)
    {
    case EHandAction::TakeToy:
        {
            const int32 Toy = ReachingToy;
            ReachingToy = INDEX_NONE;
            GrabToy(Toys, Toy);
            if (HeldToy != Toy)
            {
                break;
            }
            const FVector Reach = Grips[1].Pose.GetLocation();
            const FQuat Rotation = Grips[1].Pose.GetRotation();
            const FQuat Heading = FRotator(0, Camera->GetComponentRotation().Yaw, 0).Quaternion();
            FVector Present = Camera->GetComponentLocation() + Heading.RotateVector(FVector(58, 13, 0));
            Present.Z = FMath::Clamp(Camera->GetComponentLocation().Z - 16.0, 95.0, 136.0);
            QueueSimulatorMove(1, Reach + FVector(0, 0, 13.0), Rotation, 0.18f);
            QueueSimulatorMove(1, Present, Rotation, 0.30f);
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE WINDOW GAZE PICKUP %s"), ToyName(Toy));
            break;
        }
    case EHandAction::ReturnToy: PutToyBack(Toys); break;
    case EHandAction::TakeBridge:
        {
            if (ChainStage != EChainStage::SetBridge || ChainMotionSlot == INDEX_NONE)
            {
                break;
            }
            const FTransform& Grip = Grips[1].Pose;
            Toys.GrabBridge(Grip);
            bHoldingBridge = true;
            const FTransform Placement = Toys.GetGripForBridgeSlot(ChainMotionSlot);
            const FVector Up(0, 0, 14.0);
            QueueSimulatorMove(1, Grip.GetLocation() + Up, Grip.GetRotation(), 0.14f);
            QueueSimulatorMove(1, Placement.GetLocation() + Up, Placement.GetRotation(), 0.22f);
            QueueSimulatorMove(1, Placement.GetLocation(), Placement.GetRotation(), 0.18f, EHandAction::SetBridge);
            break;
        }
    case EHandAction::SetBridge:
        FinishBridgePlacement(Toys, ChainMotionSlot);
        QueueSimulatorMove(1, Grips[1].Pose.GetLocation() + FVector(-15, -5, 12), Grips[1].Pose.GetRotation(), 0.23f);
        break;
    case EHandAction::UnpinchRight: ReleaseAction(); break;
    case EHandAction::LetGo: GrabOrReleaseToy(); break;
    case EHandAction::PinchLeft: PinchLeft(); break;
    case EHandAction::UnpinchLeft: ReleaseLeftPinch(); break;
    case EHandAction::GripCarForTurn:
    case EHandAction::GripCarForPush:
        SelectedToy = HeldToy = 2;
        Toys.Grab(2, Grips[1].Pose, true);
        PlaceEmulatorCar(Toys, false, Action == EHandAction::GripCarForPush, bTapAfterPlacement);
        break;
    case EHandAction::PlaceCar:
    case EHandAction::PlaceAndPushCar:
        if (Toys.IsCarOnTable())
        {
            ReleaseHeldToy(Toys, false);
            bEmulatorTableCar = true;
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE TABLE CAR PLACED %s"), *Toys.GetCarLocation().ToCompactString());
            if (Action == EHandAction::PlaceAndPushCar)
            {
                PushEmulatorCar(Toys, bTapAfterPlacement);
            }
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("CHILDLIKE TABLE CAR PLACEMENT BLOCKED %s"),
                *Toys.GetCarLocation().ToCompactString());
        }
        break;
    case EHandAction::FinishCarPush:
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE TABLE CAR ROLL %.2f cm WHEELS %.1f RPM HEIGHT %.2f"),
            FVector::Dist2D(CarPushStart, Toys.GetCarLocation()), Toys.GetCarWheelRPM(), Toys.GetCarLocation().Z);
        break;
    default: break;
    }
}
#endif
