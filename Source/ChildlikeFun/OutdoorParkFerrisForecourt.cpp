#include "OutdoorParkMode.h"
#include "OutdoorParkLayout.h"
#include "SceneryProp.h"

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
