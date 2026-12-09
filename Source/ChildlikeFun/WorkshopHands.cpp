#include "WorkshopGameMode.h"
#include "TransparentGripHand.h"

#include "HeadMountedDisplayFunctionLibrary.h"

#if PLATFORM_ANDROID
#include "PICO_HandTrackingComponent.h"
#include "MotionControllerComponent.h"
#include "UObject/ConstructorHelpers.h"
#endif
#if PLATFORM_ANDROID || WITH_EDITOR
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
struct FHandSection
{
    FVector Center;
    double Width;
    double Thickness;
};

struct FGripMesh
{
    TArray<FVector> Vertices, Normals;
    TArray<FVector2D> UVs;
    TArray<int32> Triangles;

    void AddPart(TConstArrayView<FHandSection> Sections)
    {
        constexpr int32 Sides = 16;
        const int32 Start = Vertices.Num();
        for (int32 Ring = 0; Ring < Sections.Num(); ++Ring)
        {
            const FHandSection& Section = Sections[Ring];
            const FVector Direction = (Sections[FMath::Min(Ring + 1, Sections.Num() - 1)].Center
                - Sections[FMath::Max(0, Ring - 1)].Center).GetSafeNormal();
            const FVector Across = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal();
            const FVector Up = FVector::CrossProduct(Direction, Across);
            for (int32 Side = 0; Side < Sides; ++Side)
            {
                double Sin, Cos;
                FMath::SinCos(&Sin, &Cos, UE_DOUBLE_TWO_PI * Side / Sides);
                Vertices.Add(Section.Center + Across * (Section.Width * Cos) + Up * (Section.Thickness * Sin));
                Normals.Add((Across * (Section.Thickness * Cos) + Up * (Section.Width * Sin)).GetSafeNormal());
                UVs.Emplace(double(Side) / Sides, double(Ring) / (Sections.Num() - 1));
                if (Ring + 1 < Sections.Num())
                {
                    const int32 A = Start + Ring * Sides + Side;
                    const int32 B = Start + Ring * Sides + (Side + 1) % Sides;
                    Triangles.Append({A, A + Sides, B, B, A + Sides, B + Sides});
                }
            }
        }
    }
};
}
#endif

void AWorkshopPawn::CreatePicoHands()
{
#if PLATFORM_ANDROID
    UHandTrackingComponentPICO* Left = CreateDefaultSubobject<UHandTrackingComponentPICO>(TEXT("PICOHand_Left"));
    UHandTrackingComponentPICO* Right = CreateDefaultSubobject<UHandTrackingComponentPICO>(TEXT("PICOHand_Right"));
    Left->SkeletonMeshType = EHandTypePICO::HandLeft;
    Right->SkeletonMeshType = EHandTypePICO::HandRight;
    HandModels[0] = Left;
    HandModels[1] = Right;
    EmulatorAimSource = CreateDefaultSubobject<UMotionControllerComponent>(TEXT("EmulatorMouseAim"));
    EmulatorAimSource->SetupAttachment(GetRootComponent());
    EmulatorAimSource->SetTrackingMotionSource(FName(TEXT("RightAim")));
    const FName GripComponents[] = {FName(TEXT("LeftHandGrip")), FName(TEXT("RightHandGrip"))};
    const FName GripPoses[] = {FName(TEXT("LeftGrip")), FName(TEXT("RightGrip"))};
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Surface(TEXT("/Game/Materials/HandSurface.HandSurface"));
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(HandModels); ++Index)
    {
        UMotionControllerComponent* Grip = CreateDefaultSubobject<UMotionControllerComponent>(GripComponents[Index]);
        Grip->SetupAttachment(GetRootComponent());
        Grip->SetTrackingMotionSource(GripPoses[Index]);
        HandGripSources[Index] = Grip;

        UHandTrackingComponentPICO* Hand = Index == 0 ? Left : Right;
        Hand->SetupAttachment(GetRootComponent());
        Hand->SetHiddenInGame(true);
        Hand->PrimaryComponentTick.bStartWithTickEnabled = false;
        Hand->ApplyLocationToEveryBone = true;
        Hand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Hand->SetCastShadow(false);
        if (Surface.Succeeded())
        {
            Hand->SetMaterial(0, Surface.Object);
        }
    }
#endif
}

FVector TransparentGripPinchOffset(int32 Index)
{
    return FVector(10.6, Index == 0 ? 2.4 : -2.4, -0.9);
}

UProceduralMeshComponent* BuildTransparentGripHand(USceneComponent* Parent, int32 Index)
{
#if PLATFORM_ANDROID || WITH_EDITOR
    UMaterialInterface* Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/HandSurface.HandSurface"));
    const double Inner = Index == 0 ? 1.0 : -1.0;
    FGripMesh PalmAndFingers, OpenPinch, ClosedPinch;
    const FHandSection Palm[] = {
        {{-2.4, 0, 0}, 0.06, 0.06}, {{-1.75, 0, 0}, 1.8, 0.93}, {{0, 0, 0}, 2.25, 1.18},
        {{2.8, 0, 0}, 3.18, 1.35}, {{5.6, 0, 0}, 3.39, 1.28}, {{7.1, 0, 0}, 2.8, 0.93},
        {{7.9, 0, -0.03}, 1.35, 0.52}, {{8.2, 0, -0.03}, 0.06, 0.06}
    };
    const FHandSection Thumb[] = {
        {{2.2, Inner * 2.1, -0.2}, 0.65, 0.64}, {{3.65, Inner * 3.93, -0.37}, 1.0, 0.83},
        {{5.65, Inner * 4.64, -0.69}, 0.88, 0.76}, {{7.0, Inner * 4.28, -1.12}, 0.73, 0.63},
        {{7.75, Inner * 3.87, -1.59}, 0.52, 0.45}, {{8.04, Inner * 3.66, -1.75}, 0.06, 0.06}
    };
    const FVector Pinch = TransparentGripPinchOffset(Index);
    const FHandSection PinchingThumb[] = {
        Thumb[0], Thumb[1], {{5.65, Inner * 4.50, -0.62}, 0.88, 0.76},
        {{7.3, Inner * 3.7, -0.87}, 0.73, 0.63},
        {Pinch + FVector(-1.22, Inner * 0.44, -0.45), 0.52, 0.45},
        {Pinch + FVector(-0.66, 0, -0.44), 0.06, 0.06}
    };
    PalmAndFingers.AddPart(Palm);
    OpenPinch.AddPart(Thumb);
    ClosedPinch.AddPart(PinchingThumb);
    const double Spacing[] = {2.38, 0.73, -0.93, -2.44};
    const double Lengths[] = {6.1, 7.45, 6.8, 5.4};
    const double Radii[] = {0.79, 0.81, 0.72, 0.57};
    for (int32 Finger = 0; Finger < UE_ARRAY_COUNT(Spacing); ++Finger)
    {
        const double Y = Spacing[Finger] * Inner;
        const double Length = Lengths[Finger];
        const double Radius = Radii[Finger];
        const FHandSection FingerSections[] = {
            {{6.15, Y * 0.94, -0.1}, Radius * 0.92, Radius * 0.85},
            {{7.37, Y, 0.0}, Radius, Radius * 0.90},
            {{6.8 + Length * 0.43, Y * 1.14, -0.3}, Radius * 0.92, Radius * 0.79},
            {{6.8 + Length * 0.76, Y * 1.18, -1.23}, Radius * 0.80, Radius * 0.72},
            {{6.8 + Length * 0.93, Y * 1.16, -2.30}, Radius * 0.67, Radius * 0.61},
            {{6.8 + Length, Y * 1.15, -2.58}, 0.06, 0.06}
        };
        if (Finger != 0)
        {
            PalmAndFingers.AddPart(FingerSections);
            continue;
        }
        const FHandSection PinchingIndex[] = {
            FingerSections[0], FingerSections[1], {{9.65, Y, 0.35}, 0.72, 0.64},
            {{11.12, Y, 0.85}, 0.63, 0.57},
            {Pinch + FVector(1.13, 0, 1.08), 0.49, 0.42},
            {Pinch + FVector(0.68, 0, 0.64), 0.06, 0.06}
        };
        OpenPinch.AddPart(FingerSections);
        ClosedPinch.AddPart(PinchingIndex);
    }

    UProceduralMeshComponent* Hand = NewObject<UProceduralMeshComponent>(Parent->GetOwner());
    Hand->SetupAttachment(Parent);
    Hand->SetCastShadow(false);
    Hand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Hand->SetHiddenInGame(true);
    const FGripMesh* Meshes[] = {&PalmAndFingers, &OpenPinch, &ClosedPinch};
    for (int32 Section = 0; Section < UE_ARRAY_COUNT(Meshes); ++Section)
    {
        const FGripMesh& Mesh = *Meshes[Section];
        Hand->CreateMeshSection_LinearColor(Section, Mesh.Vertices, Mesh.Triangles, Mesh.Normals, Mesh.UVs, {}, {}, false);
        Hand->SetMaterial(Section, Surface);
    }
    Hand->SetMeshSectionVisible(2, false);
    Hand->RegisterComponent();
    return Hand;
#else
    return nullptr;
#endif
}

void AWorkshopPawn::BuildControllerHands()
{
#if PLATFORM_ANDROID || WITH_EDITOR
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(ControllerHands); ++Index)
    {
        ControllerHands[Index] = BuildTransparentGripHand(GetRootComponent(),Index);
    }
#endif
}

void AWorkshopPawn::ReadHands()
{
    FXRHandTrackingState Left, Right;
    UHeadMountedDisplayFunctionLibrary::GetHandTrackingState(this, EXRSpaceType::UnrealWorldSpace, EControllerHand::Left, Left);
    UHeadMountedDisplayFunctionLibrary::GetHandTrackingState(this, EXRSpaceType::UnrealWorldSpace, EControllerHand::Right, Right);
    constexpr int32 Wrist = int32(EHandKeypoint::Wrist);
    if (Left.bValid && Right.bValid && Left.HandKeyLocations.IsValidIndex(Wrist)
        && Right.HandKeyLocations.IsValidIndex(Wrist) && Left.HandKeyLocations[Wrist].Equals(Right.HandKeyLocations[Wrist], 0.5))
    {
        // Some simulated hand streams use one placeholder wrist for both hands.
        Left.bValid = Right.bValid = false;
    }
    ReadHand(0, Left);
    ReadHand(1, Right);
}

void AWorkshopPawn::ReadHand(int32 Index, const FXRHandTrackingState& Data)
{
    FHand& Hand = Hands[Index];
    constexpr int32 Thumb = int32(EHandKeypoint::ThumbTip);
    constexpr int32 Finger = int32(EHandKeypoint::IndexTip);
    constexpr int32 Wrist = int32(EHandKeypoint::Wrist);
    constexpr int32 MiddleBase = int32(EHandKeypoint::MiddleProximal);
    constexpr int32 MiddleJoint = int32(EHandKeypoint::MiddleIntermediate);

    const bool bPreviouslyTracked = Hand.bTracked;
    Hand.bTracked = !bSimulatingHands && Data.bValid && Data.TrackingStatus == ETrackingStatus::Tracked
        && Data.HandKeyLocations.IsValidIndex(Finger) && Data.HandKeyLocations.IsValidIndex(Thumb)
        && Data.HandKeyRotations.IsValidIndex(Wrist);
#if PLATFORM_ANDROID
    if (UPoseableMeshComponent* Model = HandModels[Index])
    {
        if (Hand.bTracked != bPreviouslyTracked)
        {
            Model->SetComponentTickEnabled(Hand.bTracked);
        }

        const bool bInside = !RoomViewBounds.IsValid || (Hand.bTracked
            && RoomViewBounds.IsInsideOrOn(Data.HandKeyLocations[Finger]) && RoomViewBounds.IsInsideOrOn(Data.HandKeyLocations[Thumb]));
        Model->SetHiddenInGame(!Hand.bTracked || !bInside);
    }
    FTransform GripPose;
    const bool bShowGrip = !Hand.bTracked && GetControllerGripPose(Index, GripPose)
        && (!RoomViewBounds.IsValid || RoomViewBounds.IsInsideOrOn(GripPose.TransformPositionNoScale(IndexTipOffset(Index))));
    if (UProceduralMeshComponent* HandMesh = ControllerHands[Index])
    {
        HandMesh->SetHiddenInGame(!bShowGrip);
        if (bShowGrip)
        {
            HandMesh->SetWorldTransform(GripPose);
            const bool bClosed = IsControllerPinching(Index);
            if (HandMesh->IsMeshSectionVisible(2) != bClosed)
            {
                HandMesh->SetMeshSectionVisible(1, !bClosed);
                HandMesh->SetMeshSectionVisible(2, bClosed);
            }
            if (!bLoggedGripHands)
            {
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE HAND MODEL: OpenXR grip pose"));
                bLoggedGripHands = true;
            }
        }
    }
#endif
    if (!Hand.bTracked)
    {
        Hand.bPinching = false;
        return;
    }

    if (!bLoggedHandTracking)
    {
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE HAND JOINTS TRACKED"));
        bLoggedHandTracking = true;
    }
    Hand.IndexTip = Data.HandKeyLocations[Finger];
    Hand.ThumbTip = Data.HandKeyLocations[Thumb];
    Hand.Pinch = (Hand.IndexTip + Hand.ThumbTip) * 0.5;
    Hand.bPinching = FVector::DistSquared(Hand.IndexTip, Hand.ThumbTip) < FMath::Square(Hand.bPinching ? 3.6 : 2.55);
    Hand.Wrist = Data.HandKeyRotations[Wrist];
    Hand.MiddleAxis = FVector::ZeroVector;
    if (Data.HandKeyLocations.IsValidIndex(MiddleBase) && Data.HandKeyLocations.IsValidIndex(MiddleJoint))
    {
        const FVector Base = Data.HandKeyLocations[MiddleBase];
        const FVector Middle = Data.HandKeyLocations[MiddleJoint];
        Hand.MiddleKnuckle = FMath::Lerp(Base, Middle, 0.64);
        Hand.MiddleAxis = (Middle - Base).GetSafeNormal();
    }
}
