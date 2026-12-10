#include "OutdoorParkMode.h"
#include "SceneryProp.h"

#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

void AOutdoorParkMode::BuildFlightChairStation(FVector Center)
{
    auto* Paint = Surface ? UMaterialInstanceDynamic::Create(Surface,this) : nullptr;
    if (Paint)
    {
        Paint->SetVectorParameterValue(TEXT("Tint"),FLinearColor(FColor(186,143,72)));
        Paint->SetScalarParameterValue(TEXT("Roughness"),.64f);
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(ChairBoardingGates); ++Index)
    {
        const double Side = Index == 0 ? -1.0 : 1.0;
        const FVector Foot = Center+FVector(-1314,Side*154,89);
        RoundedBox(EColor::Steel,Foot+FVector(0,0,48),{19,19,105});
        auto* Gate = NewObject<USceneComponent>(this);
        Gate->SetupAttachment(ParkRoot);
        Gate->SetRelativeLocation(Foot);
        Gate->RegisterComponent();
        ChairBoardingGates[Index] = Gate;
        const auto Rail = [&](FVector Position,FVector Scale)
        {
            if (auto* Part = PlaceSceneryProp(Gate,TEXT("/Engine/BasicShapes/Cube"),Position,0,1))
            {
                Part->SetRelativeScale3D(Scale);
                if (Paint)
                {
                    Part->SetMaterial(0,Paint);
                }
            }
        };
        for (double Z : {26.0,83.0})
        {
            Rail({0,-Side*74,Z},{.06,1.47,.06});
        }
        for (int32 Bar = 0; Bar < 6; ++Bar)
        {
            Rail({0,-Side*(13+Bar*25),54.5},{.035,.035,.58});
        }
    }

    for (int32 Plank = 0; Plank < 10; ++Plank)
    {
        const double X = -1320+Plank*31;
        RoundedBox(EColor::CoasterGrip,Center+FVector(X,0,89),{29.6,306,5});
        for (double Side : {-1.0,1.0})
        {
            Box(EColor::Gold,Center+FVector(X,Side*145,92),{22,6,1.3});
        }
    }
    for (int32 Seat = 0; Seat < 16; ++Seat)
    {
        const double A = Seat*UE_DOUBLE_TWO_PI/16;
        const FVector Forward(FMath::Cos(A),FMath::Sin(A),0);
        const FVector Across(-Forward.Y,Forward.X,0);
        const FRotator Heading = Forward.Rotation();
        for (double Side : {-1.,1.})
        {
            Box(EColor::Sand,Center+Forward*681+Across*(61*Side)+FVector(0,0,84),{89,3,1},Heading);
        }
    }
    // Continue the marked lane from the bridge to the nearest seat.
    for (int32 Plank = 0; Plank < 10; ++Plank)
    {
        const double X = -1032+Plank*31;
        RoundedBox(EColor::Concrete,Center+FVector(X,0,87),{29.9,238,8});
        if (Plank < 9)
        {
            Box(EColor::Gold,Center+FVector(X,0,91.4),{17,8,1.5});
        }
    }
    const FVector Status = Center+FVector(-1415,-248,198);
    Tube(EColor::Steel,Status-FVector(0,0,181),Status,10);
    ChairBoardingStatus = Sign(Status,TEXT("可以登车"),FRotator(0,180,0),.78);
    ChairBoardingStatus->SetTextRenderColor(FColor(211,246,218));
    PositionFlightChairGates(1);

    const FVector Entrance = Center+FVector(-1438,228,214);
    Tube(EColor::Teal,Entrance-FVector(0,0,187),Entrance,9);
    RideEntranceLabels[6] = Sign(Entrance,TEXT("乘坐飞椅"),FRotator(0,180,0),.90);
}

void AOutdoorParkMode::PositionFlightChairGates(double OpenAmount)
{
    const bool bReady = OpenAmount >= .99;
    if (ChairBoardingStatus && bChairBoarding != bReady)
    {
        ChairBoardingStatus->SetText(FText::FromString(bReady ? TEXT("可以登车") : TEXT("暂停登车")));
        ChairBoardingStatus->SetTextRenderColor(bReady ? FColor(211,246,218) : FColor(255,206,131));
    }
    bChairBoarding = bReady;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(ChairBoardingGates); ++Index)
    {
        if (auto* Gate = ChairBoardingGates[Index].Get())
        {
            const double Side = Index == 0 ? -1 : 1;
            Gate->SetRelativeRotation(FRotator(0,Side*90*OpenAmount,0));
        }
    }
}
