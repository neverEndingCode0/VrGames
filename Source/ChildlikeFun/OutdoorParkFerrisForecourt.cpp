#include "OutdoorParkMode.h"
#include "OutdoorParkLayout.h"
#include "SceneryProp.h"
#include "Components/SpotLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

void AOutdoorParkMode::BuildFerrisForecourt(FVector Center)
{
    const auto At = [&](double X, double Y, double Z) { return Center + FVector(X,Y,Z); };

    // Waiting below the wheel takes place on the south side of the forecourt.
    Box(EColor::Concrete, At(-2010,-111,9), {1370,2110,18});
    Box(EColor::Paving, At(-2010,-111,19), {1364,2104,3});
    Box(EColor::Paving, At(-1150,-249,20), {365,342,4});
    Box(EColor::Paving, At(-1210,691,20), {326,379,4});
    Box(EColor::Concrete, At(-2010,-1153,21), {1355,31,32});
    Box(EColor::Concrete, At(-2010,935,21), {1355,31,32});
    for (double X : {-2560.0,-2480.0,-2400.0,-2320.0})
    {
        Box(EColor::Cream, At(X,-553,21.5), {8,163,1.5});
    }

    for (bool bEntry : {true, false})
    {
        TArray<FVector> Axis;
        for (const FVector& Offset : (bEntry
            ? TConstArrayView<FVector>(OutdoorParkLayout::FerrisEntryPath)
            : TConstArrayView<FVector>(OutdoorParkLayout::FerrisExitPath)))
        {
            Axis.Add(Center + Offset);
        }
        RegisterParkFootpath(Axis, bEntry ? 70 : 102);
    }

    const FVector QueueRoof = At(-1858,-630,309);
    Box(EColor::Teal, QueueRoof, {1087,765,19});
    Box(EColor::Wood, QueueRoof - FVector(0,0,13), {1059,738,12});
    for (double Side : {-1.0,1.0})
    {
        Box(EColor::Gold, QueueRoof + FVector(0,Side*386,4), {1101,19,17});
        for (double X : {-2350.0,-1870.0,-1370.0})
        {
            const FVector Foot = At(X,-630+Side*363,21);
            RoundedBox(EColor::Concrete, Foot + FVector(0,0,21), {43,48,42});
            Box(EColor::Teal, Foot + FVector(0,0,151), {21,21,240});
            Beam(EColor::Teal, Foot + FVector(0,0,226),
                Foot + FVector(0,-Side*110,273), 11);
        }
    }
    for (double X : {-2275.0,-2020.0,-1765.0,-1510.0})
    {
        Beam(EColor::Steel, At(X,-1002,292), At(X,-258,292), 13);
        Disk(EColor::Steel, At(X,-503,282), 21, 11);
        Disk(EColor::IvoryLight, At(X,-503,275), 16, 6);
    }

    FixtureLight(At(-2020,-503,262), 250, 390);
    FixtureLight(At(-1510,-503,262), 250, 390);

    Fence(At(-2360,-961,21), At(-1330,-961,21), 100);
    Fence(At(-1330,-961,21), At(-1330,-499,21), 100);
    Fence(At(-2143,-732,21), At(-1575,-732,21), 100);
    Fence(At(-2129,-499,21), At(-1510,-499,21), 100);
    Fence(At(-2129,-278,21), At(-1561,-278,21), 100);
    for (double X : {-2160.0,-2010.0,-1860.0,-1710.0,-1560.0})
    {
        Box(EColor::Cream, At(X,-853,21.5), {50,9,1.6});
    }

    // The service window and the exit walk face the central plaza.
    RoundedBox(EColor::Concrete, At(-1740,245,32), {374,366,43});
    Box(EColor::Sand, At(-1740,245,149), {353,349,198});
    RoundedBox(EColor::Coral, At(-1740,245,260), {412,408,28});
    Box(EColor::Steel, At(-1921,245,172), {12,226,93});
    for (double Y : {194.0,296.0})
    {
        Box(EColor::Glazing, At(-1928,Y,171), {6,96,81});
    }
    Box(EColor::Wood, At(-1935,245,121), {37,242,13});
    Sign(At(-1935,247,245), TEXT("游客服务"));
    Fence(At(-1410,543,21), At(-2070,543,21), 98);
    Fence(At(-1410,836,21), At(-2070,836,21), 98);
    Sign(At(-1520,906,182), TEXT("出口"), FRotator(0,-21,0));

    const TCHAR* Bench = TEXT("/Game/RealScenery/Bench/painted_wooden_bench/StaticMeshes/painted_wooden_bench");
    const TCHAR* Lamp = TEXT("/Game/RealScenery/LampPost/street_lamp_01/StaticMeshes/street_lamp_01");
    for (double X : {-2310.0,-1610.0})
    {
        GardenBed(At(X,1240,9), {290,235}, FRotator(0,12,0), 163+int32(-X), true);
        PlaceSceneryProp(ParkRoot, Bench, At(X,1020,22), -90, 1.08f);
        PlaceSceneryProp(ParkRoot, Lamp, At(X-165,958,19), 90, .93f);
    }
    GardenBed(At(-2010,-1420,9), {522,211}, FRotator(0,-12,0), 545, true);
    RestShelter(At(-2805,134,11), FRotator(0,90,0));

    Sign(At(-2547,-763,210), TEXT("摩天轮"));
    Sign(At(-2332,-847,173), TEXT("排队入口"));
    const FVector Entry = At(-1128,-400,164);
    Box(EColor::Steel, Entry - FVector(0,0,66), {11,11,131});
    RideEntranceLabels[2] = Sign(Entry, TEXT("登上座舱"), FRotator(0,164,0));
}

void AOutdoorParkMode::BuildFerrisStation(FVector Center)
{
    const auto At = [&](double X,double Y,double Z) { return Center+FVector(X,Y,Z); };
    constexpr double DeckTop = 113;
    static constexpr double HalfCanopy = 1070;
    static constexpr double Eave = 405;
    static constexpr double Ridge = 583;
    const auto RoofZ = [](double Y)
    {
        return FMath::Lerp(Ridge,Eave,FMath::Abs(Y)/HalfCanopy);
    };

    Box(EColor::Paving,At(-1132,0,14.5),{660,2140,29});
    Sign(At(-1090,64,337),TEXT("摩天轮"));
    for (const double Side : {-1.,1.})
    {
        const double Rim = Side*HalfCanopy;
        const FVector Profile(0,Rim,Eave-Ridge);
        const FRotator Slope = FRotationMatrix::MakeFromXY(FVector::ForwardVector,Profile).Rotator();
        for (int32 Panel = 0; Panel < 14; ++Panel)
        {
            const double X = -1049+54*Panel;
            Box(EColor::Coral,At(X,Rim*.5,RoofZ(Rim*.5)),{53.7,Profile.Size()+8,12},Slope);
            Beam(EColor::Brick,At(X+26.3,2*Side,Ridge+8),At(X+26.3,Rim,Eave+8),3.6);
        }
        Beam(EColor::Steel,At(-1084,Rim,Eave-11),At(-310,Rim,Eave-11),18);
        Tube(EColor::Steel,At(-1048,Rim,Eave-14),At(-1048,Rim,Eave-63),9);
        Tube(EColor::Steel,At(-1048,Rim,Eave-63),At(-1048,Rim-Side*45,327),9);
        Tube(EColor::Steel,At(-1048,Rim-Side*45,327),At(-1048,Rim-Side*45,49),9);
        for (double X : {-1048.,-697.,-346.})
        {
            const FVector Foot = At(X,Rim-Side*45,22);
            RoundedBox(EColor::Concrete,Foot+FVector(0,0,18),{54,57,36});
            Box(EColor::Teal,Foot+FVector(0,0,192),{23,29,359});
            Beam(EColor::Teal,At(X,0,Ridge-20),At(X,Rim,Eave-16),18);
            Beam(EColor::Steel,At(X,Rim-Side*45,338),At(X,Rim-Side*182,423),9.5);
        }
        for (double Y : {325.,716.})
        {
            Beam(EColor::Teal,At(-1082,Y*Side,RoofZ(Y)-16),At(-315,Y*Side,RoofZ(Y)-16),13);
        }
    }
    Beam(EColor::Steel,At(-1086,0,Ridge+10),At(-308,0,Ridge+10),17);
    for (double Y : {-746.,0.,746.})
    {
        Tube(EColor::Steel,At(-697,Y,RoofZ(Y)-22),At(-697,Y,405),8.5);
        Disk(EColor::Steel,At(-697,Y,401),32,15);
        Disk(EColor::IvoryLight,At(-697,Y,392),26,5);
        auto* Downlight = NewObject<USpotLightComponent>(this);
        Downlight->SetupAttachment(ParkRoot);
        Downlight->SetRelativeLocationAndRotation(At(-697,Y,380),FRotator(-90,0,0));
        Downlight->SetMobility(EComponentMobility::Movable);
        Downlight->SetIntensityUnits(ELightUnits::Lumens);
        Downlight->SetIntensity(365);
        Downlight->SetAttenuationRadius(500);
        Downlight->SetInnerConeAngle(26);
        Downlight->SetOuterConeAngle(55);
        Downlight->SetLightColor(FLinearColor(FColor(255,240,219)));
        Downlight->SetCastShadows(false);
        Downlight->RegisterComponent();
    }

    const FVector From = At(-1030,-235,29);
    const FVector To = At(-478,-235,DeckTop);
    const FRotator Ramp = (To-From).Rotation();
    const FVector SurfaceNormal = Ramp.RotateVector(FVector::UpVector);
    Box(EColor::Concrete,(From+To)*.5-SurfaceNormal*14,{(To-From).Size()+4,438,28},Ramp);
    Box(EColor::FerrisFloor,(From+To)*.5+SurfaceNormal*.5,{(To-From).Size()+4,428,2},Ramp);
    for (double Side : {-1.,1.})
    {
        const FVector Edge(0,Side*208,86);
        Tube(EColor::Teal,From+Edge,To+Edge,7);
        const FVector MidRail(0,Edge.Y,43);
        Tube(EColor::Steel,From+MidRail,To+MidRail,4.8);
        for (int32 Post = 0; Post <= 5; ++Post)
        {
            const FVector Foot = FMath::Lerp(From,To,Post/5.0)+FVector(0,Edge.Y,0);
            Disk(EColor::Steel,Foot+FVector(0,0,2.4),11,4.3);
            Tube(EColor::Steel,Foot,Foot+FVector(0,0,90),5.5);
        }
        Fence(At(-470,Side*630,DeckTop),At(-48,Side*630,DeckTop),92);
        for (int32 Step = 0; Step < 5; ++Step)
        {
            const double Z = FMath::Lerp(29.0,DeckTop,(Step+1)/5.0);
            const double X = -690+44*Step;
            RoundedBox(EColor::Concrete,At(X,Side*413,Z*.5),{44.5,192,Z});
            Box(EColor::FerrisFloor,At(X,Side*413,Z+.65),{44,189,1.3});
            Box(EColor::Gold,At(X-19,Side*413,Z+1.4),{5,188,1.2});
        }
    }
    Box(EColor::Concrete,At(-270,0,56),{424,1260,112});
    Box(EColor::FerrisFloor,At(-270,0,112.3),{424,1254,2});
    for (int32 Section = -6; Section <= 6; ++Section)
    {
        const double Y = Section*87.;
        Box(EColor::Steel,At(-482,Y,62),{7,82,78});
        Box(EColor::Teal,At(-486,Y,62),{3,2.9,72});
    }
    Box(EColor::Gold,At(-203,0,114.8),{8,1244,1.3});
    for (double X : {-244.,-229.})
    {
        Box(EColor::Steel,At(X,0,114),{3.5,207,1.8});
    }
    Fence(At(-208,-628,DeckTop),At(-208,-107,DeckTop),95);
    Fence(At(-208,107,DeckTop),At(-208,628,DeckTop),95);
    Sign(At(-1033,691,186),TEXT("出口"));
    Fence(At(-1040,503,28),At(-568,503,28),95);
    Fence(At(-1040,884,28),At(-568,884,28),95);

    UMaterialInstanceDynamic* Paint = Surface ? UMaterialInstanceDynamic::Create(Surface,this) : nullptr;
    if (Paint)
    {
        Paint->SetVectorParameterValue(TEXT("Tint"),FLinearColor(FColor(187,151,72)));
        Paint->SetScalarParameterValue(TEXT("Roughness"),.64f);
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(FerrisPlatformGates); ++Index)
    {
        const double Side = Index == 0 ? -1. : 1.;
        const FVector Socket = At(-208,Side*105,DeckTop);
        RoundedBox(EColor::Steel,Socket+FVector(0,0,53),{22,18,107});
        auto* Gate = NewObject<USceneComponent>(this);
        Gate->SetupAttachment(ParkRoot);
        Gate->SetRelativeLocation(Socket);
        Gate->RegisterComponent();
        FerrisPlatformGates[Index] = Gate;
        const auto Rail = [&](FVector Position,FVector Size)
        {
            if (auto* Mesh = PlaceSceneryProp(Gate,TEXT("/Engine/BasicShapes/Cube"),Position,0,1))
            {
                Mesh->SetRelativeScale3D(Size*.01);
                if (Paint)
                {
                    Mesh->SetMaterial(0,Paint);
                }
            }
        };
        for (const double Z : {23.,93.})
        {
            Rail({0,-Side*49,Z},{6,98,5});
        }
        for (const double Y : {13.,32.,51.,70.,93.})
        {
            Rail({0,-Side*Y,58},{3.9,3.9,69});
        }
    }
    const FVector Status = At(-246,-168,258);
    Tube(EColor::Steel,Status-FVector(0,0,58),Status,8);
    FerrisPlatformStatus = Sign(Status,TEXT("可以登舱"),FRotator(0,180,0),.81);
    FerrisPlatformStatus->SetTextRenderColor(FColor(211,246,218));
}

void AOutdoorParkMode::PositionFerrisPlatformGates()
{
    const bool bReady = FerrisTime < 0;
    if (FerrisPlatformStatus && bFerrisPlatformReady != bReady)
    {
        FerrisPlatformStatus->SetText(FText::FromString(bReady ? TEXT("可以登舱") : TEXT("暂停登舱")));
        FerrisPlatformStatus->SetTextRenderColor(bReady ? FColor(211,246,218) : FColor(255,206,131));
    }
    bFerrisPlatformReady = bReady;
    if (FMath::IsNearlyEqual(FerrisGateOpen,FerrisDoorOpen))
    {
        return;
    }
    FerrisGateOpen = FerrisDoorOpen;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(FerrisPlatformGates); ++Index)
    {
        if (auto* Gate = FerrisPlatformGates[Index].Get())
        {
            const double Side = Index == 0 ? -1. : 1.;
            Gate->SetRelativeRotation(FRotator(0,Side*90*FerrisGateOpen,0));
        }
    }
}
