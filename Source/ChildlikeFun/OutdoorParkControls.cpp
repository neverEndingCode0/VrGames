#include "OutdoorParkMode.h"

#include "Camera/CameraActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/PlayerController.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"

FLinearColor AOutdoorParkMode::RideControlColor(bool bPrimary, bool bFocused)
{
    if (bFocused)
    {
        return FLinearColor(.065f,.29f,.248f);
    }
    return bPrimary ? FLinearColor(.027f,.133f,.119f) : FLinearColor(.026f,.048f,.068f);
}

UStaticMeshComponent* AOutdoorParkMode::CreateControlBacking(UTextRenderComponent* Label, double Width, bool bPrimary)
{
    const auto AddPlate = [&](FVector Location, FVector Size, FLinearColor Color)
    {
        auto* Plate = NewObject<UStaticMeshComponent>(this);
        Plate->SetupAttachment(Label);
        Plate->SetStaticMesh(Forms[int32(EForm::Rounded)]);
        Plate->SetRelativeLocation(Location);
        Plate->SetRelativeScale3D(Size/100);
        if (LightSurface)
        {
            auto* Material = UMaterialInstanceDynamic::Create(LightSurface,Plate);
            Material->SetVectorParameterValue(TEXT("Tint"),Color);
            Plate->SetMaterial(0,Material);
        }
        Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Plate->SetCastShadow(false);
        Plate->RegisterComponent();
        return Plate;
    };
    UStaticMeshComponent* Backing = AddPlate(FVector(-1.15,0,0),FVector(1.5,Width,17),
        RideControlColor(bPrimary,false));
    if (bPrimary)
    {
        AddPlate(FVector(-.31,0,-6.9),FVector(.42,Width*.66,.65),FLinearColor(.46f,.34f,.16f));
    }
    return Backing;
}

bool AOutdoorParkMode::IsRideInProgress() const
{
    return bCoasterActive || ActiveSwing != INDEX_NONE || FerrisTime >= 0 || bBumperDriving
        || bFlightChairSeated || FlumeTime >= 0 || CarouselTime >= 0 || TowerTime >= 0;
}

void AOutdoorParkMode::SetRideHintAvailable(bool bAvailable)
{
    bRideHintAvailable = bAvailable;
    if (RideHint)
    {
        RideHint->SetVisibility(bAvailable && (!bRideControlsCompact || RideControlsSeconds > 0),true);
    }
}

void AOutdoorParkMode::PositionRideControls()
{
    if (!ReturnLabel || !RideHint)
    {
        return;
    }
    const FRotator Heading = ViewCamera->GetActorRotation();
    const FVector Eye = ViewCamera->GetActorLocation()+FVector(0,0,bWasXR ? ControlEyeHeight : 0);
    const FRotator Facing = (-Heading.Vector()).Rotation();
    const bool bMounted = bCoasterSeated || ActiveSwing != INDEX_NONE || FerrisTime >= 0
        || bBumperDriving || bFlightChairSeated || bFlumeRiding || CarouselMountedHorse != INDEX_NONE;
    const bool bLower = IsRideInProgress() || (SelectedView == 0 && bAwayFromParkDirectory);
    const double Scale = bMounted ? .45 : bLower ? .78 : 1;
    const double Drop = bLower ? -78 : bMounted ? -29 : -46;
    const double ReturnSide = CarouselMountedHorse != INDEX_NONE ? 60 : -62;
    ReturnLabel->SetWorldLocationAndRotation(Eye+Heading.RotateVector(FVector(145,ReturnSide,Drop)*Scale),Facing);
    RideHint->SetWorldLocationAndRotation(Eye+Heading.RotateVector(FVector(145,36,Drop)*Scale),Facing);
    ReturnLabel->SetWorldScale3D(FVector(Scale));
    RideHint->SetWorldScale3D(FVector(Scale));
}

void AOutdoorParkMode::UpdateRideControlVisibility(bool bCompact, bool bReveal, double DeltaSeconds)
{
    if (!ReturnLabel || !RideHint)
    {
        return;
    }
    if (bCompact != bRideControlsCompact)
    {
        bRideControlsCompact = bCompact;
        RideControlsSeconds = bCompact ? 2.5 : 0;
        PositionRideControls();
    }
    if (bCompact)
    {
        RideControlsSeconds = bReveal ? 1.35 : FMath::Max(0.0,RideControlsSeconds-DeltaSeconds);
    }
    const bool bShowReturn = !bCompact || RideControlsSeconds > 0;
    const bool bReleaseWindow = TowerTime >= 8 && TowerTime < 12;
    if (ReturnLabel->IsVisible() != bShowReturn)
    {
        ReturnLabel->SetVisibility(bShowReturn,true);
    }
    const bool bShowAction = bRideHintAvailable && (bShowReturn || bReleaseWindow);
    if (RideHint->IsVisible() != bShowAction)
    {
        RideHint->SetVisibility(bShowAction,true);
    }
}

void AOutdoorParkMode::UpdateRideControls(APlayerController* PC, float DeltaSeconds)
{
    const bool bCompact = IsRideInProgress() || (SelectedView == 0 && bAwayFromParkDirectory);
    bool bReveal = false;
    if (bCompact && bWasXR)
    {
        FVector Eye;
        FRotator Head;
        UHeadMountedDisplayFunctionLibrary::GetOrientationAndPosition(Head,Eye);
        bReveal = Head.Vector().Z < -.31;
    }
    if (bCompact && (!bWasXR || (bEmulator && bMouseAim)))
    {
        int32 Width = 0, Height = 0;
        float MouseX, MouseY;
        PC->GetViewportSize(Width,Height);
        bReveal |= Height > 0 && PC->GetMousePosition(MouseX,MouseY) && MouseY > Height*.72;
    }
    UpdateRideControlVisibility(bCompact,bReveal,DeltaSeconds);
}
