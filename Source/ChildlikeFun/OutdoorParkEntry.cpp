#include "OutdoorParkMode.h"
#include "OutdoorParkLayout.h"
#include "SceneryProp.h"

void AOutdoorParkMode::BuildParkEntrance()
{
    constexpr double Gate = OutdoorParkLayout::EntryGateX;
    const auto At = [](double X, double Y, double Z)
    {
        return FVector(Gate+X,Y,Z);
    };
    // Broad arrival court, a clear central passage, and separate ticket windows.
    Box(EColor::Concrete, At(-1290,0,11), {2860,3960,20});
    Box(EColor::Paving, At(-1290,0,22), {2844,3944,3});
    Box(EColor::Concrete, At(248,0,11), {330,1330,20});
    Box(EColor::Paving, At(248,0,23), {315,1320,3});
    const FVector Court[] = {At(-2630,0,0), At(-1510,0,0)};
    const FVector Passage[] = {At(-1510,0,0), At(-480,0,0), At(515,0,0)};
    RegisterParkFootpath(Court, 730);
    RegisterParkFootpath(Passage, 470);
    for (double Side : {-1.0,1.0})
    {
        Box(EColor::Concrete, At(-1320,Side*1980,22), {2580,35,29});
        for (int32 Course = 0; Course < 14; ++Course)
        {
            const double X = -2445+Course*177;
            Box(EColor::Concrete,At(X,Side*525,24),{174,53,2.4});
            Box(EColor::Brick,At(X,Side*552,24.5),{174,9,2.4});
        }
    }
    // Two paved thresholds and their drain grilles mark the transition beneath the canopy.
    for (double X : {-760.0,397.0})
    {
        Box(EColor::Concrete,At(X,0,25),{75,1280,3});
        Box(EColor::Steel,At(X,0,26.2),{12,1245,2});
        for (int32 Bar = -30; Bar <= 30; ++Bar)
        {
            Box(EColor::Concrete,At(X,Bar*20,27.2),{12,3,1});
        }
    }
    for (double X : {-1710.0,-1140.0})
    {
        const FVector DirectionTile = At(X,0,24.4);
        Box(EColor::Concrete,DirectionTile,{150,170,2});
        Box(EColor::Teal,DirectionTile+FVector(-10,0,.7),{66,12,2});
        for (double Side : {-1.0,1.0})
        {
            Box(EColor::Teal,DirectionTile+FVector(19,15*Side,.7),{43,12,2},FRotator(0,Side*-39,0));
        }
    }

    // The entrance canopy uses offset fascia, roof pans, real soffit depth and visible bracing.
    Box(EColor::Teal, At(-37,0,453), {1085,3685,32});
    Box(EColor::Wood, At(-35,0,433), {1045,3630,22});
    for (int32 Bay = -4; Bay <= 4; ++Bay)
    {
        const double Y = Bay*405;
        const double Rise = 172.0 * (1.0 - FMath::Abs(Bay)/4.9);
        RoundedBox(EColor::Teal, At(-555,Y,449+Rise*.48), {83,412,Rise+86});
        Box(EColor::Gold, At(-603,Y,488+Rise), {43,412,17});
        Box(EColor::Cream, At(-604,Y,463+Rise), {18,408,13});
        Tube(EColor::Steel, At(-538,Y,424), At(486,Y,424), 12);
        Disk(EColor::Steel, At(-272,Y,421), 34, 7);
        Disk(EColor::IvoryLight, At(-272,Y,416), 29, 5);
    }
    RoundedBox(EColor::Gold, At(-609,0,555), {63,594,151});
    Sign(At(-645,0,555),TEXT("童年乐园"),FRotator(0,180,0),2.16);
    for (double Y : {-261.0,261.0})
    {
        Form(EForm::Sphere,EColor::IvoryLight,At(-647,Y,555),{13,22,22});
    }

    for (double Side : {-1.0,1.0})
    {
        for (double Row : {-461.0,418.0})
        {
            for (double Y : {629.0,1709.0})
            {
                const FVector Foot = At(Row, Side*Y, 22);
                RoundedBox(EColor::Concrete, Foot+FVector(0,0,36), {142,144,72});
                RoundedBox(EColor::Teal, Foot+FVector(0,0,234), {87,94,360});
                RoundedBox(EColor::Gold, Foot+FVector(0,0,382), {124,125,28});
                Beam(EColor::Steel, Foot+FVector(0,0,338),
                    Foot+FVector(Row < 0 ? 132 : -132,0,405), 14);
            }
        }

        const double Y = Side*1245;
        Box(EColor::Sand, At(-78,Y,176), {402,406,306});
        RoundedBox(EColor::Coral, At(-85,Y,330), {464,454,22});
        RoundedBox(EColor::Wood, At(-287,Y,133), {49,344,13});
        Box(EColor::Steel, At(-283,Y,196), {9,303,106});
        for (double Pane : {-1.0,1.0})
        {
            Box(EColor::Glazing, At(-290,Y+Pane*74,196), {4,137,92});
        }
        Box(EColor::Cream, At(-292,Y,195), {10,7,103});
        Sign(At(-294,Y,286), Side < 0 ? TEXT("出口") : TEXT("游客服务"));
        for (double WindowEdge : {-136.0,136.0})
        {
            Box(EColor::Teal,At(-294,Y+WindowEdge,195),{12,10,105});
        }
        Box(EColor::IvoryLight,At(-312,Y,243),{7,162,5});

        Fence(At(-665,Side*644,23), At(171,Side*644,23), 99);
        Fence(At(-1560,Side*861,23), At(-728,Side*861,23), 99);
        Fence(At(-1560,Side*1510,23), At(-728,Side*1510,23), 99);
        for (double X : {-1530.0,-1250.0,-970.0})
        {
            RoundedBox(EColor::Cream, At(X,Side*1188,25), {12,431,2});
        }
        Sign(At(-747,Side*1040,168), TEXT("排队入口"));

        GardenBed(At(-1980,Side*1500,21), {469,240}, FRotator(0,8*Side,0),
            Side < 0 ? 681 : 782, true);
        GardenBed(At(605,Side*1330,5), {589,329}, FRotator(0,12*Side,0),
            Side < 0 ? 904 : 771, false);
        GardenBed(At(682,Side*874,6),{290,118},FRotator(0,7*Side,0),
            Side < 0 ? 595 : 596,false);
        const FVector Waypost = At(691,Side*743,24);
        Tube(EColor::Teal,Waypost,Waypost+FVector(0,0,192),8);
        Sign(Waypost+FVector(0,0,181),Side < 0 ? TEXT("喷泉广场") : TEXT("游客服务"),
            FRotator(0,Side < 0 ? 170 : -170,0),.78);
        PlaceSceneryProp(ParkRoot, TEXT("/Game/RealScenery/Bench/painted_wooden_bench/StaticMeshes/painted_wooden_bench"),
            At(-1816,Side*1130,25), -90*Side, 1.0f);
        for (double X : {-2400.0,-1740.0})
        {
            PlaceSceneryProp(ParkRoot, TEXT("/Game/RealScenery/LampPost/street_lamp_01/StaticMeshes/street_lamp_01"),
                At(X,Side*1020,21), -90*Side, 1.05f);
        }
    }
}
