#include "OutdoorParkMode.h"
#include "SceneryProp.h"

void AOutdoorParkMode::BuildFlumeBoardwalk(FVector Center)
{
    const auto At = [&](double X, double Y, double Z) { return Center + FVector(X,Y,Z); };

    Box(EColor::Concrete, At(-2120,-183,10), {504,1640,20});
    for (int32 Plank = 0; Plank < 59; ++Plank)
    {
        const double Y = -996 + 28*Plank;
        RoundedBox(EColor::Wood, At(-2120,Y,22), {504,27.2,4});
        if (Plank % 7 == 0)
        {
            for (double X : {-2337.0,-1915.0})
            {
                Disk(EColor::Steel, At(X,Y,24.6), 1.5, 1.2);
            }
        }
    }
    for (const FVector2D Rail : {FVector2D(-1000,-83), FVector2D(115,626)})
    {
        Fence(At(-1870,Rail.X,24), At(-1870,Rail.Y,24), 104);
        Tube(EColor::Wood, At(-1870,Rail.X,132), At(-1870,Rail.Y,132), 12);
    }
    // The boarding ramp and landing line up alongside the stopped boat.
    Box(EColor::Concrete, At(-1730,16,53), {290,197,106});
    for (int32 Plank = 0; Plank < 12; ++Plank)
    {
        RoundedBox(EColor::Wood, At(-1877+Plank*28,16,108), {27,191,7});
    }
    for (double Y : {-77.0,109.0})
    {
        Tube(EColor::Teal, At(-1925,Y,59), At(-1580,Y,196), 6);
        Tube(EColor::Steel, At(-1598,Y,111), At(-1598,Y,198), 8);
    }
    const FVector Transfer = At(-1871,16,101) - At(-2018,16,24);
    const FVector Slope = (At(-2018,16,24) + At(-1871,16,101))*.5;
    Box(EColor::Concrete,Slope,{Transfer.Size()+9,183,14},Transfer.Rotation());
    Box(EColor::Gold,At(-1558,16,113),{8,185,4});

    Fence(At(-2350,614,24), At(-1870,614,24), 104);
    const FVector Walk[] = {At(-2400,-605,0), At(-2180,-622,0), At(-2130,-320,0), At(-2120,443,0)};
    RegisterParkFootpath(Walk, 138);
    FlumeDockRampStart = At(-2018,16,0);
    const FVector DockPath[] = {At(-2110,16,0), FlumeDockRampStart, At(-1641,16,0)};
    RegisterParkFootpath(DockPath, 61);
    Box(EColor::Steel,At(-1589,110,165),{10,10,114});
    FlumeDockBoardSign = Sign(At(-1587,100,221),TEXT("乘坐"),FRotator(0,205,0),.62);

    // Benches face the water with space to pass along the rail.
    for (double Y : {-70.0,414.0})
    {
        PlaceSceneryProp(ParkRoot, TEXT("/Game/RealScenery/Bench/painted_wooden_bench/StaticMeshes/painted_wooden_bench"),
            At(-2318,Y,24), 90, .92f);
        const FVector Post = At(-2363,Y-145,7);
        PlaceSceneryProp(ParkRoot, TEXT("/Game/RealScenery/LampPost/street_lamp_01/StaticMeshes/street_lamp_01"),
            Post, 90, .86f);
    }
    GardenBed(At(-2180,-1360,8), {396,166}, FRotator(0,19,0), 1107, true);
    RestShelter(At(-2760,124,8), FRotator(0,-90,0));
    const FRotator Face(0,180,0);
    RideEntranceLabels[3] = Sign(At(-2010,155,162), TEXT("放船"), Face, .74);
    FlumeBoardSign = Sign(At(-2005,-286,162), TEXT("乘坐"), Face, .74);
    for (double Y : {-286.0,155.0})
    {
        Box(EColor::Steel, At(-2005,Y,84), {12,12,151});
    }
}


double AOutdoorParkMode::FlumeDockRiseAt(FVector Location) const
{
    const FVector Offset = Location - FlumeDockRampStart;
    if (FMath::Abs(Offset.Y) > 82 || Offset.X < 0 || Offset.X > 441)
    {
        return 0;
    }
    return FMath::Min(Offset.X/147,1.0)*77;
}
