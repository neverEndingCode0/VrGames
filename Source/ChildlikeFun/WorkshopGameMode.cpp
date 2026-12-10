#include "WorkshopGameMode.h"
#include "TransparentGripHand.h"

#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "EnhancedInputComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "InputAction.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "MotionControllerComponent.h"
#include "ProceduralMeshComponent.h"
#include "ToyScene.h"
#include "UObject/ConstructorHelpers.h"

#if PLATFORM_ANDROID
#include "AndroidPermissionFunctionLibrary.h"
#include "OpenXRBlueprintFunctionLibrary.h"
#endif

#if PLATFORM_ANDROID
#include <sys/system_properties.h>
#endif

#if WITH_EDITOR
#include "Editor.h"
#include "Engine/GameViewportClient.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "PlayInEditorDataTypes.h"
#include "WorkshopProgress.h"
#endif

namespace
{
const TCHAR* ToyNames[] = {TEXT("YO-YO"), TEXT("SPINNING TOP"), TEXT("RALLY CAR"), TEXT("3x3 CUBE")};

#if WITH_EDITOR
FAutoConsoleCommand WorkshopSmokeCommand(TEXT("Childlike.SmokeTest"),
    TEXT("Run the standalone workshop smoke test. Pass Rendered to capture a memory report with Metal enabled."),
    FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
    {
        if (!GEditor || GEditor->IsPlaySessionInProgress() || GEditor->PlayWorld)
        {
            UE_LOG(LogTemp, Warning, TEXT("Stop the existing play session before running the workshop smoke test."));
            return;
        }

        FRequestPlaySessionParams Session;
        Session.SessionDestination = EPlaySessionDestinationType::NewProcess;
        const FString SmokeLogPath = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Smoke-Editor.log"));
        const TCHAR* RenderOptions = Args.Contains(TEXT("Rendered"))
            ? TEXT("-nohighdpi -ExecCmds=\"MemReport -full\"") : TEXT("-nullrhi");
        Session.AdditionalStandaloneCommandLineParameters = FString::Printf(
            TEXT("-ChildlikeSmoke %s -nosound -unattended -abslog=\"%s\""), RenderOptions, *SmokeLogPath);
        UE_LOG(LogTemp, Display, TEXT("Workshop smoke test log: %s"), *SmokeLogPath);
        GEditor->RequestPlaySession(Session);
    }));
#endif

UChildlikeToyScene* ToysFor(const UObject* Context)
{
    const AWorkshopGameMode* Mode = Context->GetWorld()->GetAuthGameMode<AWorkshopGameMode>();
    return Mode ? Mode->GetToys() : nullptr;
}
}

AWorkshopPawn::AWorkshopPawn()
    : BuilderPiece(EWorkshopPiece::Domino)
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("TrackingOrigin")));
    ViewRig = CreateDefaultSubobject<USceneComponent>(TEXT("ViewRig"));
    ViewRig->SetupAttachment(GetRootComponent());
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Head"));
    Camera->SetupAttachment(ViewRig);
    Camera->bUsePawnControlRotation = false;
    Camera->SetFieldOfView(82.0f);

    RoomFadePlane = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RoomViewFade"));
    RoomFadePlane->SetupAttachment(Camera);
    RoomFadePlane->SetRelativeLocation(FVector(23.0, 0, 0));
    RoomFadePlane->SetRelativeRotation(FRotator(90, 0, 0));
    RoomFadePlane->SetRelativeScale3D(FVector(1.20));
    RoomFadePlane->SetCastShadow(false);
    RoomFadePlane->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    RoomFadePlane->SetTranslucentSortPriority(100);
    RoomFadePlane->SetHiddenInGame(true);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    RoomFadePlane->SetStaticMesh(Plane.Object);

    CreatePicoHands();
    CreateToyLabel();
    CreateGazeDot();
}

void AWorkshopPawn::BeginPlay()
{
    Super::BeginPlay();
    BuildControllerHands();
#if PLATFORM_ANDROID
    ConfigureSimulatorInput();
#endif
    InitializeInterface();
    Trials.LoadRecord();
    LoadJourney();
    HomeMenuUntil = GetWorld()->GetTimeSeconds() + 8.0;
    SetXRMode(UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled());
}

void AWorkshopPawn::CreateToyLabel()
{
    ToyLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("ToyName"));
    ToyLabel->SetupAttachment(GetRootComponent());
    ToyLabel->SetHorizontalAlignment(EHTA_Center);
    ToyLabel->SetVerticalAlignment(EVRTA_TextCenter);
    ToyLabel->SetTextRenderColor(FColor(255, 240, 212));
    ToyLabel->SetWorldSize(2.8f);
    ToyLabel->SetCastShadow(false);

    ToyLabelPlate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ToyNameBackground"));
    ToyLabelPlate->SetupAttachment(ToyLabel);
    ToyLabelPlate->SetRelativeLocation(FVector(-0.8, 0, 0));
    ToyLabelPlate->SetRelativeScale3D(FVector(0.01, 0.39, 0.082));
    ToyLabelPlate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ToyLabelPlate->SetCastShadow(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Surface(TEXT("/Game/Materials/InterfaceSurface.InterfaceSurface"));
    ToyLabelPlate->SetStaticMesh(Cube.Object);
    ToyLabelPlate->SetMaterial(0, Surface.Object);
    CreatePlayCard(Cube.Object, Surface.Object);
    ToyLabel->SetHiddenInGame(true, true);
}

void AWorkshopPawn::CreateGazeDot()
{
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Surface(TEXT("/Game/Materials/InterfaceSurface.InterfaceSurface"));
    GazeDotOutline = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GazeDotOutline"));
    GazeDot = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GazeDot"));
    for (UStaticMeshComponent* Part : {GazeDot.Get(), GazeDotOutline.Get()})
    {
        Part->SetupAttachment(Camera);
        Part->SetStaticMesh(Sphere.Object);
        Part->SetMaterial(0, Surface.Object);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCastShadow(false);
        Part->SetHiddenInGame(true);
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(ConfirmSparks); ++Index)
    {
        auto* Spark = CreateDefaultSubobject<UStaticMeshComponent>(FName(*FString::Printf(TEXT("ConfirmSpark%d"), Index)));
        Spark->SetupAttachment(Camera);
        Spark->SetStaticMesh(Sphere.Object);
        Spark->SetMaterial(0, Surface.Object);
        Spark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Spark->SetCastShadow(false);
        Spark->SetHiddenInGame(true);
        ConfirmSparks[Index] = Spark;
    }
    PlaceGazeDot(208.0, false);
}

void AWorkshopPawn::PlaceGazeDot(double Distance, bool bFocused)
{
    Distance = FMath::Clamp(Distance, 22.0, bEmulatorGaze ? 61.0 : 82.0);
    const double Scale = Distance / 105.0 * (bEmulatorGaze ? 1.53 : 1.24);
    const double Diameter = (bFocused ? 0.014 : 0.010) * Scale;
    const FTransform View = Camera->GetComponentTransform();
    const FVector LocalOrigin = bEyeAim ? View.InverseTransformPositionNoScale(InteractionOrigin) : FVector::ZeroVector;
    const FVector LocalRay = View.InverseTransformVectorNoScale(InteractionDirection);
    GazeDot->SetRelativeLocation(LocalOrigin + LocalRay * (Distance - 0.22));
    GazeDot->SetRelativeRotation(LocalRay.Rotation());
    GazeDot->SetRelativeScale3D(FVector(0.002, Diameter, Diameter));
    GazeDotOutline->SetRelativeLocation(LocalOrigin + LocalRay * Distance);
    GazeDotOutline->SetRelativeRotation(LocalRay.Rotation());
    GazeDotOutline->SetRelativeScale3D(FVector(0.002, 0.016 * Scale, 0.016 * Scale));
}

void AWorkshopPawn::StartConfirmEffect()
{
    ConfirmEffectStartedAt = GetWorld()->GetTimeSeconds();
    ConfirmEffectOrigin = GazeDot->GetComponentLocation();
    ConfirmEffectFacing = FRotationMatrix::MakeFromXZ(InteractionDirection, Camera->GetUpVector()).ToQuat();
    UpdateConfirmEffect();
}

void AWorkshopPawn::UpdateConfirmEffect()
{
    if (ConfirmEffectStartedAt < 0.0)
    {
        return;
    }
    const double Age = (GetWorld()->GetTimeSeconds() - ConfirmEffectStartedAt) / 0.31;
    const bool bVisible = Age < 1.0;
    const double Radius = FMath::Lerp(0.46, 3.7, FMath::InterpEaseOut(0.0, 1.0, FMath::Min(Age, 1.0), 2.5));
    const double Scale = 1.0 - FMath::Min(Age, 1.0);
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(ConfirmSparks); ++Index)
    {
        UStaticMeshComponent* Spark = ConfirmSparks[Index];
        Spark->SetHiddenInGame(!bVisible);
        if (bVisible)
        {
            const double Angle = Index * 2.0 * UE_PI / UE_ARRAY_COUNT(ConfirmSparks);
            const FQuat Facing = ConfirmEffectFacing * FQuat(FVector::ForwardVector, Angle);
            Spark->SetWorldLocationAndRotation(ConfirmEffectOrigin + Facing.GetRightVector() * Radius, Facing);
            Spark->SetWorldScale3D(FVector(0.002, 0.015, 0.005) * Scale);
        }
    }
    if (!bVisible)
    {
        ConfirmEffectStartedAt = -1.0;
    }
}

bool AWorkshopPawn::GetControllerGripPose(int32 Index, FTransform& Pose, bool* bPlaceholder) const
{
    if (bPlaceholder)
    {
        *bPlaceholder = false;
    }
#if PLATFORM_ANDROID
    if (bSimulatingHands)
    {
        Pose = SimulatedHands[Index];
        return true;
    }
#endif
    const UMotionControllerComponent* Grip = HandGripSources[Index];
    const bool bTracked = Grip && Grip->IsTracked();
    if (!bTracked && !bEmulatorGaze)
    {
        return false;
    }
    if (bTracked)
    {
        Pose = Grip->GetComponentTransform();
    }
    const UMotionControllerComponent* OtherGrip = HandGripSources[1 - Index];
    if (!bTracked || (OtherGrip && OtherGrip->IsTracked() && Pose.GetLocation().Equals(OtherGrip->GetComponentLocation(), 0.5)))
    {
        // The emulator can return the same placeholder pose for both controllers.
        if (bPlaceholder)
        {
            *bPlaceholder = true;
        }
        const double Side = Index == 0 ? -1.0 : 1.0;
        const FTransform& View = Camera->GetComponentTransform();
        Pose = FTransform(View.GetRotation() * FRotator(9, -Side * 22, Side * 28).Quaternion(),
            View.TransformPositionNoScale(FVector(58, Side * 24, -17)));
    }
    return true;
}

FVector AWorkshopPawn::PinchOffset(int32 Index)
{
    return TransparentGripPinchOffset(Index);
}

FVector AWorkshopPawn::IndexTipOffset(int32 Index)
{
    return FVector(12.9, (Index == 0 ? 1.0 : -1.0) * 2.38 * 1.15, -2.58);
}

bool AWorkshopPawn::IsControllerPinching(int32 Index) const
{
    return Index == 0 ? bLeftPinching : bHoldingBridge || (HeldToy != INDEX_NONE && (HeldToy != 0 || bHoldingYoYoSpool));
}

FTransform AWorkshopPawn::YoYoGrip() const
{
    const FTransform& Grip = Grips[1].Pose;
    const FHand& Hand = Hands[1];
    if (Hand.bTracked && !Hand.MiddleAxis.IsNearlyZero())
    {
        const FQuat Rotation = FRotationMatrix::MakeFromYX(Grip.GetRotation().GetRightVector(), Hand.MiddleAxis).ToQuat();
        return FTransform(Rotation, Hand.MiddleKnuckle);
    }
    return FTransform(Grip.GetRotation(), Grip.TransformPositionNoScale(FVector(-1.5, 1.6, 0.78)));
}

void AWorkshopPawn::UpdateGripMotion(int32 Index, float Dt)
{
    const FHand& Hand = Hands[Index];
    FGripMotion& Motion = Grips[Index];
    FTransform Pose;
    FVector Tip = FVector::ZeroVector;
    FVector PinchSpan = FVector::ZeroVector;
    EGripSource Source = EGripSource::None;
    if (Hand.bTracked)
    {
        Pose = FTransform(Hand.Wrist, Hand.Pinch);
        Tip = Hand.IndexTip;
        PinchSpan = Hand.IndexTip - Hand.ThumbTip;
        Source = EGripSource::Hand;
    }
    else
    {
        bool bPlaceholder = false;
        if (GetControllerGripPose(Index, Pose, &bPlaceholder))
        {
            const FVector Offset = IsControllerPinching(Index) ? PinchOffset(Index) + FVector(0.68, 0, 0.64)
                : IndexTipOffset(Index);
            Tip = Pose.TransformPositionNoScale(Offset);
            Pose.SetLocation(Pose.TransformPositionNoScale(PinchOffset(Index)));
            Source = bPlaceholder ? EGripSource::Placeholder : EGripSource::Controller;
        }
    }

    const FVector Delta = Pose.GetLocation() - Motion.Pose.GetLocation();
    FQuat Rotation = (Pose.GetRotation() * Motion.Pose.GetRotation().Inverse()).GetNormalized();
    Rotation.EnforceShortestArcWith(FQuat::Identity);
    FVector Axis;
    double Angle;
    Rotation.ToAxisAndAngle(Axis, Angle);
    Motion.bContinuous = Source != EGripSource::None && Source != EGripSource::Placeholder
        && Source == Motion.Source && Dt >= 0.001f && Dt < 0.12f
        && Delta.SizeSquared() < FMath::Square(45.0) && Angle < 2.25;
    Motion.WristDelta = Motion.bContinuous ? Rotation : FQuat::Identity;
    Motion.PreviousTip = Motion.bContinuous ? Motion.Tip : Tip;
    Motion.PreviousPinchSpan = Motion.bContinuous ? Motion.PinchSpan : PinchSpan;
    const double Weight = 1.0 - FMath::Exp(-44.0 * Dt);
    Motion.TipVelocity = Motion.bContinuous ? ((Tip - Motion.PreviousTip) / Dt).GetClampedToMaxSize(750.0)
        : FVector::ZeroVector;
    Motion.LinearVelocity = Motion.bContinuous
        ? FMath::Lerp(Motion.LinearVelocity, (Delta / Dt).GetClampedToMaxSize(750.0), Weight) : FVector::ZeroVector;
    Motion.AngularVelocity = Motion.bContinuous
        ? FMath::Lerp(Motion.AngularVelocity, (Axis * (Angle / Dt)).GetClampedToMaxSize(110.0), Weight) : FVector::ZeroVector;
    Motion.Tip = Tip;
    Motion.PinchSpan = PinchSpan;
    Motion.Source = Source;
    if (Source != EGripSource::None)
    {
        Motion.Pose = Pose;
    }
}

void AWorkshopPawn::UpdateHeldTop(UChildlikeToyScene& Toys, float Dt)
{
    const FHand& Hand = Hands[1];
    const FGripMotion& Grip = Grips[1];
    if (Hand.bTracked && Hand.bPinching)
    {
        const FVector Axis = Toys.GetTopAxis();
        const FVector Before = FVector::VectorPlaneProject(Grip.WristDelta.RotateVector(Grip.PreviousPinchSpan), Axis);
        const FVector Now = FVector::VectorPlaneProject(Grip.PinchSpan, Axis);
        double Roll = 0.0;
        if (bTopFingerGrip && Grip.bContinuous && Dt >= 0.001f && Before.SizeSquared() > 0.36 && Now.SizeSquared() > 0.36)
        {
            const double Step = FMath::Atan2(Axis | FVector::CrossProduct(Before, Now), Before | Now);
            if (FMath::Abs(Step) < 1.45)
            {
                Roll = Step;
            }
        }
        TopFingerRoll = FMath::UnwindRadians(TopFingerRoll + Roll);
        const double Spin = Dt >= 0.001f ? FMath::Clamp(Roll / Dt, -110.0, 110.0) : 0.0;
        TopFingerSpin = FMath::Lerp(TopFingerSpin, Spin, 1.0 - FMath::Exp(-60.0 * Dt));
        bTopFingerGrip = true;
    }
    else if (bTopFingerGrip)
    {
        bTopFingerGrip = false;
        TopFingerSpin = 0.0;
    }
    if (Grip.Source != EGripSource::None)
    {
        Toys.MoveGrip(1, Grip.Pose, Grip.LinearVelocity, TopFingerRoll);
    }
}

void AWorkshopPawn::UpdateHeldCube(UChildlikeToyScene& Toys, float Dt)
{
    const FGripMotion& Left = Grips[0];
    const bool bPinched = Left.Source != EGripSource::None && (bLeftPinching || Hands[0].bPinching);
    const bool bMovingIndex = Left.bContinuous && Left.TipVelocity.SizeSquared() >= FMath::Square(bSweepingCube ? 8.0 : 18.0);
    if (bDraggingCube)
    {
        if (bSweepingCube ? !bPinched && bMovingIndex : bPinched)
        {
            bDraggingCube = Toys.MoveCubeDrag(bSweepingCube ? Left.Tip : Left.Pose.GetLocation(), bSweepingCube ? Dt : 0.0f);
        }
        else
        {
            Toys.ReleaseCubeDrag(Left.Source != EGripSource::None && Left.Source != EGripSource::Placeholder);
            bDraggingCube = false;
        }
        bSweepingCube &= bDraggingCube;
        return;
    }
    if (bPinched)
    {
        bDraggingCube = Toys.BeginCubeDrag(Left.Pose.GetLocation());
    }
    else if (bMovingIndex && Toys.BeginCubeDrag(Left.PreviousTip, Left.Tip - Left.PreviousTip))
    {
        bSweepingCube = bDraggingCube = Toys.MoveCubeDrag(Left.Tip, Dt);
    }
}

void AWorkshopPawn::UpdateSpatialToys(UChildlikeToyScene& Toys, float Dt)
{
    if (bHoldingBridge && Grips[1].Source != EGripSource::None)
    {
        Toys.MoveBridge(Grips[1].Pose);
    }
    if (HeldToy != 2 && Dt > 0.0f)
    {
        for (int32 Index = 0; Index < 2; ++Index)
        {
            if (Index == 1 && HeldToy != INDEX_NONE)
            {
                continue;
            }
            const FGripMotion& Grip = Grips[Index];
            const bool bPushed = Grip.bContinuous && Toys.PushCar(Grip.PreviousTip, Grip.Tip, Grip.TipVelocity, Dt);
            if (bPushed && HeldToy == INDEX_NONE)
            {
                SelectedToy = 2;
            }
        }
    }

    if (HeldToy != INDEX_NONE)
    {
        FocusedToy = INDEX_NONE;
        const FGripMotion& Right = Grips[1];
        if (HeldToy == 0)
        {
            bHoldingYoYoSpool = Toys.IsYoYoInHand();
            if (Right.Source != EGripSource::None)
            {
                const FTransform Anchor = YoYoGrip();
                const FVector Offset = Anchor.GetLocation() - Right.Pose.GetLocation();
                Toys.MoveGrip(0, Anchor, Right.LinearVelocity + FVector::CrossProduct(Right.AngularVelocity, Offset));
            }
            if (Toys.IsYoYoTrickPlaying() && ControllerHands[1])
            {
#if PLATFORM_ANDROID
                if (HandModels[1])
                {
                    HandModels[1]->SetHiddenInGame(true);
                }
#endif
                FTransform Demonstration = Toys.GetYoYoTrickGrip();
                Demonstration.AddToTranslation(-Demonstration.GetRotation().RotateVector(PinchOffset(1)));
                ControllerHands[1]->SetWorldTransform(Demonstration);
                ControllerHands[1]->SetHiddenInGame(false);
                ControllerHands[1]->SetMeshSectionVisible(1, !bHoldingYoYoSpool);
                ControllerHands[1]->SetMeshSectionVisible(2, bHoldingYoYoSpool);
            }
        }
        else if (HeldToy == 1)
        {
            UpdateHeldTop(Toys, Dt);
        }
        else if (Right.Source != EGripSource::None)
        {
            Toys.MoveGrip(HeldToy, Right.Pose, Right.LinearVelocity);
        }
        if (HeldToy == 3)
        {
            UpdateHeldCube(Toys, Dt);
            if (LastHeardCubeMove != Toys.GetCubeMoves())
            {
                LastHeardCubeMove = Toys.GetCubeMoves();
                PlayFeedback(Toys.IsCubeSolved() ? EFeedback::Clear : EFeedback::Touch, Toys.GetToyCenter(3));
            }
        }
    }

    UpdatePlayCard(Toys, Dt);
}

const TCHAR* AWorkshopPawn::ToyName(int32 Index)
{
    return ToyNames[Index];
}

#if PLATFORM_ANDROID
void AWorkshopPawn::ConfigureSimulatorInput()
{
#if !UE_BUILD_SHIPPING
    bStartSimulatorHands = FParse::Param(FCommandLine::Get(), TEXT("ChildlikeSimControls"));
    bAllowEmulatorDwell = FParse::Param(FCommandLine::Get(), TEXT("ChildlikeHeadDwell"));
#endif
    char IsEmulator[PROP_VALUE_MAX] = {};
    __system_property_get("ro.kernel.qemu", IsEmulator);
    const bool bIsEmulator = FCStringAnsi::Strcmp(IsEmulator, "1") == 0;
    const bool bSmoke = FParse::Param(FCommandLine::Get(), TEXT("ChildlikeSmoke"));
    bEmulatorGaze = bIsEmulator && !bStartSimulatorHands && !bSmoke;
    if (bEmulatorGaze)
    {
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE EMULATOR MOUSE CONTROLS READY"));
    }
    if (!bIsEmulator && !bSmoke)
    {
        const FString Permission = TEXT("com.picovr.permission.EYE_TRACKING");
        if (!UAndroidPermissionFunctionLibrary::CheckPermission(Permission))
        {
            UAndroidPermissionFunctionLibrary::AcquirePermissions({Permission});
        }
    }
}
#endif

void AWorkshopPawn::SetXRMode(bool bEnabled)
{
    if (bControllingRace)
    {
        ToggleRaceShortcut();
    }
    if (UChildlikeToyScene* Toys = ToysFor(this))
    {
        ExitTableGame(*Toys);
    }
    bUsingXR = bEnabled;
    LastViewportPointer.Reset();
    ScreenPointerMovedAt = -1.0;
    bPointerAim = bScreenPointerActive = false;
    ViewRig->SetRelativeTransform(FTransform::Identity);
    Camera->bLockToHmd = bUsingXR;
    GazeDot->SetHiddenInGame(!bUsingXR);
    GazeDotOutline->SetHiddenInGame(!bUsingXR);
    if (bUsingXR)
    {
        UHeadMountedDisplayFunctionLibrary::SetTrackingOrigin(EHMDTrackingOrigin::LocalFloor);
        SetActorLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
        Camera->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
    }
    else
    {
        FadeRoomView(0.0f);
        RoomViewBounds = FBox(ForceInit);
        bWallFade = false;
        if (UChildlikeToyScene* Toys = ToysFor(this))
        {
            Toys->UpdateParkDisplay(false, 0);
            if (bJourneyActive)
            {
                LeaveJourney(*Toys);
            }
            ReleaseHeldToy(*Toys, false);
            if (BuilderPanel != EBuilderPanel::Closed)
            {
                ActivateBuilderAction(*Toys, EPlayAction::BuilderExit, INDEX_NONE);
            }
            if (bHoldingBridge)
            {
                FinishBridgePlacement(*Toys, INDEX_NONE);
            }
        }
        HidePlayCard();
        bEmulatorTableCar = bRightHandWasPinching = bLeftHandWasPinching = false;
#if PLATFORM_ANDROID
        StopEmulatorToyMotion();
#endif
        FocusedToy = INDEX_NONE;
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Hands); ++Index)
        {
            Hands[Index] = FHand{};
            Grips[Index] = FGripMotion{};
            if (HandModels[Index])
            {
                HandModels[Index]->SetHiddenInGame(true);
                HandModels[Index]->SetComponentTickEnabled(false);
            }
            if (ControllerHands[Index])
            {
                ControllerHands[Index]->SetHiddenInGame(true);
            }
        }
        SetActorLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
        Camera->SetRelativeLocationAndRotation(FVector(0, 0, 148), FRotator(-23, 0, 0));
    }
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE INPUT MODE: %s"), bUsingXR ? TEXT("OpenXR") : TEXT("Desktop"));
}

void AWorkshopPawn::SelectToy(int32 Index)
{
    if (bUsingXR)
    {
        return;
    }
    SelectedToy = Index;
    bActionHeld = false;
}

void AWorkshopPawn::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UpdateConfirmEffect();
    const bool bXREnabled = UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled();
    if (bUsingXR != bXREnabled)
    {
        SetXRMode(bXREnabled);
    }
    UChildlikeToyScene* Toys = ToysFor(this);
    if (!Toys)
    {
        return;
    }
    if (Toys->IsTableGameOpen())
    {
        const bool bBowling = Toys->IsBowlingOpen();
        const int32 Shots = bBowling ? Toys->GetBowlingRolls() : Toys->GetMarbleShots();
        if (LastTableGameShot != Shots)
        {
            LastTableGameShot = Shots;
            const int32 Score = bBowling ? Toys->GetBowlingLastHit() : Toys->GetMarbleResult();
            PlayFeedback(Score > 0 ? EFeedback::Progress : EFeedback::Miss,
                bBowling ? Toys->GetBowlingEntry() : Toys->GetMarbleBoardEntry());
        }
        if (!bUsingXR)
        {
            UpdatePlayCard(*Toys,DeltaSeconds);
            return;
        }
    }
    if (bControllingRace)
    {
        ApplyViewPitch();
        if (bUsingXR)
        {
            ReadHands();
            UpdateGripMotion(0, DeltaSeconds);
            UpdateGripMotion(1, DeltaSeconds);
        }
        UpdateRace(*Toys, DeltaSeconds);
        if (bUsingXR)
        {
            UpdatePlayCard(*Toys, DeltaSeconds);
            UpdateHandPickup(*Toys);
        }
        return;
    }
    if (bUsingXR)
    {
#if PLATFORM_ANDROID
        if (bStartSimulatorHands && Camera->GetComponentLocation().Z > 30)
        {
            StartSimulatorHands();
            bStartSimulatorHands = false;
        }
        const EHandAction Arrival = MoveSimulatorHands(DeltaSeconds);
#endif
        UpdateShowcaseFollow(*Toys, DeltaSeconds);
        UpdateRoomView(*Toys);
        ReadHands();
        UpdateGripMotion(0, DeltaSeconds);
        UpdateGripMotion(1, DeltaSeconds);
        UpdateHandPickup(*Toys);
        UpdateSpatialToys(*Toys, DeltaSeconds);
#if PLATFORM_ANDROID
        FinishSimulatorMotion(*Toys, Arrival);
#endif
        UpdateTrial(*Toys, DeltaSeconds);
        UpdateChain(*Toys, DeltaSeconds);
        UpdateShowcaseFeedback(*Toys);
        UpdateBuildTrial(*Toys);
    }
    else if (bDesktopYoYo)
    {
        const FVector Velocity = DesktopTugRemaining > 0 ? FVector(0, 0, 118) : FVector::ZeroVector;
        DesktopYoYoGrip.AddToTranslation(Velocity * FMath::Min(DeltaSeconds, DesktopTugRemaining));
        DesktopTugRemaining = FMath::Max(0.0f, DesktopTugRemaining - DeltaSeconds);
        Toys->MoveGrip(0, DesktopYoYoGrip, Velocity);
    }
}

void AWorkshopPawn::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindKey(EKeys::One, IE_Pressed, this, &AWorkshopPawn::SelectYoYo);
    Input->BindKey(EKeys::Two, IE_Pressed, this, &AWorkshopPawn::SelectTop);
    Input->BindKey(EKeys::Three, IE_Pressed, this, &AWorkshopPawn::SelectCar);
    Input->BindKey(EKeys::Four, IE_Pressed, this, &AWorkshopPawn::SelectCube);
    Input->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AWorkshopPawn::PressPrimaryInput);
    Input->BindKey(EKeys::SpaceBar, IE_Released, this, &AWorkshopPawn::ReleasePrimaryInput);
    Input->BindKey(EKeys::Q, IE_Pressed, this, &AWorkshopPawn::SecondaryAction);
    Input->BindKey(EKeys::R, IE_Pressed, this, &AWorkshopPawn::ResetToy);
    Input->BindKey(EKeys::Tab, IE_Pressed, this, &AWorkshopPawn::NextCubeFace);
    Input->BindKey(EKeys::E, IE_Pressed, this, &AWorkshopPawn::ConfirmOrGrab);
    Input->BindKey(EKeys::V, IE_Pressed, this, &AWorkshopPawn::ToggleRaceShortcut);
    Input->BindKey(EKeys::M, IE_Pressed, this, &AWorkshopPawn::ToggleMarbleShortcut);
    Input->BindKey(EKeys::B, IE_Pressed, this, &AWorkshopPawn::ToggleBowlingShortcut);
    Input->BindKey(EKeys::Escape, IE_Pressed, this, &AWorkshopPawn::ReturnToParkShortcut);

    Input->BindKey(EKeys::F, IE_Pressed, this, &AWorkshopPawn::Scramble);
    UEnhancedInputComponent* Enhanced = CastChecked<UEnhancedInputComponent>(Input);
    auto LoadAction = [](const TCHAR* Name)
    {
        return LoadObject<UInputAction>(nullptr, *FString::Printf(TEXT("/Game/Input/IA_%s.IA_%s"), Name, Name));
    };

    const UInputAction* Play = LoadAction(TEXT("PlayToy"));
    const UInputAction* LeftPinch = LoadAction(TEXT("LeftPinch"));
    Enhanced->BindAction(LoadAction(TEXT("GrabToy")), ETriggerEvent::Started, this, &AWorkshopPawn::ConfirmOrGrab);
    Enhanced->BindAction(Play, ETriggerEvent::Started, this, &AWorkshopPawn::PressPrimaryInput);
    Enhanced->BindAction(Play, ETriggerEvent::Triggered, this, &AWorkshopPawn::ReadRaceThrottle);
    Enhanced->BindAction(Play, ETriggerEvent::Completed, this, &AWorkshopPawn::ReleasePrimaryInput);
    Enhanced->BindAction(Play, ETriggerEvent::Canceled, this, &AWorkshopPawn::ReleasePrimaryInput);
    if (const UInputAction* RaceSteer = LoadAction(TEXT("RaceSteer")))
    {
        Enhanced->BindAction(RaceSteer, ETriggerEvent::Triggered, this, &AWorkshopPawn::ReadRaceStick);
        Enhanced->BindAction(RaceSteer, ETriggerEvent::Completed, this, &AWorkshopPawn::ReadRaceStick);
        Enhanced->BindAction(RaceSteer, ETriggerEvent::Canceled, this, &AWorkshopPawn::ReadRaceStick);
    }
    Enhanced->BindAction(LeftPinch, ETriggerEvent::Started, this, &AWorkshopPawn::PinchLeft);
    Enhanced->BindAction(LeftPinch, ETriggerEvent::Completed, this, &AWorkshopPawn::ReleaseLeftPinch);
    Enhanced->BindAction(LeftPinch, ETriggerEvent::Canceled, this, &AWorkshopPawn::ReleaseLeftPinch);
    Enhanced->BindAction(LoadAction(TEXT("ResetToy")), ETriggerEvent::Started, this, &AWorkshopPawn::ResetToy);
#if PLATFORM_ANDROID
    if (const UInputAction* HandConfirm = LoadAction(TEXT("HandConfirmToy")))
    {
        Enhanced->BindAction(HandConfirm, ETriggerEvent::Started, this, &AWorkshopPawn::ClickInEmulator);
    }
    Input->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AWorkshopPawn::ClickEmulatorMouse);
    Input->BindTouch(IE_Pressed, this, &AWorkshopPawn::ClickEmulatorTouch);
    Input->BindKey(EKeys::Gamepad_FaceButton_Bottom, IE_Pressed, this, &AWorkshopPawn::ClickInEmulator);
#else
    Input->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AWorkshopPawn::ClickTableGameMouse);
#endif
}

void AWorkshopPawn::PressPrimaryInput()
{
    if (bUsingXR && bEmulatorGaze)
    {
        ClickInEmulator();
    }
    else if (bControllingRace)
    {
        bRaceTriggerHeld = true;
        RaceTrigger = 1.0f;
    }
    else
    {
        PressAction();
    }
}

void AWorkshopPawn::ReleasePrimaryInput()
{
    if (bControllingRace)
    {
        bRaceTriggerHeld = false;
        RaceTrigger = 0.0f;
    }
    else if (!bUsingXR || !bEmulatorGaze)
    {
        ReleaseAction();
    }
}

void AWorkshopPawn::PressAction()
{
    bActionHeld = true;
    if (bUsingXR && HeldToy == 0)
    {
        if (UChildlikeToyScene* Toys = ToysFor(this))
        {
            Toys->CatchYoYoSpool();
        }
    }
}

void AWorkshopPawn::GrabOrReleaseToy()
{
    UChildlikeToyScene* Toys = ToysFor(this);
    if (!bUsingXR || !Toys)
    {
        return;
    }
    if (HeldToy != INDEX_NONE)
    {
        ReleaseHeldToy(*Toys, Grips[1].Source != EGripSource::None);
    }
    else if (FocusedToy != INDEX_NONE)
    {
        GrabToy(*Toys, FocusedToy);
    }
}

void AWorkshopPawn::ConfirmOrGrab()
{
    if (bEmulatorGaze)
    {
        ClickInEmulator();
        return;
    }
    UChildlikeToyScene* Toys = ToysFor(this);
    if (!bUsingXR || !Toys)
    {
        return;
    }
    UpdatePlayCard(*Toys, 0.0f);
    if (ConfirmPlayCard(*Toys))
    {
        return;
    }
    if (BuilderPanel == EBuilderPanel::Showcase && !bShowcaseRooms && !bShowcaseCameraMenu
        && Toys->GetShowcaseStage() == EShowcaseStage::Ready)
    {
        ActivateBuilderAction(*Toys, EPlayAction::ShowcaseLaunch, INDEX_NONE);
        return;
    }
    if (BuilderPanel != EBuilderPanel::Closed)
    {
        return;
    }
    if (ChainStage != EChainStage::Closed)
    {
        UseChainGrip(*Toys, true, true, false);
    }
    else
    {
        GrabOrReleaseToy();
    }
}

void AWorkshopPawn::ClickInEmulator()
{
    if (bEmulatorGaze && bUsingXR)
    {
        if (UChildlikeToyScene* Toys = ToysFor(this))
        {
            UpdatePlayCard(*Toys, 0.0f);
            ConfirmPlayCard(*Toys);
        }
    }
}

void AWorkshopPawn::ClickEmulatorMouse()
{
    if (bEmulatorGaze)
    {
        if (const APlayerController* Player = Cast<APlayerController>(GetController()))
        {
            float X, Y;
            if (Player->GetMousePosition(X, Y))
            {
                RecordScreenPointer(FVector2D(X, Y));
                LastViewportPointer = EmulatorPointer;
            }
        }
        ClickInEmulator();
    }
}

void AWorkshopPawn::ClickEmulatorTouch(ETouchIndex::Type Finger, FVector Location)
{
    if (bEmulatorGaze && Finger == ETouchIndex::Touch1)
    {
        RecordScreenPointer(FVector2D(Location));
        ClickInEmulator();
    }
}

void AWorkshopPawn::RecordScreenPointer(FVector2D Position)
{
    EmulatorPointer = Position;
    ScreenPointerMovedAt = GetWorld()->GetTimeSeconds();
}

void AWorkshopPawn::GrabToy(UChildlikeToyScene& Toys, int32 Toy, bool bUsingHand)
{
    if (HeldToy != INDEX_NONE || Toy == INDEX_NONE || Grips[1].Source == EGripSource::None)
    {
        return;
    }
    SelectedToy = HeldToy = Toy;
    bHeldByHand = bUsingHand;
    if (Toy == 3)
    {
        CubeFace = Trials.Phase == FWorkshopTrials::EPhase::Playing ? FWorkshopTrials::CubeSecondFace : 4;
        LastHeardCubeMove = Toys.GetCubeMoves();
    }
    Toys.Grab(Toy, Toy == 0 ? YoYoGrip() : Grips[1].Pose);
    PlayFeedback(EFeedback::Touch, Toys.GetToyCenter(Toy));
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE PICKUP %s"), ToyName(Toy));
}

void AWorkshopPawn::UpdateHandPickup(UChildlikeToyScene& Toys)
{
    if (bEmulatorGaze)
    {
        const bool bPinching = Hands[1].bPinching || Hands[0].bPinching;
        if (bPinching && !bRightHandWasPinching && !bScreenPointerActive)
        {
            ClickInEmulator();
        }
        bRightHandWasPinching = bPinching;
        return;
    }
    const bool bLeftPinch = Hands[0].bTracked && Hands[0].bPinching;
    const bool bLeftPressed = bLeftPinch && !bLeftHandWasPinching;
    bLeftHandWasPinching = bLeftPinch;
    const bool bRightPinch = Hands[1].bTracked && Hands[1].bPinching;
    const bool bRightPressed = bRightPinch && !bRightHandWasPinching;
    if (bControllingRace || Toys.IsTableGameOpen())
    {
        if (bLeftPressed || bRightPressed)
        {
            if (Toys.IsTableGameOpen())
            {
                UpdatePlayCard(Toys,0.0f);
            }
            ConfirmPlayCard(Toys);
        }
        bRightHandWasPinching = bRightPinch;
        return;
    }
    // The left hand can confirm interface controls while the right hand remains free for physical toys.
    if (bLeftPressed && !bRightPressed && HeldToy == INDEX_NONE && !bHoldingBridge)
    {
        UpdatePlayCard(Toys, 0.0f);
        if (bOverCardControl || BuilderPanel != EBuilderPanel::Closed || AimedAction == EPlayAction::CollectParkStar
            || AimedAction == EPlayAction::StartMarbles || AimedAction == EPlayAction::StartBowling || AimedAction == EPlayAction::StartTopChallenge)
        {
            ConfirmPlayCard(Toys);
        }
    }
    if (!Hands[1].bTracked)
    {
        bRightHandWasPinching = false;
        return;
    }
    const bool bPinching = Hands[1].bPinching;
    const bool bPressed = bPinching && !bRightHandWasPinching;
    if (bPressed)
    {
        UpdatePlayCard(Toys, 0.0f);
    }
    if (BuilderPanel != EBuilderPanel::Closed || bJourneySummary)
    {
        if (bPressed)
        {
            ConfirmPlayCard(Toys);
        }
        bRightHandWasPinching = bPinching;
        return;
    }
    if (ChainStage != EChainStage::Closed)
    {
        if (!UseChainGrip(Toys, bPressed, !bPinching && bRightHandWasPinching, true) && bPressed)
        {
            ConfirmPlayCard(Toys);
        }
        bRightHandWasPinching = bPinching;
        return;
    }
    if (bPressed)
    {
        const int32 Touched = FindTouchedToy(Toys);
        if (bOverCardControl || AimedAction == EPlayAction::CollectParkStar
            || AimedAction == EPlayAction::StartMarbles || AimedAction == EPlayAction::StartBowling || AimedAction == EPlayAction::StartTopChallenge)
        {
            ConfirmPlayCard(Toys);
        }
        else if (HeldToy == INDEX_NONE && Touched != INDEX_NONE)
        {
            GrabToy(Toys, Touched, true);
        }
        else if (HeldToy == 0 && bHeldByHand && AimedAction == EPlayAction::None && Toys.CatchYoYoSpool())
        {
            // The closing hand also serves as the catch at the end of a return.
        }
        else if (!ConfirmPlayCard(Toys) && HeldToy == INDEX_NONE && FocusedToy != INDEX_NONE)
        {
            GrabToy(Toys, FocusedToy, true);
        }
    }
    else if (!bPinching && bRightHandWasPinching && bHeldByHand)
    {
        if (HeldToy == 0)
        {
            const FGripMotion& Right = Grips[1];
            if (Right.bContinuous && (Right.LinearVelocity.Z < -55.0 || Right.AngularVelocity.SizeSquared() > FMath::Square(12.0)))
            {
                Toys.ReleaseYoYoSpool(Right.LinearVelocity, Right.AngularVelocity);
            }
        }
        else
        {
            ReleaseHeldToy(Toys, Grips[1].bContinuous);
        }
    }
    bRightHandWasPinching = bPinching;
}

int32 AWorkshopPawn::FindTouchedToy(const UChildlikeToyScene& Toys) const
{
    int32 Result = INDEX_NONE;
    double Closest = 1.0;
    constexpr double TouchRadii[] = {6.5, 7.0, 10.0, 6.0};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(TouchRadii); ++Index)
    {
        if (Trials.Phase == FWorkshopTrials::EPhase::Playing && Index != Trials.GetToy())
        {
            continue;
        }
        const double Distance = FVector::DistSquared(Hands[1].Pinch, Toys.GetToyCenter(Index)) / FMath::Square(TouchRadii[Index]);
        if (Distance < Closest)
        {
            Result = Index;
            Closest = Distance;
        }
    }
    return Result;
}

void AWorkshopPawn::ReleaseHeldToy(UChildlikeToyScene& Toys, bool bUseMomentum)
{
    if (HeldToy == INDEX_NONE)
    {
        return;
    }
    const FGripMotion& Grip = Grips[1];
    FVector Angular = Grip.AngularVelocity;
    if (HeldToy == 1)
    {
        Angular += Toys.GetTopAxis() * TopFingerSpin;
    }
    Toys.LetGo(HeldToy, Grip.Pose, bUseMomentum ? Grip.LinearVelocity : FVector::ZeroVector,
        bUseMomentum ? Angular.GetClampedToMaxSize(155.0) : FVector::ZeroVector);
#if PLATFORM_ANDROID
    StopEmulatorToyMotion();
#endif
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE RELEASE %s"), ToyNames[HeldToy]);
    HeldToy = INDEX_NONE;
    YoYoPracticePage = INDEX_NONE;
    bHeldByHand = false;
    bActionHeld = bDraggingCube = bSweepingCube = bTopFingerGrip = bHoldingYoYoSpool = false;
    TopFingerRoll = TopFingerSpin = 0.0;
}

void AWorkshopPawn::ReleaseAction()
{
    if (!bActionHeld)
    {
        return;
    }
    bActionHeld = false;
    UChildlikeToyScene* Toys = ToysFor(this);
    if (!Toys)
    {
        return;
    }
    if (bUsingXR)
    {
        if (HeldToy == 0 && Grips[1].Source != EGripSource::None)
        {
            Toys->ReleaseYoYoSpool(Grips[1].LinearVelocity, Grips[1].AngularVelocity);
        }
        else if (HeldToy == 1)
        {
            ReleaseHeldToy(*Toys, Grips[1].Source != EGripSource::None);
        }
        return;
    }

    switch (SelectedToy)
    {
    case 0:
        if (!bDesktopYoYo)
        {
            DesktopYoYoGrip = FTransform(FQuat::Identity, FVector(74, -31, 140));
            Toys->Grab(0, DesktopYoYoGrip);
            bDesktopYoYo = true;
        }
        if (Toys->IsYoYoSleeping())
        {
            DesktopTugRemaining = 0.14f;
        }
        else
        {
            Toys->ReleaseYoYoSpool(FVector(8, 10, -245));
        }
        break;
    case 1:
        {
            const FVector Center = Toys->GetToyCenter(1);
            const FTransform Grip(FQuat::Identity, FVector(Center.X, Center.Y, 89.5));
            Toys->Grab(1, Grip);
            Toys->LetGo(1, Grip, FVector::ZeroVector, FVector(0, 0, 70));
            break;
        }
    case 2:
        {
            const FVector Center = Toys->GetCarLocation();
            Toys->PushCar(Center - FVector(22, 2, 0), Center - FVector(5, 2, 0), FVector(180, 0, 0));
            break;
        }
    case 3: Toys->TurnCube(CubeFace, 1); break;
    default: break;
    }
}

void AWorkshopPawn::SecondaryAction()
{
    if (bUsingXR)
    {
        return;
    }
    if (UChildlikeToyScene* Toys = ToysFor(this); Toys && SelectedToy == 3)
    {
        Toys->TurnCube(CubeFace, -1);
    }
}

void AWorkshopPawn::ResetToy()
{
    if (UChildlikeToyScene* Toys = ToysFor(this))
    {
        if (Toys->IsTableGameOpen())
        {
            ActivatePlayAction(*Toys,Toys->IsBowlingOpen() ? EPlayAction::BowlingReplay : EPlayAction::MarbleReplay,INDEX_NONE);
            return;
        }
        if (bControllingRace)
        {
            ActivateRaceAction(*Toys, EPlayAction::RaceReset, INDEX_NONE);
            return;
        }
        if (bShowcaseCameraMenu)
        {
            bShowcaseCameraMenu = false;
            return;
        }
        if (IsFollowingShowcase())
        {
            SetShowcaseCamera(*Toys, EShowcaseCamera::Fixed);
            return;
        }
        if (bShowcaseRooms)
        {
            bShowcaseRooms = false;
            return;
        }
        if (BuilderPanel == EBuilderPanel::Rooms)
        {
            BuilderPanel = BuildPreviousPanel;
            return;
        }
        if (BuilderPanel == EBuilderPanel::ShowcasePicker)
        {
            ActivateBuilderAction(*Toys, EPlayAction::BuilderExit, INDEX_NONE);
            return;
        }
        if (BuilderPanel == EBuilderPanel::TestResults)
        {
            ActivateBuilderAction(*Toys, EPlayAction::BuilderTest, INDEX_NONE);
            return;
        }
        if (BuilderPanel != EBuilderPanel::Closed)
        {
            const EPlayAction Action = BuilderPanel == EBuilderPanel::Showcase ? EPlayAction::ShowcaseReset
                : BuilderPanel == EBuilderPanel::Testing ? EPlayAction::BuilderReset : EPlayAction::BuilderUndo;
            ActivateBuilderAction(*Toys, Action, INDEX_NONE);
            return;
        }
        if (ChainStage != EChainStage::Closed)
        {
            ResetChain(*Toys);
            return;
        }
        if (Trials.Phase == FWorkshopTrials::EPhase::Playing
            || (Trials.Phase == FWorkshopTrials::EPhase::Cleared && !bJourneyActive))
        {
            MoveTrial(*Toys, true);
            return;
        }
        if (bJourneySummary || Trials.Phase == FWorkshopTrials::EPhase::Cleared || Trials.Phase == FWorkshopTrials::EPhase::Results)
        {
            return;
        }
        ReleaseHeldToy(*Toys, false);
        Toys->Reset(SelectedToy);
        bEmulatorTableCar = false;
#if PLATFORM_ANDROID
        StopEmulatorToyMotion();
#endif
        bActionHeld = false;
        if (SelectedToy == 0)
        {
            bDesktopYoYo = false;
            DesktopTugRemaining = 0;
        }
    }
}

void AWorkshopPawn::Scramble()
{
    if (UChildlikeToyScene* Toys = ToysFor(this); !bUsingXR && Toys && SelectedToy == 3)
    {
        Toys->ScrambleCube();
    }
}

void AWorkshopPawn::NextCubeFace()
{
    if (!bUsingXR)
    {
        CubeFace = (CubeFace + 1) % 6;
    }
}

void AWorkshopPawn::PinchLeft() { bLeftPinching = true; }
void AWorkshopPawn::ReleaseLeftPinch() { bLeftPinching = false; }

void AWorkshopHUD::BeginPlay()
{
    Super::BeginPlay();
    ChineseFont = LoadObject<UFont>(nullptr, TEXT("/Game/Fonts/WorkshopChinese.WorkshopChinese"));
}

void AWorkshopPawn::ToggleRaceShortcut()
{
    if (UChildlikeToyScene* Toys = ToysFor(this))
    {
        if (bControllingRace)
        {
            ExitRace(*Toys);
        }
        else
        {
            EnterRace(*Toys);
        }
    }
}

void AWorkshopPawn::ReturnToParkShortcut()
{
    if (UChildlikeToyScene* Toys = ToysFor(this))
    {
        if (bUsingXR || bControllingRace || Toys->IsTableGameOpen())
        {
            ReturnToPark(*Toys);
        }
    }
}

void AWorkshopPawn::EnterTableGame(UChildlikeToyScene& Toys, bool bBowling)
{
    if (Toys.IsTableGameOpen() || bControllingRace || bJourneyActive || bDesktopYoYo || BuilderPanel != EBuilderPanel::Closed
        || ChainStage != EChainStage::Closed || Trials.Phase != FWorkshopTrials::EPhase::Free || HeldToy != INDEX_NONE)
    {
        return;
    }
    TableGameReturnView = GetActorTransform();
    TableGameReturnCamera = Camera->GetRelativeRotation();
    const FVector Eye = bBowling ? FVector(211,48,140) : FVector(214,-39,145);
    const FVector Focus = bBowling ? Toys.GetBowlingEntry()+FVector(44,0,0) : Toys.GetMarbleBoardEntry()+FVector(33,0,0);
    const FRotator Look = (Focus-Eye).Rotation();
    if (bUsingXR)
    {
        const double Turn = FMath::FindDeltaAngleDegrees(Camera->GetComponentRotation().Yaw,Look.Yaw);
        SetActorRotation(FRotator(0,GetActorRotation().Yaw+Turn,0));
        ViewPitch = Look.Pitch-Camera->GetRelativeRotation().Pitch;
        ApplyViewPitch();
    }
    else
    {
        Camera->SetWorldRotation(Look);
        if (auto* Player = Cast<APlayerController>(GetController()))
        {
            Player->bShowMouseCursor = true;
        }
    }
    AddActorWorldOffset(Eye-Camera->GetComponentLocation());
    LastTableGameShot = 0;
    if (bBowling)
    {
        Toys.OpenBowling();
    }
    else
    {
        Toys.OpenMarbles();
    }
    HidePlayCard();
    PlayCardReadyAt = GetWorld()->GetTimeSeconds()+.45;
    UE_LOG(LogTemp,Display,TEXT("CHILDLIKE %s ENTERED"),bBowling ? TEXT("BOWLING") : TEXT("MARBLES"));
}

void AWorkshopPawn::ExitTableGame(UChildlikeToyScene& Toys)
{
    if (!Toys.IsTableGameOpen())
    {
        return;
    }
    Toys.CloseMarbles();
    Toys.CloseBowling();
    SetActorTransform(TableGameReturnView);
    ViewPitch = 0.0;
    ViewRig->SetRelativeTransform(FTransform::Identity);
    if (!bUsingXR)
    {
        Camera->SetRelativeRotation(TableGameReturnCamera);
        if (auto* Player = Cast<APlayerController>(GetController()))
        {
            Player->bShowMouseCursor = false;
        }
    }
    HidePlayCard();
}

void AWorkshopPawn::ToggleMarbleShortcut()
{
    if (UChildlikeToyScene* Toys = ToysFor(this))
    {
        if (Toys->IsTableGameOpen())
        {
            ExitTableGame(*Toys);
        }
        else
        {
            EnterTableGame(*Toys);
        }
    }
}

void AWorkshopPawn::ToggleBowlingShortcut()
{
    if (UChildlikeToyScene* Toys = ToysFor(this); !bUsingXR && Toys)
    {
        if (Toys->IsBowlingOpen())
        {
            ExitTableGame(*Toys);
        }
        else if (!Toys->IsTableGameOpen())
        {
            EnterTableGame(*Toys,true);
        }
    }
}

void AWorkshopPawn::ClickTableGameMouse()
{
    if (UChildlikeToyScene* Toys = ToysFor(this); !bUsingXR && Toys && Toys->IsTableGameOpen())
    {
        UpdatePlayCard(*Toys,0.0f);
        ConfirmPlayCard(*Toys);
    }
}

void AWorkshopHUD::DrawHUD()
{
    Super::DrawHUD();
    const APlayerController* Controller = GetOwningPlayerController();
    const AWorkshopPawn* Pawn = Controller ? Cast<AWorkshopPawn>(Controller->GetPawn()) : nullptr;
    const UChildlikeToyScene* Toys = ToysFor(this);
    if (!Pawn || !Toys || Pawn->IsUsingXR())
    {
        return;
    }

    const int32 Selected = Pawn->GetSelectedToy();
    const float Scale = FMath::Clamp(Canvas->SizeX / 1400.0f, 0.68f, 1.26f);
    const float Left = 26.0f * Scale;
    const float Top = 20.0f * Scale;
    const FLinearColor Cream(FColor(255, 230, 189));
    const FLinearColor Muted(FColor(198, 206, 184));
    const FLinearColor Copper(FColor(231, 171, 110));
    const FLinearColor Dark(0.015f, 0.026f, 0.029f, 0.88f);
    UFont* Font = ChineseFont ? ChineseFont.Get() : GEngine->GetMediumFont();
    const float TextScale = ChineseFont ? Scale * 0.34f : Scale;
    if (Toys->IsRaceOpen())
    {
        if (!Toys->IsRaceFinished() && Toys->GetRaceSeconds() > 0)
        {
            DrawRect(Dark, Left, Top, 350*Scale, 29*Scale);
            DrawText(Pawn->RaceTimeCaption(*Toys),Cream,Left+12*Scale,Top+5*Scale,Font,TextScale);
            return;
        }
        DrawRect(Dark, Left, Top, 554 * Scale, 72 * Scale);
        DrawText(Toys->IsRaceFinished() ? TEXT("遥控赛车 · 计时完成") : TEXT("遥控赛车"),
            Cream, Left + 12 * Scale, Top + 5 * Scale, Font, TextScale);
        DrawText(Pawn->RaceTimeCaption(*Toys),
            Copper, Left + 12 * Scale, Top + 25 * Scale, Font, TextScale);
        DrawText(TEXT("W/S 油门或倒车   A/D 转向   R 重摆   V 返回"),
            Muted, Left + 12 * Scale, Top + 46 * Scale, Font, TextScale * 0.88f);
        return;
    }
    const float Tabs[] = {116, 173, 126, 126};
    float TabX = Left;
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const float Width = Tabs[Index] * Scale;
        DrawRect(Index == Selected ? FLinearColor(0.14f, 0.095f, 0.055f, 0.96f) : Dark, TabX, Top, Width - 2, 34 * Scale);
        if (Index == Selected)
        {
            DrawRect(Copper, TabX, Top + 32 * Scale, Width - 2, 2 * Scale);
        }
        DrawText(FString::Printf(TEXT("%d   %s"), Index + 1, Toys->ToyDisplayName(Index)),
            Index == Selected ? Cream : Muted, TabX + 10 * Scale, Top + 7 * Scale, Font, TextScale);
        TabX += Width;
    }

    FString Metrics;
    const TCHAR* Controls[] = {
        TEXT("空格  甩出或收球    R  重摆"),
        TEXT("空格  捻柄旋转    R  重摆"),
        TEXT("空格  推车    V  遥控赛道    R  重摆"),
        TEXT("Tab  换面    空格或 Q  转动    F  打乱    R  重摆")
    };
    switch (Selected)
    {
    case 0: Metrics = FString::Printf(TEXT("绳长 %.0f 厘米"), Toys->GetYoYoExtension()); break;
    case 1: Metrics = FString::Printf(TEXT("%.0f 转每分钟"), Toys->GetTopRPM()); break;
    case 2: Metrics = FString::Printf(TEXT("%.2f 米每秒"), Toys->GetCarSpeed() / 100.0f); break;
    case 3:
        Metrics = FString::Printf(TEXT("%s   %d 步%s"), Toys->FaceDisplayName(Pawn->GetCubeFace()),
            Toys->GetCubeMoves(), Toys->IsCubeSolved() ? TEXT("   已复原") : TEXT(""));
        break;
    default: break;
    }

    const float Bottom = Canvas->SizeY - 66 * Scale;
    DrawRect(Dark, Left, Bottom, 550 * Scale, 46 * Scale);
    DrawText(Controls[Selected], Cream, Left + 10 * Scale, Bottom + 5 * Scale, Font, TextScale);
    DrawText(Metrics, Copper, Left + 10 * Scale, Bottom + 25 * Scale, Font, TextScale * 0.86f);
}

AWorkshopGameMode::AWorkshopGameMode()
{
    DefaultPawnClass = AWorkshopPawn::StaticClass();
    HUDClass = AWorkshopHUD::StaticClass();
    Toys = CreateDefaultSubobject<UChildlikeToyScene>(TEXT("Toys"));
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
}

void AWorkshopGameMode::BeginPlay()
{
    Super::BeginPlay();
    // The workshop meshes belong to the game mode, which starts hidden.
    SetActorHiddenInGame(false);
    bool bShowPicoRoom = false;
#if PLATFORM_ANDROID
    constexpr auto AlphaBlend = EOpenXREnvironmentBlendMode::AlphaBlend;
    const auto BlendModes = UOpenXRBlueprintFunctionLibrary::GetSupportedEnvironmentBlendModes();
    constexpr auto Opaque = EOpenXREnvironmentBlendMode::Opaque;
    if (BlendModes.Contains(Opaque))
    {
        UOpenXRBlueprintFunctionLibrary::SetEnvironmentBlendMode(Opaque);
    }
    else if (BlendModes.Contains(AlphaBlend))
    {
        UOpenXRBlueprintFunctionLibrary::SetEnvironmentBlendMode(AlphaBlend);
    }
    bShowPicoRoom = UOpenXRBlueprintFunctionLibrary::GetEnvironmentBlendMode() == AlphaBlend;
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE BACKGROUND: %s"),
        bShowPicoRoom ? TEXT("PICO passthrough") : TEXT("Opaque"));
#endif
    Toys->Build(false, bShowPicoRoom);
#if WITH_EDITOR
    FParse::Value(FCommandLine::Get(), TEXT("ChildlikeCapture="), CaptureDirectory);
#endif
#if !UE_BUILD_SHIPPING
    bRunSmoke = FParse::Param(FCommandLine::Get(), TEXT("ChildlikeSmoke"));
#if WITH_EDITOR
    if (FParse::Param(FCommandLine::Get(), TEXT("ChildlikeSmokeMelody")))
    {
        SmokePhase = 100;
        bRunSmoke = true;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("ChildlikeSmokeMarbles")))
    {
        SmokePhase = 110;
        bRunSmoke = true;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("ChildlikeSmokeTopTarget")))
    {
        SmokePhase = 120;
        bRunSmoke = true;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("ChildlikeSmokeCubeGuide")))
    {
        SmokePhase = 130;
        bRunSmoke = true;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("ChildlikeSmokeBowling")))
    {
        SmokePhase = 150;
        bRunSmoke = true;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("ChildlikeSmokeRacePractice")))
    {
        SmokePhase = 140;
        bRunSmoke = true;
    }
#endif
    if (FParse::Param(FCommandLine::Get(), TEXT("ChildlikeSmokeRace")))
    {
        Toys->OpenRace();
        SmokePhase = 19;
        bRunSmoke = true;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("ChildlikeSmokeTricks")))
    {
        SmokePhase = 20;
        bRunSmoke = true;
    }
#if WITH_EDITOR
    if (FParse::Param(FCommandLine::Get(), TEXT("ChildlikeSmokePlaybackMenu")))
    {
        SmokePhase = 22;
        bRunSmoke = true;
    }
#endif
#endif
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE WORKSHOP READY"));
}

void AWorkshopGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
#if WITH_EDITOR
    if (!CaptureDirectory.IsEmpty())
    {
        UpdateCapture(DeltaSeconds);
        return;
    }
#endif
    if (!bRunSmoke)
    {
        return;
    }

    auto Require = [this](bool Condition, const TCHAR* Failure)
    {
        if (!Condition)
        {
            bRunSmoke = false;
            UE_LOG(LogTemp, Error, TEXT("CHILDLIKE SMOKE FAILED: %s"), Failure);
            FPlatformMisc::RequestExitWithStatus(false, 1);
        }
        return Condition;
    };
    auto Advance = [this]()
    {
        ++SmokePhase;
        SmokeTime = 0;
    };
    auto PinchCube = [this, &Require](float Angle)
    {
        const FTransform Cube = Toys->GetCubePose();
        if (!Require(Toys->BeginCubeDrag(Cube.TransformPosition({4, 0, 7.17})), TEXT("a fingertip can pinch a face edge")))
        {
            return false;
        }
        Toys->MoveCubeDrag(Cube.TransformPosition({4 * FMath::Cos(Angle), 4 * FMath::Sin(Angle), 7.17}));
        Toys->ReleaseCubeDrag(true);
        return true;
    };

    const FTransform TopGrip(FQuat::Identity, FVector(138, -17, 88.6));
    SmokeTime += DeltaSeconds;
    switch (SmokePhase)
    {
#if WITH_EDITOR
    case 150:
        {
            const APlayerController* Player = GetWorld()->GetFirstPlayerController();
            AWorkshopPawn* Pawn = Player ? Player->GetPawn<AWorkshopPawn>() : nullptr;
            if (!Require(Pawn != nullptr,TEXT("bowling has a player pawn")))
            {
                return;
            }
            const auto AimAt = [&](const FVector& Point)
            {
                Pawn->Camera->SetWorldRotation((Point-Pawn->Camera->GetComponentLocation()).Rotation());
                TGuardValue<bool> UseTrackedAim(Pawn->bUsingXR,true);
                Pawn->UpdatePlayCard(*Toys,0.0f);
                Pawn->LastConfirmTime = GetWorld()->GetTimeSeconds()-1.0;
            };
            using EAction = AWorkshopPawn::EPlayAction;
            if (!Toys->IsBowlingOpen())
            {
                Pawn->HomeMenuUntil = 0.0;
                AimAt(Toys->GetBowlingEntry());
                if (!Require(Pawn->AimedAction == EAction::StartBowling && Pawn->ConfirmPlayCard(*Toys)
                    && Toys->IsBowlingOpen(),TEXT("the bowling lane can be entered from the home gaze ray")))
                {
                    return;
                }
            }
            if (Toys->IsBowlingFinished())
            {
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE BOWLING RESULT %d pins in %d rolls"),
                    Toys->GetBowlingScore(),Toys->GetBowlingRolls());
                if (!Require(Toys->GetBowlingScore() >= 6 && Toys->GetBowlingScore() <= 18
                    && Toys->GetBowlingRolls() >= 3 && Toys->GetBowlingRolls() <= 6
                    && !Toys->RollBowlingBall(2),TEXT("three racks count physical pins once and close at the result")))
                {
                    return;
                }
                Pawn->ActivatePlayAction(*Toys,EAction::BowlingReplay,INDEX_NONE);
                if (!Require(Toys->GetBowlingScore() == 0 && Toys->GetBowlingRack() == 0 && Toys->RollBowlingBall(0),
                    TEXT("bowling restarts with a full rack")))
                {
                    return;
                }
                Pawn->ActivatePlayAction(*Toys,EAction::LeaveMarbles,INDEX_NONE);
                if (!Require(!Toys->IsTableGameOpen() && !Toys->IsBowlingRolling(),TEXT("bowling exits during a live roll")))
                {
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE BOWLING SMOKE PASSED"));
                FPlatformMisc::RequestExitWithStatus(false,0);
                bRunSmoke = false;
                break;
            }
            if (!Toys->IsBowlingRolling())
            {
                constexpr int32 Lanes[] = {2,0,4,1,3,2};
                const int32 Lane = Lanes[Toys->GetBowlingRolls()];
                AimAt(Toys->GetBowlingLaunchPoint(Lane));
                if (!Require(Pawn->AimedAction == EAction::BowlingRoll && Pawn->AimedActionToy == Lane
                    && Pawn->ConfirmPlayCard(*Toys) && !Toys->RollBowlingBall(Lane),
                    TEXT("gaze rolls only from the selected mark and rejects duplicate input")))
                {
                    return;
                }
            }
            Require(SmokeTime < 35.0f,TEXT("all three bowling racks reach a result"));
            break;
        }
    case 140:
        Toys->OpenRace();
        Toys->SetRacePractice(true);
        if (Require(Toys->GetRaceTargetLaps() == 1 && !Toys->IsRaceFinished(),TEXT("single-lap practice starts ready")))
        {
            Advance();
        }
        break;
    case 141:
        Toys->DriveRace(DeltaSeconds,1.0,0.0,false,true);
        if (SmokeTime >= 8.0f)
        {
            const double Before = Toys->GetRaceSeconds();
            if (!Require(Before > 6.0 && Toys->RecoverRace() && Toys->GetRaceRecoveries() == 1
                && FMath::IsNearlyEqual(Toys->GetRaceSeconds(),Before+Toys->RaceRecoveryPenalty,.001),
                TEXT("recovery keeps the running clock and adds the time penalty")))
            {
                return;
            }
            Advance();
        }
        break;
    case 142:
        Toys->DriveRace(DeltaSeconds,1.0,0.0,false,true);
        if (Toys->IsRaceFinished())
        {
            if (!Require(Toys->GetRaceLaps() == 1 && Toys->GetRaceRecoveries() == 1 && !Toys->RecoverRace(),
                TEXT("practice finishes after one lap and recovery cannot change the result")))
            {
                return;
            }
            Toys->SetRacePractice(false);
            if (!Require(Toys->GetRaceTargetLaps() == Toys->RaceLapGoal && Toys->GetRaceSeconds() == 0.0
                && Toys->GetRaceRecoveries() == 0,TEXT("timed mode resets the practice state")))
            {
                return;
            }
            Toys->CloseRace();
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE RACE PRACTICE SMOKE PASSED"));
            bRunSmoke = false;
            FPlatformMisc::RequestExitWithStatus(false,0);
        }
        else
        {
            Require(SmokeTime < 60.0f,TEXT("a recovered car can cross the remaining gates"));
        }
        break;
    case 130:
        Toys->StartCubePractice(3);
        Advance();
        break;
    case 131:
        if (!Toys->IsCubeTurning())
        {
            if (!Require(Toys->GetCubePracticeHint() == FIntPoint(4,1) && Toys->GetCubeMoves() == 0,
                TEXT("the three-step practice starts with a usable inverse hint")))
            {
                return;
            }
            Toys->TurnCube(1,-1);
            Advance();
        }
        break;
    case 132:
        if (!Toys->IsCubeTurning())
        {
            if (!Require(Toys->GetCubePracticeHint() == FIntPoint(1,1) && Toys->GetCubePracticeRemaining() == 4,
                TEXT("an unexpected move stays playable and the next hint reverses it")))
            {
                return;
            }
            Toys->UndoCubeTurn();
            Advance();
        }
        break;
    case 133:
        if (!Toys->IsCubeTurning())
        {
            if (!Require(Toys->GetCubePracticeHint() == FIntPoint(4,1) && Toys->GetCubePracticeRemaining() == 3,
                TEXT("undo restores the previous lesson step")))
            {
                return;
            }
            Advance();
        }
        break;
    case 134:
    case 135:
        if (!Toys->IsCubeTurning())
        {
            if (Toys->IsCubePracticeComplete())
            {
                if (!Require(Toys->IsCubeSolved() && Toys->GetCubeMoves() == (SmokePhase == 134 ? 3 : 5),
                    TEXT("following the lesson solves all six faces in the advertised moves")))
                {
                    return;
                }
                if (SmokePhase == 134)
                {
                    Toys->StartCubePractice(5);
                    Advance();
                    break;
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE CUBE GUIDE SMOKE PASSED"));
                bRunSmoke = false;
                FPlatformMisc::RequestExitWithStatus(false,0);
                return;
            }
            const FIntPoint Hint = Toys->GetCubePracticeHint();
            if (!Require(Hint.X != INDEX_NONE && SmokeTime < 5.0f,TEXT("the next cue appears as each layer settles")))
            {
                return;
            }
            Toys->TurnCube(Hint.X,Hint.Y);
        }
        break;
    case 120:
    case 121:
    case 122:
    case 123:
    case 124:
        {
            const APlayerController* Player = GetWorld()->GetFirstPlayerController();
            AWorkshopPawn* Pawn = Player ? Player->GetPawn<AWorkshopPawn>() : nullptr;
            if (!Require(Pawn != nullptr,TEXT("the top challenge has a player pawn")))
            {
                return;
            }
            const FVector Center = Toys->GetTopTargetCenter();
            const auto ReleaseAt = [&](double Lateral)
            {
                const FTransform Grip(FQuat::Identity,Center+FVector(0,Lateral,11.8));
                Toys->Grab(1,Grip);
                Toys->LetGo(1,Grip,FVector::ZeroVector,FVector(0,0,70));
            };
            using EAction = AWorkshopPawn::EPlayAction;
            using EPhase = FWorkshopTrials::EPhase;
            if (SmokePhase == 120)
            {
                Pawn->HomeMenuUntil = 0.0;
                Pawn->Camera->SetWorldRotation((Center-Pawn->Camera->GetComponentLocation()).Rotation());
                Pawn->UpdatePlayCard(*Toys,0.0f);
                if (!Require(Pawn->AimedAction == EAction::StartTopChallenge && Pawn->ConfirmPlayCard(*Toys)
                    && Pawn->Trials.IsStandaloneTop(),TEXT("the outer ring can launch a standalone top challenge")))
                {
                    return;
                }
                ReleaseAt(14.0);
                Advance();
                break;
            }
            Pawn->UpdateTrial(*Toys,DeltaSeconds);
            if (SmokePhase == 121 && SmokeTime >= 2.6)
            {
                if (!Require(Pawn->Trials.Phase == EPhase::Playing && Pawn->Trials.GetSpinTime() == 0.0f
                    && Toys->IsTopSpinningOnTable(),TEXT("spinning outside the target does not count")))
                {
                    return;
                }
                ReleaseAt(7.0);
                Advance();
            }
            else if (SmokePhase == 122 && Pawn->Trials.Phase == EPhase::Cleared)
            {
                Pawn->ActivatePlayAction(*Toys,EAction::StartTopChallenge,1);
                ReleaseAt(7.0);
                Advance();
            }
            else if (SmokePhase == 123 && SmokeTime >= 2.6)
            {
                if (!Require(Pawn->Trials.Phase == EPhase::Playing && Pawn->Trials.GetSpinTime() == 0.0f
                    && Toys->IsTopSpinningOnTable(),TEXT("precision mode rejects the outer part of the target")))
                {
                    return;
                }
                ReleaseAt(0.0);
                Advance();
            }
            else if (SmokePhase == 124 && Pawn->Trials.Phase == EPhase::Cleared)
            {
                Pawn->ActivatePlayAction(*Toys,EAction::LeaveTrials,INDEX_NONE);
                if (!Require(Pawn->Trials.Phase == EPhase::Free && !Pawn->Trials.IsStandaloneTop(),
                    TEXT("leaving the top challenge restores free play")))
                {
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE TOP TARGET SMOKE PASSED"));
                bRunSmoke = false;
                FPlatformMisc::RequestExitWithStatus(false,0);
                return;
            }
            Require(SmokeTime < 8.0f,TEXT("the top settles within the challenge window"));
            break;
        }
    case 110:
        {
            const APlayerController* Player = GetWorld()->GetFirstPlayerController();
            AWorkshopPawn* Pawn = Player ? Player->GetPawn<AWorkshopPawn>() : nullptr;
            if (!Require(Pawn != nullptr,TEXT("marbles has a player pawn")))
            {
                return;
            }
            const auto AimAt = [&](const FVector& Point)
            {
                Pawn->Camera->SetWorldRotation((Point-Pawn->Camera->GetComponentLocation()).Rotation());
                TGuardValue<bool> UseTrackedAim(Pawn->bUsingXR,true);
                Pawn->UpdatePlayCard(*Toys,0.0f);
                Pawn->LastConfirmTime = GetWorld()->GetTimeSeconds() - 1.0;
            };
            using EAction = AWorkshopPawn::EPlayAction;
            if (!Toys->IsMarbleOpen())
            {
                Pawn->HomeMenuUntil = 0.0;
                AimAt(Toys->GetMarbleBoardEntry());
                if (!Require(Pawn->AimedAction == EAction::StartMarbles && Pawn->ConfirmPlayCard(*Toys)
                    && Toys->IsMarbleOpen(),TEXT("the wooden board can be selected from the home gaze ray")))
                {
                    return;
                }
            }
            if (Toys->GetMarbleShots() == Toys->MarbleShotLimit)
            {
                if (!Require(Toys->GetMarbleScore() >= 9 && !Toys->ReleaseMarble(2),
                    TEXT("five physical releases score and finish the game")))
                {
                    return;
                }
                Pawn->ActivatePlayAction(*Toys,EAction::MarbleReplay,INDEX_NONE);
                if (!Require(Toys->GetMarbleShots() == 0 && Toys->GetMarbleScore() == 0,
                    TEXT("replay resets the score and restores the launch positions")))
                {
                    return;
                }
                Pawn->ActivatePlayAction(*Toys,EAction::MarbleMode,INDEX_NONE);
                if (!Require(Toys->IsMarbleObstacleMode() && Toys->ReleaseMarble(2),
                    TEXT("moving obstacle mode accepts a ball after a restart")))
                {
                    return;
                }
                Advance();
                break;
            }
            if (!Toys->IsMarbleRolling())
            {
                constexpr int32 Lanes[] = {2,0,4,1,3};
                const int32 Lane = Lanes[Toys->GetMarbleShots()];
                AimAt(Toys->GetMarbleLaunchPoint(Lane));
                if (!Require(Pawn->AimedAction == EAction::MarbleRelease && Pawn->AimedActionToy == Lane
                    && Pawn->ConfirmPlayCard(*Toys) && Toys->IsMarbleRolling() && !Toys->ReleaseMarble(Lane),
                    TEXT("gaze release fires only the selected lane and rejects duplicate input")))
                {
                    return;
                }
            }
            Require(SmokeTime < 45.0f,TEXT("marbles completes within the shot timeout"));
            break;
        }
    case 111:
        if (Toys->GetMarbleShots() == 1)
        {
            const APlayerController* Player = GetWorld()->GetFirstPlayerController();
            AWorkshopPawn* Pawn = Player ? Player->GetPawn<AWorkshopPawn>() : nullptr;
            if (!Require(Pawn && Toys->ReleaseMarble(2),TEXT("the next shot is ready after the obstacle run")))
            {
                return;
            }
            Pawn->ActivatePlayAction(*Toys,AWorkshopPawn::EPlayAction::LeaveMarbles,INDEX_NONE);
            if (!Require(!Toys->IsMarbleOpen() && !Toys->IsMarbleRolling(),TEXT("exit cancels a live ball")))
            {
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE MARBLES SMOKE PASSED"));
            FPlatformMisc::RequestExitWithStatus(false,0);
            bRunSmoke = false;
        }
        else
        {
            Require(SmokeTime < 8.0f,TEXT("the obstacle shot settles or times out cleanly"));
        }
        break;
    case 100:
        {
            const APlayerController* PC = GetWorld()->GetFirstPlayerController();
            AWorkshopPawn* Pawn = PC ? PC->GetPawn<AWorkshopPawn>() : nullptr;
            if (!Require(Pawn != nullptr, TEXT("the melody has a workshop pawn")))
            {
                return;
            }
            const uint8 SavedStars = Pawn->Journey->ParkStars;
            Pawn->StartParkMelody(*Toys, 3);
            const int32 First = Pawn->ParkMelody[0];
            Pawn->CollectParkStar(*Toys, First);
            if (!Require(Pawn->ParkMelodyCorrect == 0, TEXT("the demonstration ignores input")))
            {
                return;
            }
            Pawn->UpdateParkMelody(*Toys, Pawn->ParkMelodyStartedAt + 10.0);
            Pawn->CollectParkStar(*Toys, (First + 1) % UChildlikeToyScene::ParkStarCount);
            if (!Require(Pawn->ParkMelody.IsEmpty(), TEXT("an incorrect answer ends the attempt")))
            {
                return;
            }
            Pawn->StartParkMelody(*Toys, 3);
            for (int32 Length = 3; Length <= 5; ++Length)
            {
                if (!Require(Pawn->ParkMelody.Num() == Length, TEXT("the next round adds a note")))
                {
                    return;
                }
                const TArray<int32> Pattern = Pawn->ParkMelody;
                Pawn->UpdateParkMelody(*Toys, Pawn->ParkMelodyStartedAt + 10.0);
                for (int32 Star : Pattern)
                {
                    Pawn->CollectParkStar(*Toys, Star);
                }
            }
            if (Require(Pawn->ParkMelody.IsEmpty() && Pawn->ParkMelodyResult.Contains(TEXT("三轮全对"))
                && Pawn->Journey->ParkStars == SavedStars, TEXT("three rounds finish without changing collected stars")))
            {
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE MELODY SMOKE PASSED"));
                bRunSmoke = false;
                FPlatformMisc::RequestExitWithStatus(false, 0);
            }
            return;
        }
#endif
    case -1:
        {
            const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
            if (!Require(Controller && Controller->GetPawn<AWorkshopPawn>(), TEXT("game spawned the workshop pawn")))
            {
                return;
            }
            SmokeGrip = FTransform(FQuat::Identity, FVector(70, -36, 145));
            Toys->Grab(0, SmokeGrip);
            Toys->Grab(1, TopGrip);
            Toys->LetGo(1, TopGrip, FVector::ZeroVector, FVector::ZeroVector);
            SmokeCarStart = Toys->GetCarLocation();
            Advance();
            break;
        }
    case 0:
        if (SmokeTime > 0.3f)
        {
            const FTransform Cube = Toys->GetCubePose();
            if (!Require(Toys->IsYoYoInHand(), TEXT("a held string does not launch a spool by itself"))
                || !Require(Toys->GetTopRPM() < 10, TEXT("a stationary release does not spin the top"))
                || !Require(FVector::Dist2D(Toys->GetCarLocation(), SmokeCarStart) < 2.5, TEXT("the car stays still without contact"))
                || !Require(!Toys->BeginCubeDrag(Cube.TransformPosition({16, 0, 7})), TEXT("pinching in free space cannot turn the cube")))
            {
                return;
            }
            Toys->ReleaseYoYoSpool(FVector(12, 13, -282), FVector(0, 55, 0));
            Toys->Grab(1, TopGrip);
            Toys->LetGo(1, TopGrip, FVector(2, 0, -5), FVector(0, 0, 70));
            const FVector Center = Toys->GetCarLocation();
            const FVector Roof = Center + FVector(-1, 0, 6.1);
            if (!Require(Toys->PushCar(Roof, Roof + FVector(0.13, 0.05, 0), FVector(8, 3, 0), 0.016f),
                    TEXT("a finger riding the roof can push at low speed"))
                || !Require(Toys->PushCar(Center - FVector(24, 3, 0), Center - FVector(5, 3, 0),
                    FVector(205, 0, 0)), TEXT("a sweep touching the toy car transfers momentum")) || !PinchCube(0.25f))
            {
                return;
            }
            Advance();
        }
        break;
    case 1:
        if (SmokeTime > 0.26f)
        {
            const double Travel = FVector::Dist2D(Toys->GetCarLocation(), SmokeCarStart);
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE PHYSICS TOP %.0f RPM CAR %.1f cm/s TRAVEL %.1f cm WHEEL %.0f RPM"),
                Toys->GetTopRPM(), Toys->GetCarSpeed(), Travel, Toys->GetCarWheelRPM());
            if (!Require(Toys->GetTopRPM() > 260, TEXT("the top carries measured wrist angular momentum"))
                || !Require(Travel > 3.5, TEXT("the pushed car rolls"))
                || !Require(Toys->GetCarWheelRPM() > 16, TEXT("contact spins a passive wheel on its axle"))
                || !Require(Toys->GetCubeMoves() == 0 && Toys->IsCubeSolved(), TEXT("short drags settle back to the detent"))
                || !PinchCube(1.24f))
            {
                return;
            }
            const FTransform EdgeGrip(FQuat::Identity, FVector(170, 9, 81.3));
            Toys->Grab(2, EdgeGrip);
            Toys->LetGo(2, EdgeGrip, FVector(70, 0, 0), FVector::ZeroVector);
            Advance();
        }
        break;
    case 2:
        if (Toys->IsYoYoSleeping() && SmokeTime > 0.45f)
        {
            if (!Require(Toys->GetYoYoExtension() >= 79 && Toys->GetYoYoExtension() <= 80.01,
                    TEXT("the taut string limits the axle distance"))
                || !Require(Toys->GetCubeMoves() == 1 && !Toys->IsCubeSolved(),
                    TEXT("a long finger drag turns a physical layer through one detent")))
            {
                return;
            }
            Advance();
        }
        else if (SmokeTime > 3.5f)
        {
            Require(false, TEXT("the released yo-yo unwinds and sleeps"));
        }
        break;
    case 3:
        {
            const FVector Tug(0, 0, 165);
            if (SmokeTime < 0.165f)
            {
                SmokeGrip.AddToTranslation(Tug * DeltaSeconds);
                Toys->MoveGrip(0, SmokeGrip, Tug);
            }
            else
            {
                Toys->MoveGrip(0, SmokeGrip, FVector::ZeroVector);
                Advance();
            }
            break;
        }
    case 4:
        if (Toys->IsYoYoInHand() && SmokeTime > 0.25f)
        {
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE PHYSICS YOYO REWOUND CAR Z %.1f"), Toys->GetCarLocation().Z);
            if (!Require(Toys->GetCarLocation().Z < 74,
                    TEXT("a car rolling off the table falls under gravity")))
            {
                return;
            }
            const FTransform Cube = Toys->GetCubePose();
            const FVector Start = Cube.TransformPosition({5, 0, 7.17});
            const FVector End = Cube.TransformPosition({4.28, -2.58, 7.17});
            if (!Require(!Toys->BeginCubeDrag(Start, FVector::DownVector), TEXT("a tap toward the face does not turn it"))
                || !Require(Toys->BeginCubeDrag(Start, End - Start), TEXT("a tangential index swipe engages the top layer")))
            {
                return;
            }
            Toys->MoveCubeDrag(End, 0.04f);
            Toys->ReleaseCubeDrag(true);
            SmokeGrip = FTransform(FQuat::Identity, FVector(67, -35, 145));
            Toys->Grab(0, SmokeGrip);
            Toys->ReleaseYoYoSpool(FVector(0, 0, -282), FVector(0, 55, 0));
            Advance();
        }
        else if (SmokeTime > 3.5f)
        {
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE PHYSICS YOYO PAID OUT %.1f cm"), Toys->GetYoYoExtension());
            Require(false, TEXT("the tug briefly slackens the cord and the axle rewinds"));
        }
        break;
    case 5:
        if (Toys->IsYoYoSleeping() && SmokeTime > 0.25f)
        {
            if (!Require(Toys->GetCubeMoves() == 2 && Toys->IsCubeSolved(),
                    TEXT("a quick reverse index flick settles through one detent")))
            {
                return;
            }
            SmokeYoYoStart = Toys->GetToyCenter(0);
            Advance();
        }
        else if (SmokeTime > 3.5f)
        {
            Require(false, TEXT("the second throw reaches the end of the string"));
        }
        break;
    case 6:
        {
            const double Step = FMath::Min(152.0 * DeltaSeconds, SmokeGrip.GetLocation().Z - 74.0);
            SmokeGrip.AddToTranslation(FVector(0, 0, -Step));
            Toys->MoveGrip(0, SmokeGrip, FVector(0, 0, -Step / FMath::Max(DeltaSeconds, 0.001f)));
            const FVector Spool = Toys->GetToyCenter(0);
            const double Travel = FVector::Dist2D(SmokeYoYoStart, Spool);
            if (Spool.Z < 5.5 && Travel > 8.0)
            {
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE PHYSICS YOYO ROLLED %.1f cm"), Travel);
                Toys->SetUpChain(0);
                Toys->SetBridgeDown(0);
                Advance();
            }
            else if (SmokeTime > 2.5f)
            {
                Require(false, TEXT("a lowered sleeping yo-yo rolls through rim friction"));
            }
            break;
        }
    case 7:
    case 8:
    case 9:
        {
            const int32 Connected = Toys->GetChainProgress();
            if (Connected < 2 && SmokeTime >= SmokeNextPush)
            {
                const FVector Center = Toys->GetCarLocation();
                const FVector Forward = Toys->GetCarPose().GetRotation().GetForwardVector();
                Toys->PushCar(Center - Forward * 21, Center - Forward * 7, Forward * 156);
                SmokeNextPush = SmokeTime + 0.45f;
            }
            const bool bBell = Toys->DidBellRing();
            if ((SmokePhase == 7 && SmokeTime >= 2.1f) || (SmokePhase != 7 && bBell && Connected == Toys->ChainTileCount))
            {
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE PHYSICS CHAIN PHASE %d TILES %d BELL %d"), SmokePhase, Connected, bBell);
                if (SmokePhase == 7 && !Require(Connected > 0 && Connected < Toys->ChainTileCount && !bBell,
                    TEXT("a misplaced bridge leaves a real gap in the chain")))
                {
                    Toys->LogChainState();
                    return;
                }
                if (SmokePhase == 9)
                {
                    Toys->HideChain();
                    Toys->Reset(2);
                    Advance();
                }
                else
                {
                    Toys->SetUpChain(SmokePhase == 7 ? 0 : 1);
                    Toys->SetBridgeDown(SmokePhase == 7 ? 1 : 0);
                    SmokeNextPush = 0;
                    Advance();
                }
            }
            else if (SmokeTime > 4.0f)
            {
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE PHYSICS CHAIN TILES %d BELL %d CAR %s"),
                    Connected, bBell, *Toys->GetCarLocation().ToCompactString());
                Toys->LogChainState();
                Require(false, TEXT("the last tile must physically strike the bell after the car starts the chain"));
            }
            break;
        }
    case 10:
        {
            Toys->ShowBuildRooms(true);
            auto Place = [this](EWorkshopPiece Piece, FVector RayStart, double Slope = 0.0)
            {
                FHitResult Hit;
                return Toys->TraceBuildRoom(RayStart, FVector::DownVector, Hit)
                    && Toys->AddBuildPiece(Piece, Toys->MakeBuildPose(Piece, Hit, 0.0, Slope), 1);
            };
            if (!Require(Place(EWorkshopPiece::Stool, FVector(280, -38, 105)), TEXT("stool can stand in the tool room"))
                || !Require(Place(EWorkshopPiece::Domino, FVector(280, -38, 105)) && Toys->GetBuiltPose(1).GetLocation().Z > 31,
                    TEXT("the stool seat holds a domino"))
                || !Require(Place(EWorkshopPiece::Board, FVector(333, 42, 105), 18.0), TEXT("wood board can form a ramp"))
                || !Require(Place(EWorkshopPiece::Marble, FVector(307.5, 42, 105)), TEXT("a sphere fits the tilted wood surface")))
            {
                return;
            }
            SmokeMarbleStart = Toys->GetBuiltPose(3).GetLocation();
            if (!Require(Toys->BuildDominoLine(FVector(207, -88, 0), FVector(280, -88, 0), 0) == 0
                        && Toys->CountBuiltPieces() == 4, TEXT("a wall blocks a line and leaves existing pieces untouched")))
            {
                return;
            }
            const int32 AcrossDoor = Toys->BuildDominoLine(FVector(178, 94, 0), FVector(295, 94, 0), 0);
            if (!Require(AcrossDoor >= 28, TEXT("a single domino line can pass through the open doorway")))
            {
                return;
            }
            SmokeLastBuildTile = Toys->CountBuiltPieces() - 1;
            Toys->SetBuildPhysics(true);
            Toys->StartBuildRun(3);
            Toys->StartBuildRun(4);
            Advance();
            break;
        }
    case 11:
        {
            const FTransform Last = Toys->GetBuiltPose(SmokeLastBuildTile);
            const FVector Marble = Toys->GetBuiltPose(3).GetLocation();
            const double Travel = FVector::Dist2D(Marble, SmokeMarbleStart);
            const double TileVertical = Last.GetRotation().GetUpVector().Z;
            if (Last.GetLocation().X > Toys->BuilderDoorX && TileVertical < 0.80 && Travel > 31.0)
            {
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE PHYSICS BUILD CHAIN CROSSED DOOR %.2f; MARBLE ROLLED %.1f CM"),
                    TileVertical, Travel);
                Toys->OpenShowcase(EShowcaseLayout::Waves);
                for (int32 Room = 0; Room < Toys->GetShowcaseRoomCount(); ++Room)
                {
                    const FBox Bounds = Toys->GetRoomViewBounds(Room);
                    const FVector2D Station = Toys->GetShowcaseView(Room);
                    const FVector Position(Station.X, Station.Y, 160.0);
                    FHitResult Hit;
                    if (!Require(Bounds.ExpandBy(-30.0).IsInside(Position)
                            && Bounds.ExpandBy(-24.0).IsInside(Toys->GetShowcaseOverviewPose(Room).GetLocation())
                            && GetWorld()->LineTraceSingleByChannel(Hit, Position, FVector(Position.X, Position.Y, Bounds.Max.Z + 15), ECC_Visibility),
                        TEXT("fixed and overview views have wall clearance and a solid ceiling")))
                    {
                        return;
                    }
                }
                FHitResult DoorHit;
                if (!Require(!GetWorld()->LineTraceSingleByChannel(DoorHit, FVector(197, 140, 150), FVector(259, 140, 150), ECC_Visibility),
                    TEXT("the entry doorway remains open")))
                {
                    return;
                }
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE HOUSE VIEW CLEARANCE AND ROOFS PASSED"));
                FHitResult Starter;
                if (Require(GetWorld()->LineTraceSingleByChannel(Starter, FVector(87.2, 140, 47), FVector(87.2, 140, 39), ECC_Visibility)
                        && Starter.GetComponent() && Toys->LaunchShowcase() && Starter.GetComponent()->IsSimulatingPhysics(),
                    TEXT("the showcase begins by releasing the marble")))
                {
                    Starter.GetComponent()->SetSimulatePhysics(false);
                    Advance();
                }
            }
            else if (SmokeTime > 5.3f)
            {
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE PHYSICS BUILD FINAL UP %.2f MARBLE %.1f CM"), TileVertical, Travel);
                Require(false, TEXT("the physics run crosses the doorway and the marble rolls down the board"));
            }
            break;
        }
    case 12:
    case 13:
        if (SmokePhase == 12 && !bSmokeResumedShowcase && Toys->GetShowcaseStage() == EShowcaseStage::Stalled)
        {
            if (!Require(Toys->GetShowcaseFallenCount() == 0 && Toys->ContinueShowcase(),
                    TEXT("a stopped starter can be recovered by pushing the first domino")))
            {
                return;
            }
            bSmokeResumedShowcase = true;
            break;
        }
        if (SmokePhase == 13 && Toys->GetShowcaseArmedRoom() != INDEX_NONE)
        {
            Toys->ReleaseShowcaseRelay(Toys->GetShowcaseArmedRoom());
        }
        if (Toys->GetShowcaseStage() == EShowcaseStage::Rung)
        {
            if (!Require(Toys->GetShowcaseTileCount() == UChildlikeToyScene::HouseDominoCount
                    && Toys->GetShowcaseFallenCount() == UChildlikeToyScene::HouseDominoCount,
                TEXT("all 10000 tiles stand, topple, and strike the bells")))
            {
                return;
            }
            if (SmokePhase == 12)
            {
                Toys->CloseShowcase();
                Toys->OpenShowcase(EShowcaseLayout::Stars);
                Toys->ToggleShowcaseRelays();
                if (Require(Toys->LaunchShowcase(), TEXT("the star layout starts with the pendulum")))
                {
                    Advance();
                }
                break;
            }
            Toys->CloseShowcase();
            Toys->ShowBuildRooms(true);
            if (Require(Toys->CountBuiltPieces() == SmokeLastBuildTile + 1
                    && Toys->GetBuiltPieceType(3) == EWorkshopPiece::Marble
                    && Toys->GetBuiltPose(SmokeLastBuildTile).GetRotation().GetUpVector().Z > 0.99,
                    TEXT("the existing build survives a template preview")))
            {
                Toys->OpenShowcase(EShowcaseLayout::Festival);
                if (Require(Toys->GetShowcaseTileCount() == UChildlikeToyScene::FestivalDominoCount
                        && Toys->LaunchShowcase(), TEXT("the elevated festival template starts with 16000 tiles")))
                {
                    Advance();
                }
            }
        }
        else if (SmokeTime > 240.0f || Toys->GetShowcaseStage() == EShowcaseStage::Stalled)
        {
            Require(false, TEXT("the showcase marble drives the entire cascade into a physical bell strike"));
        }
        break;
    case 14:
        {
            const FShowcaseFollowTarget Target = Toys->GetShowcaseFollowTarget(SmokeFollowTrack);
            SmokeFollowTrack = Target.Track;
            bSmokeSawRaisedFollow |= Target.Room >= 2 && Target.Focus.Z > 40.0;
            const FBox Bounds = Toys->GetShowcaseTravelBounds(Target.Room);
            if (!Require(Bounds.IsInsideOrOn(Toys->GetShowcaseFollowEye(Target, FVector::ZeroVector)),
                    TEXT("the chosen following viewpoint stays inside the house")))
            {
                return;
            }
            if (Toys->GetShowcaseStage() == EShowcaseStage::Stalled)
            {
                Require(++SmokeFestivalResumes <= 8 && Toys->ContinueShowcase(),
                    TEXT("a stopped elevated relay can resume physically"));
            }
            else if (Toys->GetShowcaseStage() == EShowcaseStage::Rung)
            {
                if (!Require(bSmokeSawRaisedFollow && Toys->GetShowcaseFallenCount() == UChildlikeToyScene::FestivalDominoCount,
                        TEXT("the camera sees a raised tipping front and all 16000 tiles strike their bells")))
                {
                    return;
                }
#if WITH_EDITOR
                AWorkshopPawn* Pawn = GetWorld()->GetFirstPlayerController()->GetPawn<AWorkshopPawn>();
                using ECamera = AWorkshopPawn::EShowcaseCamera;
                using EAction = AWorkshopPawn::EPlayAction;
                const FTransform OriginalPawn = Pawn->GetActorTransform();
                const FRotator OriginalHead = Pawn->Camera->GetRelativeRotation();
                Pawn->BuilderPanel = AWorkshopPawn::EBuilderPanel::Showcase;
                for (ECamera Mode : {ECamera::Close, ECamera::Overview, ECamera::Fixed})
                {
                    Pawn->SetShowcaseCamera(*Toys, Mode);
                    Pawn->UpdateRoomView(*Toys);
                    Pawn->UpdatePlayCard(*Toys, 0.0f);
                    const FTransform Menu = Pawn->PlayCard->GetComponentTransform();
                    const FTransform Viewpoint = Pawn->GetActorTransform();
                    Pawn->AddActorWorldOffset(FVector(0.0, 2.0, 0.0));
                    const FVector Eye = Pawn->Camera->GetComponentLocation();
                    const FVector Aim = (Pawn->CardButtons[1]->GetComponentLocation() - Eye).GetSafeNormal();
                    Pawn->Camera->SetWorldRotation(Aim.Rotation());
                    Pawn->bEmulatorGaze = Pawn->Hands[1].bTracked = true;
                    Pawn->Hands[1].Pinch = Eye + Aim * 60.0;
                    Pawn->UpdateShowcaseFollow(*Toys, 0.05f);
                    Pawn->UpdatePlayCard(*Toys, 0.0f);
                    Pawn->LastConfirmTime = -1.0;
                    if (!Require(Pawn->bPointerAim && Pawn->PlayCard->GetComponentTransform().Equals(Menu, 0.01)
                            && Pawn->AimedAction == EAction::ShowcaseCameraMenu && Pawn->ConfirmPlayCard(*Toys)
                            && Pawn->bShowcaseCameraMenu, TEXT("completion controls stay reachable in every camera mode")))
                    {
                        return;
                    }
                    Pawn->bEmulatorGaze = false;
                    Pawn->Hands[1] = AWorkshopPawn::FHand{};
                    Pawn->Camera->SetRelativeRotation(OriginalHead);
                    Pawn->SetActorTransform(Viewpoint);
                }
                Pawn->BuilderPanel = AWorkshopPawn::EBuilderPanel::Closed;
                Pawn->SetActorTransform(OriginalPawn);
                Pawn->HidePlayCard();
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SHOWCASE RESULT MENU PASSED ALL THREE CAMERA MODES"));
#endif
                Toys->CloseShowcase();
                Advance();
            }
            else if (SmokeTime > 380.0f)
            {
                Require(false, TEXT("the elevated festival finishes the physical relays"));
            }
            break;
        }
    case 15:
        {
            while (Toys->UndoBuild())
            {
            }
            Toys->ShowBuildRooms(true, true);
            for (const FVector& Point : {FVector(1044, -547, 49), FVector(733, 827, 71)})
            {
                FHitResult Surface;
                if (!Require(Toys->TraceBuildRoom(Point + FVector(0, 0, 50), FVector::DownVector, Surface)
                        && FMath::IsNearlyEqual(Surface.ImpactPoint.Z, Point.Z, 0.3)
                        && Toys->AddBuildPiece(EWorkshopPiece::Domino,
                            Toys->MakeBuildPose(EWorkshopPiece::Domino, Surface, 0.0, 0.0), 0)
                        && Toys->UndoBuild(), TEXT("free-build can place dominoes on the bed and the table")))
                {
                    return;
                }
            }
            for (int32 Room = 2; Room < 6; ++Room)
            {
                const FVector2D ViewPoint = Toys->GetHouseView(Room);
                const FBox Bounds = Toys->GetRoomViewBounds(Room);
                for (int32 Row = 0; Row < 32; ++Row)
                {
                    const double Offset = 20.0 + Row * 16.0;
                    const double Y = Room % 2 == 0 ? Bounds.Max.Y - Offset : Bounds.Min.Y + Offset;
                    const FVector Start(ViewPoint.X + 16, Y, 0);
                    if (!Require(Toys->BuildDominoLine(Start, Start + FVector(471.2, 0, 0), Row % 6) == 125,
                        TEXT("the four free-build rooms have space for 4000 tiles each")))
                    {
                        return;
                    }
                }
            }
            if (Require(Toys->CountBuildDominoes() == UChildlikeToyScene::MaxBuildDominoes
                    && !Toys->AddBuildPiece(EWorkshopPiece::Domino, FTransform(FVector(-80, 76, 5.37)), 0)
                    && Toys->AddBuildPiece(EWorkshopPiece::Board, FTransform(FVector(0, 135, 2.0)), 0),
                    TEXT("all 16000 dominoes fit and wood remains independently available")))
            {
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE BUILDER CAPACITY %d DOMINOES PLUS PROPS"), Toys->CountBuildDominoes());
                Toys->Reset(3);
                Toys->TurnCube(0, 1);
                Advance();
            }
            break;
        }
    case 16:
        if (!Toys->IsCubeTurning() && Require(Toys->GetCubeMoves() == 1 && !Toys->IsCubeSolved()
                && Toys->CanUndoCubeTurn(), TEXT("a player turn enters the cube history")))
        {
            Toys->UndoCubeTurn();
            Advance();
        }
        break;
    case 17:
        if (!Toys->IsCubeTurning() && Require(Toys->GetCubeMoves() == 0 && Toys->IsCubeSolved()
                && !Toys->CanUndoCubeTurn(), TEXT("undo physically reverses the last cube turn")))
        {
            Toys->ScrambleCube(3);
            Advance();
        }
        break;
    case 18:
        if (!Toys->IsCubeTurning() && Require(Toys->GetCubeMoves() == 0 && !Toys->IsCubeSolved()
                && !Toys->CanUndoCubeTurn(), TEXT("a three-turn practice scramble starts a fresh move count")))
        {
            Toys->OpenRace();
            Advance();
        }
        break;
    case 19:
        Toys->DriveRace(DeltaSeconds, 1.0, 0.0, false, true);
#if WITH_EDITOR
        if (Toys->GetRaceSeconds() > 0 && !Toys->IsRaceFinished())
        {
            const APlayerController* Player = GetWorld()->GetFirstPlayerController();
            const auto* RacePawn = Player ? Player->GetPawn<AWorkshopPawn>() : nullptr;
            if (!Require(RacePawn && RacePawn->GetPlayCardLayout(*Toys,GetWorld()->GetTimeSeconds())
                    == AWorkshopPawn::EPlayCardLayout::PlaybackTab,TEXT("the race keeps its full menu collapsed during timed driving")))
            {
                return;
            }
        }
#endif
#if !UE_BUILD_SHIPPING
        if (FMath::FloorToInt(SmokeTime / 3.0) > FMath::FloorToInt((SmokeTime - DeltaSeconds) / 3.0))
        {
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE RACE TEST %.1f s %s / %.0f cm/s"), SmokeTime,
                *Toys->GetCarLocation().ToCompactString(), Toys->GetCarSpeed());
        }
#endif
        if (Toys->IsRaceFinished())
        {
            if (!Require(Toys->GetRaceLastLapSeconds() > 0.0 && Toys->GetRaceLastLapSeconds() < Toys->GetRaceSeconds()
                    && Toys->DidRaceUseAssist(), TEXT("each completed race has a final lap split and tracks use of assist")))
            {
                return;
            }
            Toys->CloseRace();
            Advance();
        }
        else
        {
            Require(SmokeTime < 100.0, TEXT("remote steering completes three ordered laps on the race circuit"));
        }
        break;
    case 20:
        {
            SmokeGrip = FTransform(FQuat::Identity, FVector(65, -30, 145));
            Toys->Grab(0, SmokeGrip);
            SmokeYoYoMaxCord = 0.0f;
            if (Require(Toys->StartYoYoTrick(SmokeYoYoTrick), TEXT("each yo-yo exercise starts from its normal grip")))
            {
                Advance();
            }
            break;
        }
    case 21:
        SmokeYoYoMaxCord = FMath::Max(SmokeYoYoMaxCord, Toys->GetYoYoExtension());
        if (!Toys->IsYoYoTrickPlaying())
        {
            const bool bReturn = SmokeYoYoTrick / Toys->YoYoTricksPerPage == 3;
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE YOYO EXERCISE TEST %d, %.1f cm cord, %.1f cm left, %s"),
                SmokeYoYoTrick + 1, SmokeYoYoMaxCord, Toys->GetYoYoExtension(), Toys->IsYoYoInHand() ? TEXT("caught") : TEXT("out"));
            if (Require(SmokeYoYoMaxCord >= 75.0f && (!bReturn || Toys->IsYoYoInHand()),
                TEXT("the exercise unwinds the real cord and catches on a return")))
            {
                if (++SmokeYoYoTrick < Toys->YoYoTrickPages * Toys->YoYoTricksPerPage)
                {
                    SmokePhase = 20;
                }
                else
                {
                    bRunSmoke = false;
                    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SMOKE PASSED"));
                    FPlatformMisc::RequestExitWithStatus(false, 0);
                }
            }
        }
        else
        {
            Require(SmokeTime < 8.0, TEXT("the yo-yo demonstration hands control back to the player"));
        }
        break;
#if WITH_EDITOR
    case 22:
        {
            const APlayerController* Player = GetWorld()->GetFirstPlayerController();
            AWorkshopPawn* Pawn = Player ? Player->GetPawn<AWorkshopPawn>() : nullptr;
            if (!Require(Pawn != nullptr, TEXT("the playback menu has a player pawn")))
            {
                return;
            }
            using EAction = AWorkshopPawn::EPlayAction;
            const FRotator HomeView = Pawn->Camera->GetRelativeRotation();
            Pawn->HomeMenuUntil = 0.0;
            Pawn->UpdatePlayCard(*Toys, 0.0f);
            if (!Require(Pawn->PlayCardLayout == AWorkshopPawn::EPlayCardLayout::HomeTab
                && Pawn->CardTitle->bHiddenInGame && Pawn->CardButtons[1]->bHiddenInGame,
                TEXT("the idle home menu collapses to a single launcher")))
            {
                return;
            }
            const FTransform HomeLauncher = Pawn->PlayCard->GetComponentTransform();
            Pawn->Camera->SetRelativeRotation(FRotator(-55,-45,0));
            Pawn->UpdatePlayCard(*Toys, 0.0f);
            if (!Require(Pawn->PlayCard->GetComponentTransform().Equals(HomeLauncher,.01),
                TEXT("looking away from the home launcher does not move it")))
            {
                return;
            }
            Pawn->Camera->SetWorldRotation((Pawn->CardButtons[0]->GetComponentLocation()
                - Pawn->Camera->GetComponentLocation()).Rotation());
            Pawn->UpdatePlayCard(*Toys, 0.0f);
            if (!Require(Pawn->AimedAction == EAction::OpenHomeMenu && Pawn->ConfirmPlayCard(*Toys),
                TEXT("the collapsed home menu can be reopened by aiming and confirming")))
            {
                return;
            }
            Pawn->Camera->SetRelativeRotation(HomeView);
            Pawn->UpdatePlayCard(*Toys, 0.0f);
            {
                TGuardValue<uint8> ParkStars(Pawn->Journey->ParkStars, uint8(0));
                for (int32 Index = 0; Index < UChildlikeToyScene::ParkStarCount; ++Index)
                {
                    const FVector Direction = (Toys->GetParkStarCenter(Index) - Pawn->Camera->GetComponentLocation()).GetSafeNormal();
                    Pawn->Camera->SetWorldRotation(Direction.Rotation());
                    Pawn->UpdatePlayCard(*Toys, 0.0f);
                    if (!Require(Pawn->AimedAction == EAction::CollectParkStar && Pawn->AimedActionToy == Index
                        && Pawn->Journey->ParkStars == 0, TEXT("each star can be aimed at from the entrance without being collected")))
                    {
                        return;
                    }
                }
                Pawn->Journey->ParkStars = UChildlikeToyScene::AllParkStars;
                Pawn->UpdatePlayCard(*Toys, 0.0f);
                if (!Require(Pawn->AimedAction != EAction::CollectParkStar,
                    TEXT("collected stars cannot be aimed at again")))
                {
                    return;
                }
            }
            Pawn->Camera->SetRelativeRotation(HomeView);
            Pawn->UpdatePlayCard(*Toys, 0.0f);
            constexpr EAction Destinations[] = {EAction::ExploreOutdoorPark, EAction::ResumeJourney, EAction::StartRace, EAction::StartTrials,
                EAction::StartShowcase, EAction::StartChain, EAction::StartBuilder};
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Destinations); ++Index)
            {
                Pawn->Camera->SetWorldRotation((Pawn->CardButtons[Index]->GetComponentLocation()
                    - Pawn->Camera->GetComponentLocation()).Rotation());
                Pawn->UpdatePlayCard(*Toys, 0.0f);
                if (!Require(Pawn->PlayCardLayout == AWorkshopPawn::EPlayCardLayout::Park && Pawn->bOverCardControl
                    && Pawn->AimedAction == Destinations[Index], TEXT("the outdoor park and six home activities have independent targets")))
                {
                    return;
                }
            }
            Pawn->Camera->SetWorldRotation((Pawn->CardButtons[4]->GetComponentLocation()
                - Pawn->Camera->GetComponentLocation()).Rotation());
            Pawn->LastConfirmTime = GetWorld()->GetTimeSeconds() - 1.0;
            Pawn->Hands[0].bTracked = Pawn->Hands[0].bPinching = true;
            Pawn->UpdateHandPickup(*Toys);
            if (!Require(Pawn->BuilderPanel == AWorkshopPawn::EBuilderPanel::ShowcasePicker,
                TEXT("a left pinch confirms the aimed park entrance")))
            {
                return;
            }
            Pawn->Hands[0] = AWorkshopPawn::FHand{};
            Pawn->bLeftHandWasPinching = false;
            Pawn->ReturnToPark(*Toys);
            Pawn->Camera->SetRelativeRotation(HomeView);
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE PARK ENTRANCES AND PINCH PASSED"));
            {
                TGuardValue<bool> UseXR(Pawn->bUsingXR, true);
                Pawn->Grips[1].Source = AWorkshopPawn::EGripSource::Placeholder;
                Pawn->Grips[1].Pose = FTransform(FQuat::Identity, FVector(65, 24, 117));
                for (int32 Toy = 0; Toy < 4; ++Toy)
                {
                    Pawn->Camera->SetWorldRotation((Toys->GetToyCenter(Toy) - Pawn->Camera->GetComponentLocation()).Rotation());
                    Pawn->LastConfirmTime = -1.0;
                    Pawn->ConfirmOrGrab();
                    if (!Require(Pawn->HeldToy == Toy, TEXT("controller confirmation uses the current aim to pick up each table toy")))
                    {
                        return;
                    }
                    Pawn->PutToyBack(*Toys);
                }
                Pawn->Grips[1] = AWorkshopPawn::FGripMotion{};
            }
            Pawn->bJourneySummary = true;
            Pawn->Camera->SetRelativeRotation(HomeView);
            Pawn->HidePlayCard();
            Pawn->UpdatePlayCard(*Toys, 0.0f);
            Pawn->Camera->SetWorldRotation((Pawn->CardButtons[2]->GetComponentLocation() - Pawn->Camera->GetComponentLocation()).Rotation());
            Pawn->Hands[1].bTracked = Pawn->Hands[1].bPinching = true;
            Pawn->LastConfirmTime = -1.0;
            Pawn->UpdateHandPickup(*Toys);
            if (!Require(!Pawn->bJourneySummary, TEXT("a hand pinch can leave the journey summary")))
            {
                return;
            }
            Pawn->Hands[1] = AWorkshopPawn::FHand{};
            Pawn->bRightHandWasPinching = false;
            Pawn->LastConfirmTime = -1.0;
            Pawn->Camera->SetRelativeRotation(HomeView);
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE TABLE TOY PICKUP AND SUMMARY PINCH PASSED"));
            Pawn->ActivateBuilderAction(*Toys, EAction::ShowcaseChoose, int32(EShowcaseLayout::Waves));
            Toys->ToggleShowcaseRelays();
            Pawn->Journey->PreferredShowcaseCamera = uint8(AWorkshopPawn::EShowcaseCamera::Close);
            Pawn->UpdatePlayCard(*Toys, 0.0f);
            if (!Require(!Pawn->CardTitle->bHiddenInGame, TEXT("setup shows the launch controls")))
            {
                return;
            }
            Pawn->ActivateBuilderAction(*Toys, EAction::ShowcaseLaunch, INDEX_NONE);
            if (!Require(Pawn->CardTitle->bHiddenInGame && Pawn->IsFollowingShowcase(),
                    TEXT("launch recalls the saved camera and immediately hides the full menu")))
            {
                return;
            }
            Pawn->UpdatePlayCard(*Toys, 0.0f);
            const FTransform Eye = Pawn->Camera->GetComponentTransform();
            const FVector Tab = Eye.InverseTransformPosition(Pawn->CardButtons[0]->GetComponentLocation());
            if (!Require(Pawn->CardTitle->bHiddenInGame && !Pawn->CardButtons[0]->bHiddenInGame
                    && Pawn->CardButtons[1]->bHiddenInGame && Tab.Y > 0.25 * Tab.X && Pawn->AimedAction == EAction::None,
                    TEXT("playback leaves only a peripheral menu tab")))
            {
                return;
            }
            const FRotator PreviousView = Pawn->Camera->GetRelativeRotation();
            const FTransform TabPose = Pawn->PlayCard->GetComponentTransform();
            const FVector Aim = (Pawn->CardButtons[0]->GetComponentLocation() - Eye.GetLocation()).GetSafeNormal();
            Pawn->Camera->SetWorldRotation(Aim.Rotation());
            Pawn->bEmulatorGaze = true;
            Pawn->Hands[1].bTracked = true;
            Pawn->Hands[1].Pinch = Eye.GetLocation() + Aim * 60.0;
            Pawn->UpdatePlayCard(*Toys, 0.0f);
            if (!Require(Pawn->bPointerAim && Pawn->PlayCard->GetComponentTransform().Equals(TabPose, 0.01)
                    && Pawn->AimedAction == EAction::TogglePlaybackMenu && Pawn->ConfirmPlayCard(*Toys),
                    TEXT("turning toward the tab with the emulator pointer leaves the button in reach")))
            {
                return;
            }
            Pawn->Hands[1] = AWorkshopPawn::FHand{};
            Pawn->bEmulatorGaze = false;
            Pawn->Camera->SetRelativeRotation(PreviousView);
            Pawn->UpdatePlayCard(*Toys, 0.0f);
            if (Require(!Pawn->CardTitle->bHiddenInGame && Pawn->PlaybackMenuUntil > GetWorld()->GetTimeSeconds(),
                    TEXT("recalled controls stay visible briefly")))
            {
                Advance();
            }
            break;
        }
    case 23:
        {
            AWorkshopPawn* Pawn = GetWorld()->GetFirstPlayerController()->GetPawn<AWorkshopPawn>();
            const FTransform Before = Pawn->GetActorTransform();
            const bool bMenuOpen = Pawn->PlaybackMenuUntil > GetWorld()->GetTimeSeconds();
            Pawn->UpdateShowcaseFollow(*Toys, DeltaSeconds);
            if (!Require(!bMenuOpen || Pawn->GetActorTransform().Equals(Before, 0.01),
                    TEXT("the viewpoint stays still while the playback menu is open")))
            {
                return;
            }
            Pawn->UpdateRoomView(*Toys);
            Pawn->UpdatePlayCard(*Toys, DeltaSeconds);
            if (SmokeTime >= 4.5f && !Require(Pawn->CardTitle->bHiddenInGame,
                    TEXT("inactive controls automatically collapse during follow")))
            {
                return;
            }
            if (SmokeTime >= 4.5f && SmokeTime - DeltaSeconds < 4.5f)
            {
                FString Screenshot;
                if (FParse::Value(FCommandLine::Get(), TEXT("ChildlikeMenuShot="), Screenshot))
                {
                    GetWorld()->GetFirstPlayerController()->GetHUD()->bShowHUD = false;
                    FScreenshotRequest::RequestScreenshot(Screenshot, false, false);
                }
            }
            if (SmokeTime > 5.0f && Toys->GetShowcaseArmedRoom() != INDEX_NONE
                && Require(!Pawn->CardButtons[1]->bHiddenInGame && Pawn->CardButtonText[0]->Text.ToString() == TEXT("放行"),
                    TEXT("a waiting manual relay has a compact release control")))
            {
                bRunSmoke = false;
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE PLAYBACK MENU SMOKE PASSED"));
                FPlatformMisc::RequestExitWithStatus(false, 0);
            }
            else
            {
                Require(SmokeTime < 55.0f, TEXT("manual relay reaches a release point"));
            }
            break;
        }
#endif
    default:
        break;
    }
}
