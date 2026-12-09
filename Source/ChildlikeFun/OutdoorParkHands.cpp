#include "OutdoorParkMode.h"
#include "TransparentGripHand.h"

#include "Camera/CameraActor.h"
#include "Components/PoseableMeshComponent.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "MotionControllerComponent.h"
#include "ProceduralMeshComponent.h"

#if PLATFORM_ANDROID
#include "PICO_HandTrackingComponent.h"
#endif

namespace
{
FTransform PreviewGripInView(int32 Index)
{
    const double Side = Index == 0 ? -1.0 : 1.0;
    return FTransform(FRotator(8,-Side*21,Side*25),FVector(58,Side*25,-23));
}

#if PLATFORM_ANDROID
constexpr int32 WristKey = int32(EHandKeypoint::Wrist);
constexpr int32 FingerTip = int32(EHandKeypoint::IndexTip);
constexpr int32 ThumbTip = int32(EHandKeypoint::ThumbTip);

bool HasUsableHand(const FXRHandTrackingState& Hand)
{
    if (!Hand.bValid || Hand.TrackingStatus != ETrackingStatus::Tracked
        || Hand.HandKeyLocations.Num() != EHandKeypointCount || Hand.HandKeyRotations.Num() != EHandKeypointCount)
    {
        return false;
    }
    const FVector Wrist = Hand.HandKeyLocations[WristKey];
    const double IndexReach = FVector::DistSquared(Wrist,Hand.HandKeyLocations[FingerTip]);
    return IndexReach >= FMath::Square(4.0) && IndexReach <= FMath::Square(29.0)
        && !Wrist.ContainsNaN() && !Hand.HandKeyLocations[ThumbTip].ContainsNaN();
}
#endif
}

void AOutdoorParkMode::BuildParkHands()
{
    if (!ViewCamera)
    {
        return;
    }
#if !PLATFORM_ANDROID
    if (!bCaptureParkHands)
    {
        return;
    }
#endif
    USceneComponent* Origin = ViewCamera->GetRootComponent();
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(ParkGripHands); ++Index)
    {
        ParkGripHands[Index] = BuildTransparentGripHand(Origin,Index);
#if PLATFORM_ANDROID
        auto* Grip = NewObject<UMotionControllerComponent>(ViewCamera);
        Grip->SetupAttachment(Origin);
        Grip->SetTrackingMotionSource(Index == 0 ? TEXT("LeftGrip") : TEXT("RightGrip"));
        Grip->RegisterComponent();
        ParkGripSources[Index] = Grip;

        auto* Skin = NewObject<UHandTrackingComponentPICO>(ViewCamera);
        Skin->SkeletonMeshType = Index == 0 ? EHandTypePICO::HandLeft : EHandTypePICO::HandRight;
        Skin->SetupAttachment(Origin);
        Skin->SetHiddenInGame(true);
        Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Skin->SetCastShadow(false);
        Skin->PrimaryComponentTick.bStartWithTickEnabled = false;
        Skin->RegisterComponent();
        Skin->SetComponentTickEnabled(false);
        if (UMaterialInterface* SurfaceMaterial = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/HandSurface.HandSurface")))
        {
            Skin->SetMaterial(0,SurfaceMaterial);
        }
        ParkTrackedHands[Index] = Skin;
        for (const auto& Binding : Skin->BoneMappings)
        {
            if (Skin->GetBoneIndex(Binding.Value) != INDEX_NONE)
            {
                ParkHandJointOrder[Index].Add(int32(Binding.Key));
            }
        }
        ParkHandJointOrder[Index].Sort([Skin](int32 A, int32 B)
        {
            return Skin->GetBoneIndex(Skin->BoneMappings.FindRef(EHandKeypoint(A)))
                < Skin->GetBoneIndex(Skin->BoneMappings.FindRef(EHandKeypoint(B)));
        });
#endif
    }
}

bool AOutdoorParkMode::UpdateParkPinch(int32 Index, bool bTracked, double Gap)
{
    if (!bTracked)
    {
        bParkPinchArmed[Index] = false;
        bWasPinched[Index] = false;
        return false;
    }
    if (Gap > 3.2)
    {
        bParkPinchArmed[Index] = true;
        bWasPinched[Index] = false;
    }
    const bool bPressed = bParkPinchArmed[Index] && !bWasPinched[Index] && Gap < 2.2;
    bWasPinched[Index] |= bPressed;
    return bPressed;
}

bool AOutdoorParkMode::UpdateParkHands()
{
    bEmulatorHandAim = false;
    if (!ParkGripHands[0] && !ParkGripHands[1])
    {
        return false;
    }

    // Use the HMD pose relative to the ride's origin, so a view change cannot leave
    // the simulated hands one frame behind at the previous station.
    FVector Eye = FVector::ZeroVector;
    FRotator Head = FRotator::ZeroRotator;
    if (bWasXR)
    {
        UHeadMountedDisplayFunctionLibrary::GetOrientationAndPosition(Head,Eye);
    }
    const FTransform HeadInOrigin(Head,Eye);
    bool bTracked[2]{};
    FVector AimPoints[2]{};
    int32 LastPinch = INDEX_NONE;
#if PLATFORM_ANDROID
    const FTransform TrackingBasis = UHeadMountedDisplayFunctionLibrary::GetTrackingToWorldTransform(this);
    FXRHandTrackingState Hands[2];
    if (bWasXR)
    {
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Hands); ++Index)
        {
            UHeadMountedDisplayFunctionLibrary::GetHandTrackingState(this,EXRSpaceType::UnrealWorldSpace,
                Index == 0 ? EControllerHand::Left : EControllerHand::Right,Hands[Index]);
            bTracked[Index] = HasUsableHand(Hands[Index]);
        }
        // A pair of coincident wrists is an emulator placeholder.
        if (bTracked[0] && bTracked[1] && Hands[0].HandKeyLocations[WristKey].Equals(Hands[1].HandKeyLocations[WristKey],.5))
        {
            bTracked[0] = bTracked[1] = false;
        }
    }
#endif

    const bool bShowFallback = bCaptureParkHands || (bWasXR && bEmulator);
    const bool bDuplicateGrips = ParkGripSources[0] && ParkGripSources[1]
        && ParkGripSources[0]->IsTracked() && ParkGripSources[1]->IsTracked()
        && ParkGripSources[0]->GetRelativeLocation().Equals(ParkGripSources[1]->GetRelativeLocation(),.5);
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(ParkGripHands); ++Index)
    {
        bool bShowSkin = false;
        double PinchGap = 0;
#if PLATFORM_ANDROID
        if (bTracked[Index])
        {
            const FXRHandTrackingState& Hand = Hands[Index];
            const FVector Wrist = TrackingBasis.InverseTransformPosition(Hand.HandKeyLocations[WristKey]);
            AimPoints[Index] = TrackingBasis.InverseTransformPosition(Hand.HandKeyLocations[FingerTip]);
            PinchGap = FVector::Distance(Hand.HandKeyLocations[FingerTip],Hand.HandKeyLocations[ThumbTip]);
            const double Reach = FVector::DistSquared(Wrist,HeadInOrigin.GetLocation());
            bTracked[Index] = Reach < FMath::Square(130.0) && Reach > FMath::Square(10.0);
            if (auto* Skin = Cast<UHandTrackingComponentPICO>(ParkTrackedHands[Index].Get()); Skin && bTracked[Index])
            {
                bShowSkin = !ParkHandJointOrder[Index].IsEmpty();
                Skin->SetRelativeLocation(Wrist);
                for (int32 Joint : ParkHandJointOrder[Index])
                {
                    const FVector Position = TrackingBasis.InverseTransformPosition(Hand.HandKeyLocations[Joint])-Wrist;
                    const FQuat Rotation = TrackingBasis.InverseTransformRotation(Hand.HandKeyRotations[Joint]);
                    if (Position.ContainsNaN() || Rotation.ContainsNaN() || !Rotation.IsNormalized())
                    {
                        bShowSkin = false;
                        break;
                    }
                    Skin->SetBoneTransformByName(Skin->BoneMappings.FindRef(EHandKeypoint(Joint)),
                        FTransform(Rotation,Position),EBoneSpaces::ComponentSpace);
                }
                if (bShowSkin)
                {
                    Skin->RefreshBoneTransforms();
                }
            }
        }
#endif
        if (UPoseableMeshComponent* Skin = ParkTrackedHands[Index])
        {
            Skin->SetHiddenInGame(!bShowSkin);
        }
        if (UpdateParkPinch(Index,bTracked[Index],PinchGap))
        {
            LastPinch = Index;
        }

        const UMotionControllerComponent* Grip = ParkGripSources[Index];
        const double GripReach = Grip ? FVector::DistSquared(Grip->GetRelativeLocation(),Eye) : 0;
        const bool bController = bWasXR && Grip && Grip->IsTracked() && !bDuplicateGrips
            && GripReach > FMath::Square(12.0) && GripReach < FMath::Square(145.0);
        const FTransform GripPose = bController ? Grip->GetRelativeTransform() : PreviewGripInView(Index)*HeadInOrigin;
        if (UProceduralMeshComponent* Mesh = ParkGripHands[Index])
        {
            const bool bShowGrip = !bShowSkin && (bController || bShowFallback);
            Mesh->SetHiddenInGame(!bShowGrip);
            if (bShowGrip)
            {
                Mesh->SetRelativeTransform(GripPose);
                const bool bPressed = Index == 1 && GetWorld()->GetTimeSeconds()-LastConfirmTime < .18;
                Mesh->SetMeshSectionVisible(1,!bPressed);
                Mesh->SetMeshSectionVisible(2,bPressed);
            }
        }
    }
    if (bEmulator)
    {
        const int32 AimHand = LastPinch != INDEX_NONE ? LastPinch : bTracked[1] ? 1 : 0;
        if (bTracked[AimHand])
        {
            EmulatorHandPoint = AimPoints[AimHand];
            bEmulatorHandAim = true;
        }
    }
    return LastPinch != INDEX_NONE;
}

void AOutdoorParkMode::CheckParkHandPreview()
{
    if (!bCaptureParkHands)
    {
        return;
    }
    const FTransform Original = ViewCamera->GetActorTransform();
    const FTransform Moved(FRotator(0,117,0),Original.GetLocation()+FVector(12000,-4600,100));
    ViewCamera->SetActorTransform(Moved);
    bool bAttached = true;
    for (const UProceduralMeshComponent* Hand : ParkGripHands)
    {
        bAttached &= Hand && !Hand->bHiddenInGame
            && Hand->GetComponentLocation().Equals(Moved.TransformPosition(Hand->GetRelativeLocation()),.03);
    }
    ViewCamera->SetActorTransform(Original);
    const bool bPinchEdges = !UpdateParkPinch(1,true,1.1) && !UpdateParkPinch(1,true,4.0)
        && UpdateParkPinch(1,true,1.1) && !UpdateParkPinch(1,true,1.1) && !UpdateParkPinch(1,false,0)
        && !UpdateParkPinch(1,true,1.1) && !UpdateParkPinch(1,true,3.8) && UpdateParkPinch(1,true,1.1);
    UpdateParkPinch(1,false,0);
    if (!bAttached || !bPinchEdges)
    {
        UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARK HAND PREVIEW FAILED"));
        FPlatformMisc::RequestExitWithStatus(false,1);
        return;
    }
    UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARK HAND ATTACHMENT AND PINCH EDGE SMOKE PASSED"));
}
