#include "OutdoorParkMode.h"
#include "SceneryProp.h"

#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

void AOutdoorParkMode::BuildPirateStationTrim(FVector Center, double Axle)
{
    const auto At = [&](double X,double Y,double Z) { return Center+FVector(X,Y,Z); };

    // The ornament is fixed to the outer bearing housing, outside the swinging frame.
    const FVector Badge = At(-403,0,Axle);
    Tube(EColor::Teal,At(-396,0,Axle),At(-419,0,Axle),223);
    Hoop(EColor::Gold,Badge-FVector(20,0,0),FVector::RightVector,FVector::UpVector,104,10,24);
    Hoop(EColor::Steel,Badge-FVector(23,0,0),FVector::RightVector,FVector::UpVector,79,5.5,24);
    Tube(EColor::Steel,At(-418,0,Axle),At(-439,0,Axle),59);
    Tube(EColor::Gold,At(-438,0,Axle),At(-445,0,Axle),37);
    for (int32 Tooth = 0; Tooth < 12; ++Tooth)
    {
        const double Angle = Tooth*30.0;
        const FQuat Around(FVector::ForwardVector,FMath::DegreesToRadians(Angle));
        const FVector Radial = Around.RotateVector(FVector::UpVector);
        const FVector Tangent = Around.RotateVector(FVector::RightVector);
        RoundedBox(EColor::Gold,Badge-FVector(14,0,0)+Radial*110,{15,24,17},Around.Rotator());
        Tube(EColor::Steel,Badge-FVector(24,0,0)+Radial*64,
            Badge-FVector(24,0,0)+Tangent*10+Radial*87,5.5);
    }
    UMaterialInstanceDynamic* GatePaint = nullptr;
    UMaterialInstanceDynamic* GateTrim = nullptr;
    UMaterialInstanceDynamic* Tread = nullptr;
    auto* Hardware = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/PendulumBoardingHardware"));
    UMaterialInterface* FittingSurface = Hardware ? Hardware : Surface.Get();
    if (FittingSurface)
    {
        GatePaint = UMaterialInstanceDynamic::Create(FittingSurface,this);
        GatePaint->SetVectorParameterValue(TEXT("Tint"),FLinearColor(FColor(49,113,111)));
        GateTrim = UMaterialInstanceDynamic::Create(FittingSurface,this);
        GateTrim->SetVectorParameterValue(TEXT("Tint"),FLinearColor(FColor(214,164,78)));
        Tread = UMaterialInstanceDynamic::Create(FittingSurface,this);
        Tread->SetScalarParameterValue(TEXT("Grip"),1);
        Tread->SetVectorParameterValue(TEXT("Tint"),FLinearColor(FColor(60,69,71)));
        Tread->SetScalarParameterValue(TEXT("Roughness"),.82f);
    }
    const auto Fit = [&](USceneComponent* Parent,FVector Location,FVector Size,UMaterialInterface* Finish)
    {
        if (auto* Part = PlaceSceneryProp(Parent,TEXT("/Engine/BasicShapes/Cube"),Location,0,1))
        {
            Part->SetRelativeScale3D(Size/100);
            Part->SetCastShadow(false);
            if (Finish)
            {
                Part->SetMaterial(0,Finish);
            }
        }
    };
    for (double Side : {-1.0,1.0})
    {
        const FVector Landing = At(-704,Side*127,8);
        RoundedBox(EColor::Concrete,Landing + FVector(0,0,5),{46,46,12});
        Tube(EColor::Teal,Landing+FVector(0,0,9),Landing+FVector(0,0,110),12);
        Tube(EColor::Gold,Landing+FVector(0,0,108),Landing+FVector(0,0,114),16);
        Box(EColor::Gold,At(-711,Side*71,17),{17,91,3});

        const int32 Index = Side < 0 ? 0 : 1;
        auto* Gate = NewObject<USceneComponent>(this);
        Gate->SetupAttachment(ParkRoot);
        Gate->SetRelativeLocation(Landing);
        Gate->RegisterComponent();
        PirateBoardingGates[Index] = Gate;
        for (double Height : {39.0,86.0})
        {
            Fit(Gate,{0,-Side*54,Height},{7,108,6},GatePaint);
        }
        for (double Bar : {17.0,34.0,51.0,68.0,85.0,103.0})
        {
            Fit(Gate,{0,-Side*Bar,63},{5,4,44},GatePaint);
        }
        Fit(Gate,{0,-Side*54,87},{7.5,40,7.5},GateTrim);

        // Positive local X points into the ship. The plate retracts between fixed guides.
        const double DeckX = Side*256;
        auto* Gangway = NewObject<USceneComponent>(this);
        Gangway->SetupAttachment(ParkRoot);
        PirateGangwayDeployed[Index] = At(DeckX,0,189);
        Gangway->SetRelativeLocationAndRotation(PirateGangwayDeployed[Index],FRotator(0,Index == 0 ? 0 : 180,0));
        Gangway->RegisterComponent();
        PirateGangways[Index] = Gangway;
        Fit(Gangway,{19,0,0},{40,82,3.6},Tread);
        Fit(Gangway,{38,0,1.8},{4,82,2.2},GateTrim);
        for (double Y : {-29.0,-15.0,0.0,15.0,29.0})
        {
            Fit(Gangway,{19,Y,2.1},{28,4,1.2},Tread);
        }
        for (double Y : {-43.0,43.0})
        {
            RoundedBox(EColor::Steel,At(DeckX+Side*25,Y,189),{56,5,5});
            for (double X : {6.,43.})
            {
                Disk(EColor::Steel,At(DeckX+Side*X,Y,192),1.7,1.2);
            }
        }

        auto* DeckGate = NewObject<USceneComponent>(this);
        DeckGate->SetupAttachment(PirateHull);
        DeckGate->SetRelativeLocation(At(Side*240,-49,198));
        DeckGate->RegisterComponent();
        PirateDeckGates[Index] = DeckGate;
        for (double Height : {7.0,41.0})
        {
            Fit(DeckGate,{0,48,Height},{6,96,6},GatePaint);
        }
        for (double Y : {4.0,26.0,48.0,70.0,92.0})
        {
            Fit(DeckGate,{0,Y,24},{4.3,4.3,33},GatePaint);
        }
        Fit(DeckGate,{-Side*3,89,36},{9,13,12},GateTrim);
    }

    // A separate status sign lets visitors read the gate state before reaching the steps.
    Tube(EColor::Steel,At(-722,167,15),At(-722,167,217),9);
    RoundedBox(EColor::Concrete,At(-722,167,17),{35,35,15});
    PirateBoardingSign = Sign(At(-730,167,218),TEXT("可以登船"),FRotator(0,180,0),.78);
    PirateBoardingSign->SetTextRenderColor(FColor(211,246,218));

    for (double X : {-466.0,466.0})
    {
        Box(EColor::Steel,At(X,0,189),{5,332,3});
        for (double Y : {-149.0,-103.0,103.0,149.0})
        {
            Disk(EColor::Gold,At(X,Y,192),2.7,3);
        }
    }

    // The planting follows the back of the fence and the outside edge of the exit.
    // Leave the wooden landings, equipment access and the queue approach open.
    GardenBed(At(-1010,-1375,8),{433,206},FRotator(0,-18,0),7651,true);
    GardenBed(At(485,-1390,8),{355,225},FRotator(0,20,0),7657,false);
    GardenBed(At(-630,1250,8),{414,182},FRotator(0,-12,0),7663,true);
    GardenBed(At(545,1340,8),{406,208},FRotator(0,23,0),7669,false);
    GardenBed(At(1325,315,8),{544,173},FRotator(0,76,0),7673,true);

    // The station paving drains into a grated channel along the public exit.
    Box(EColor::Steel,At(-786,925,19),{437,19,4});
    for (int32 Slot = 0; Slot < 27; ++Slot)
    {
        Box(EColor::DarkLeaf,At(-993+Slot*16,925,21.2),{5,13,1.2});
    }
}
