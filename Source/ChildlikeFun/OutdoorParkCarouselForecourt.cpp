#include "OutdoorParkMode.h"
#include "OutdoorParkLayout.h"
#include "SceneryProp.h"

void AOutdoorParkMode::BuildCarouselForecourt(FVector Center)
{
    const auto At = [&](double X, double Y, double Z) { return Center + FVector(X,Y,Z); };
    // The waiting court widens by the lower gate and leaves a path around the ride.
    Box(EColor::Concrete,At(-1370,-62,9),{1087,1830,19});
    Box(EColor::Paving,At(-1370,-62,19),{1080,1824,3});
    for (double Y : {-792.0,684.0})
    {
        Box(EColor::Brick,At(-1380,Y,22),{1050,12,3});
    }
    for (double Side : {-1.0,1.0})
    {
        for (int32 Row = 0; Row < 5; ++Row)
        {
            const FVector Edge = At(-1850+Row*177,Side*336-78,23);
            Box(EColor::Cream,Edge,{58,11,2});
        }
        const FVector Bench = At(-1380,Side*780,22);
        PlaceSceneryProp(ParkRoot,TEXT("/Game/RealScenery/Bench/painted_wooden_bench/StaticMeshes/painted_wooden_bench"),
            Bench,Side>0 ? 90 : -90,1.02f);
        GardenBed(At(-1475,Side*1042,9),{389,142},FRotator(0,Side*12,0),Side<0 ? 397 : 581,true);
    }

    const FVector Arrive[] = {At(-1580,-295,0),At(-1410,-295,0),At(-1200,-240,0),At(-1060,-143,0)};
    RegisterParkFootpath(Arrive,112);
    const FVector UpperAccess[] = {At(-1410,-295,0),At(-1390,0,0),At(-1200,126,0)};
    RegisterParkFootpath(UpperAccess,112);
    Fence(At(-1575,-440,22),At(-1060,-440,22),89);
    Fence(At(-1390,365,22),At(-1110,365,22),89);
    const FRotator Front(0,180,0);
    RideEntranceLabels[5] = Sign(At(-1290,-510,163),TEXT("旋转木马"),Front,.82);
    Box(EColor::Wood,At(-1290,-509,84),{14,14,142});
    const TCHAR* Titles[] = {TEXT("一层乘坐"),TEXT("二层乘坐")};
    for (int32 Deck = 0; Deck < 2; ++Deck)
    {
        const FVector Post = Deck == 0 ? At(-1098,-301,77) : At(-1220,40,77);
        RoundedBox(EColor::Teal,Post,{11,13,130});
        CarouselBoardSigns[Deck] = Sign(Post + FVector(0,0,94), Titles[Deck], Front,.76);
    }

    // Stationary switchback stair reaches the upper platform across a short gated landing.
    constexpr double StairWidth = 128;
    for (int32 Flight = 0; Flight < 2; ++Flight)
    {
        const double Y = Flight == 0 ? 1119 : 940;
        const double Begin = Flight == 0 ? 601 : -442;
        const double Direction = Flight == 0 ? -1 : 1;
        const double Base = Flight == 0 ? 22 : 327;
        for (int32 Step = 0; Step < 13; ++Step)
        {
            const double X = Begin+Direction*(Step+.5)*75;
            Box(EColor::Concrete,At(X,Y,Base+Step*23.5+10),{76,StairWidth,20});
        }
        for (double Side : {-1.0,1.0})
        {
            const double Edge = Y+Side*(StairWidth/2-8);
            const FVector A = At(Begin,Edge,Base+95);
            const FVector B = At(Begin+Direction*975,Edge,Base+400);
            Tube(EColor::Steel,A,B,7);
            Tube(EColor::Teal,A-FVector(0,0,33),B-FVector(0,0,33),6);
            for (double P : {0.0,.25,.50,.75,1.0})
            {
                const FVector Top = FMath::Lerp(A,B,P);
                Tube(EColor::Teal,Top-FVector(0,0,97),Top,6);
            }
        }
    }
    Box(EColor::Concrete,At(-430,1030,321),{172,313,18});
    Box(EColor::Wood,At(531,708,627),{184,482,23});
    for (double X : {-474.0,515.0})
    {
        for (double Y : {916.0,1132.0})
        {
            Tube(EColor::Teal,At(X,Y,22),At(X,Y,X<0 ? 324 : 617),17);
        }
    }
    Fence(At(438,909,640),At(438,467,640),90);
    Fence(At(625,909,640),At(625,467,640),90);

    const FVector Approach[] = {
        At(-1580,-295,0),At(-1820,278,0),At(-1945,877,0),At(-1840,1320,0),
        At(-1110,1390,0),At(-305,1386,0),At(579,1281,0),At(601,1119,0)
    };
    RegisterParkFootpath(Approach,89);
    for (int32 Index = 0; Index+1 < UE_ARRAY_COUNT(Approach); ++Index)
    {
        const FVector Delta = Approach[Index+1]-Approach[Index];
        Box(EColor::Paving,(Approach[Index+1]+Approach[Index])*.5+FVector(0,0,11),
            {Delta.Size()+21,210,21},Delta.Rotation());
    }
    TArray<FVector> Steps;
    for (const FVector& Step : OutdoorParkLayout::CarouselStairs)
    {
        Steps.Add(At(Step.X,Step.Y,0));
    }
    RegisterParkFootpath(Steps,43);
    CarouselUpperGateSign = Sign(At(529,518,774),TEXT("二层乘坐"),FRotator(0,90,0),.68);
    Box(EColor::Teal,At(602,516,697),{11,11,122});
}


double AOutdoorParkMode::CarouselWalkRiseAt(FVector Location) const
{
    const FVector Center = CarouselDrive->GetComponentLocation();
    Location = FVector(Location.X-Center.X,Location.Y-Center.Y,0);
    const auto& Stairs = OutdoorParkLayout::CarouselStairs;
    double Best = FMath::Square(48.0);
    double Height = 0;
    for (int32 Index = 1; Index < UE_ARRAY_COUNT(Stairs); ++Index)
    {
        const FVector From(Stairs[Index-1].X,Stairs[Index-1].Y,0);
        const FVector To(Stairs[Index].X,Stairs[Index].Y,0);
        const FVector Axis = To-From;
        const double T = FMath::Clamp(FVector::DotProduct(Location-From,Axis) / Axis.SizeSquared(),0.0,1.0);
        const double Separation = FVector::DistSquared2D(Location,From+Axis*T);
        if (Separation <= Best)
        {
            Best = Separation;
            Height = FMath::Lerp(Stairs[Index-1].Z,Stairs[Index].Z,T);
        }
    }
    return Height;
}
