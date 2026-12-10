#include "OutdoorParkMode.h"
#include "SceneryProp.h"
#include "Camera/CameraActor.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

void AOutdoorParkMode::BuildCoasterTrain(double TrackStartX, FVector Station)
{
    constexpr TCHAR BodyAsset[] = TEXT("/Game/RealScenery/CoasterTrain/CoasterTrainBody");
    constexpr TCHAR RestraintAsset[] = TEXT("/Game/RealScenery/CoasterTrain/CoasterRestraint");
    struct FFinish
    {
        const TCHAR* Slot;
        FLinearColor Color;
        float Roughness;
        float Metallic;
        float Grain;
    };
    const FFinish Finishes[] = {
        {TEXT("Shell"),{.020f,.103f,.110f},.47f,0,.09f},
        {TEXT("Enamel"),{.286f,.065f,.031f},.49f,0,.08f},
        {TEXT("Ivory"),{.58f,.43f,.23f},.47f,0,.07f},
        {TEXT("Frame"),{.034f,.043f,.049f},.55f,0,.16f},
        {TEXT("Hardware"),{.235f,.26f,.28f},.49f,.80f,.08f},
        {TEXT("Grip"),{.18f,.195f,.21f},.54f,.84f,.13f},
        {TEXT("Rubber"),{.024f,.027f,.03f},.83f,0,.20f},
        {TEXT("Cushion"),{.043f,.038f,.032f},.74f,0,.20f},
        {TEXT("Guard"),{.31f,.082f,.022f},.67f,0,.19f},
        {TEXT("Tread"),{.044f,.050f,.052f},.78f,0,.21f}
    };
    UMaterialInterface* TrainSurface = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/RealScenery/CoasterTrain/M_CoasterFinish.M_CoasterFinish"));
    TMap<FName,UMaterialInstanceDynamic*> TrainFinishes;
    for (const FFinish& Finish : Finishes)
    {
        UMaterialInterface* Parent = TrainSurface;
        if (!Parent)
        {
            Parent = Finish.Metallic > 0 && SteelSurface ? SteelSurface.Get() : Surface.Get();
        }
        if (Parent)
        {
            auto* Material = UMaterialInstanceDynamic::Create(Parent,this);
            Material->SetVectorParameterValue(TEXT("Tint"),Finish.Color);
            Material->SetScalarParameterValue(TEXT("Roughness"),Finish.Roughness);
            if (TrainSurface)
            {
                Material->SetScalarParameterValue(TEXT("Metallic"),Finish.Metallic);
                Material->SetScalarParameterValue(TEXT("Grain"),Finish.Grain);
            }
            TrainFinishes.Add(FName(Finish.Slot),Material);
        }
    }
    const auto ApplyPaint = [&](UStaticMeshComponent* Part)
    {
        const TArray<FName> Slots = Part->GetMaterialSlotNames();
        for (int32 Index = 0; Index < Slots.Num(); ++Index)
        {
            if (UMaterialInstanceDynamic* const* Material = TrainFinishes.Find(Slots[Index]))
            {
                Part->SetMaterial(Index,*Material);
            }
        }
    };
    for (int32 Row = 0; Row < UE_ARRAY_COUNT(CoasterCars); ++Row)
    {
        FCoasterCar& Car = CoasterCars[Row];
        Car.StartDistance = Station.X-410+Row*213-TrackStartX;
        Car.RestFrame = SampleCoaster(Car.StartDistance);
        Car.Body = PlaceSceneryProp(ParkRoot,BodyAsset,Car.RestFrame.GetLocation(),Car.RestFrame.Rotator().Yaw,1);
        if (!Car.Body)
        {
            continue;
        }
        Car.Body->SetRelativeTransform(Car.RestFrame);
        ApplyPaint(Car.Body);
        for (double Across : {-66.0,0.0,66.0})
        {
            auto* Restraint = PlaceSceneryProp(Car.Body,RestraintAsset,FVector(-36,Across,118.5),0,1);
            if (Restraint)
            {
                ApplyPaint(Restraint);
                Car.Restraints.Add(Restraint);
            }
        }
    }
    SetCoasterRestraintAngle(CoasterRestraintOpen);
}

void AOutdoorParkMode::SetCoasterRestraintAngle(double Angle)
{
    CoasterRestraintAngle = Angle;
    for (const FCoasterCar& Car : CoasterCars)
    {
        for (UStaticMeshComponent* Restraint : Car.Restraints)
        {
            Restraint->SetRelativeRotation(FRotator(Angle,0,0));
        }
    }
}

void AOutdoorParkMode::SeatCoaster()
{
    bCoasterSeated = true;
    RideHint->SetText(FText::FromString(TEXT("扣好安全杠")));
    ReturnLabel->SetText(FText::FromString(TEXT("离开座位")));
    FollowCoaster();
}

void AOutdoorParkMode::StartCoaster()
{
    bCoasterActive = true;
    RideHint->SetText(FText::FromString(TEXT("捏合点亮星轨")));
    SetRideHintAvailable(false);
    ReturnLabel->SetText(FText::FromString(TEXT("返回站台")));
    UpdateCoaster(0);
}

void AOutdoorParkMode::FollowCoaster()
{
    const FCoasterCar& Lead = CoasterCars[UE_ARRAY_COUNT(CoasterCars)-1];
    const FTransform Frame = SampleCoaster(Lead.StartDistance+CoasterDistance);
    const FVector Eye = Frame.TransformPosition(FVector(CoasterSeatX,0,CoasterSeatHeight));
    const FRotator RailHeading = Frame.Rotator();
    const double DesktopPitch = bCoasterActive ? FMath::Clamp(RailHeading.Pitch,-12.0,12.0) : -9.0;
    const FRotator Heading(bWasXR ? 0 : DesktopPitch,RailHeading.Yaw,0);
    ViewCamera->SetActorLocationAndRotation(Eye-FVector(0,0,bWasXR ? ControlEyeHeight : 0),Heading);
    PositionRideControls();
}
