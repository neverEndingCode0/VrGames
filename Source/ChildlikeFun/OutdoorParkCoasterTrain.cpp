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
        bool bMetal;
    };
    const FFinish Finishes[] = {
        {TEXT("Shell"),{.028f,.143f,.153f},.36f,false},
        {TEXT("Enamel"),{.43f,.067f,.036f},.37f,false},
        {TEXT("Ivory"),{.80f,.61f,.37f},.44f,false},
        {TEXT("Frame"),{.046f,.053f,.062f},.58f,false},
        {TEXT("Hardware"),{.39f,.42f,.45f},.33f,true},
        {TEXT("Grip"),{.45f,.48f,.51f},.30f,true},
        {TEXT("Rubber"),{.026f,.030f,.033f},.81f,false},
        {TEXT("Cushion"),{.135f,.056f,.039f},.69f,false}
    };
    TMap<FName,UMaterialInstanceDynamic*> TrainFinishes;
    for (const FFinish& Finish : Finishes)
    {
        UMaterialInterface* Parent = Finish.bMetal && SteelSurface ? SteelSurface.Get() : Surface.Get();
        if (Parent)
        {
            auto* Material = UMaterialInstanceDynamic::Create(Parent,this);
            Material->SetVectorParameterValue(TEXT("Tint"),Finish.Color);
            Material->SetScalarParameterValue(TEXT("Roughness"),Finish.Roughness);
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
