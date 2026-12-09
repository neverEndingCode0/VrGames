#include "OutdoorParkMode.h"
#include "SceneryProp.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"

namespace
{
constexpr TCHAR BenchMesh[] = TEXT("/Game/RealScenery/Bench/painted_wooden_bench/StaticMeshes/painted_wooden_bench");
constexpr TCHAR LampMesh[] = TEXT("/Game/RealScenery/LampPost/street_lamp_01/StaticMeshes/street_lamp_01");
}

void AOutdoorParkMode::BuildParadeTheatre(FVector Road, FRotator AcrossRoad)
{
    const auto At = [&](double Depth, double Along, double Rise = 0.0)
    {
        return Road + AcrossRoad.RotateVector(FVector(Depth,Along,Rise));
    };
    const FRotator Facing(0,AcrossRoad.Yaw+180,0);
    Box(EColor::Paving,At(1035,0,16),{2360,4260,22},AcrossRoad);
    Box(EColor::Brick,At(2040,0,28),{30,4090,7},AcrossRoad);
    const FVector Promenade[] = {At(0,0),At(870,0),At(1280,0)};
    RegisterParkFootpath(Promenade,375);
    for (double Depth : {610.0,1130.0,1660.0})
    {
        const FVector Court[] = {At(Depth,-1905),At(Depth,1905)};
        RegisterParkFootpath(Court,300);
    }
    const FVector LeftEdge[] = {At(600,-1840),At(1660,-1840)};
    const FVector RightEdge[] = {At(600,1840),At(1660,1840)};
    RegisterParkFootpath(LeftEdge,185);
    RegisterParkFootpath(RightEdge,185);

    // The raised stage sits beyond the public apron. Its roof projects over the open front.
    RoundedBox(EColor::Concrete,At(2230,0,75),{1070,3180,135},AcrossRoad);
    Box(EColor::Wood,At(2145,0,144),{986,2980,16},AcrossRoad);
    for (int32 Step = 0; Step < 3; ++Step)
    {
        Box(EColor::Concrete,At(1680+Step*44,0,39+Step*32),{84,640,30},AcrossRoad);
    }
    Box(EColor::Brick,At(2670,0,486),{66,3100,680},AcrossRoad);
    Box(EColor::Cream,At(2335,0,848),{890,3380,125},AcrossRoad);
    RoundedBox(EColor::Teal,At(2260,0,965),{1130,3520,91},AcrossRoad);
    Box(EColor::Coral,At(1703,0,936),{31,3480,51},AcrossRoad);
    Box(EColor::Cream,At(1669,0,860),{39,3360,31},AcrossRoad);
    Box(EColor::Gold,At(1690,0,895),{51,740,61},AcrossRoad);
    Sign(At(1657,0,895),TEXT("演艺广场"),Facing,1.35);

    for (double Side : {-1.0,1.0})
    {
        for (double Depth : {1760.0,2560.0})
        {
            RoundedBox(EColor::Concrete,At(Depth,Side*1500,177),{136,136,90},AcrossRoad);
            Box(EColor::Brick,At(Depth,Side*1500,483),{92,92,585},AcrossRoad);
            RoundedBox(EColor::Cream,At(Depth,Side*1500,790),{128,128,59},AcrossRoad);
        }
        Box(EColor::Teal,At(2230,Side*1510,384),{850,33,375},AcrossRoad);
        for (int32 Rail = 0; Rail < 12; ++Rail)
        {
            Box(EColor::Wood,At(1835+Rail*65,Side*1478,396),{14,23,392},AcrossRoad);
        }
        GardenBed(At(1105,Side*2140,9),{669,215},Facing,Side<0 ? 2201 : 2142,true);
        const FVector Pause[] = {At(680,Side*1160),At(1450,Side*1160)};
        for (const FVector& Seat : Pause)
        {
            PlaceSceneryProp(ParkRoot,BenchMesh,Seat+FVector(0,0,29),Facing.Yaw,1.06f);
        }
        PlaceSceneryProp(ParkRoot,LampMesh,At(490,Side*1720,26),Facing.Yaw,1.12f);
        FixtureLight(At(1910,Side*970,670),750,640);
    }
    for (int32 Slat = -16; Slat <= 16; ++Slat)
    {
        Box(Slat%4 == 0 ? EColor::Gold : EColor::Wood,At(2612,Slat*75,462),
            {18,Slat%4 == 0 ? 16.0 : 39.0,578},AcrossRoad);
    }
    const FVector Switch = At(850,410);
    Box(EColor::Concrete,Switch+FVector(0,0,56),{66,72,99},AcrossRoad);
    ParadeTheatreLabel = Sign(Switch+FVector(0,0,145),TEXT("点亮舞台"),Facing,.92);

    for (int32 Bay = -5; Bay <= 5; ++Bay)
    {
        const FVector Lamp = At(1750,Bay*282,815);
        Disk(EColor::Steel,Lamp,20,17);
        Form(EForm::Sphere,EColor::IvoryLight,Lamp-FVector(0,0,15),{29,29,17});
    }
    for (int32 Bay = -3; Bay <= 3; ++Bay)
    {
        const FVector Fixture = At(2550,Bay*398,177);
        RoundedBox(EColor::Steel,Fixture,{69,81,52},AcrossRoad);
        auto* Wash = NewObject<UPointLightComponent>(this);
        Wash->SetupAttachment(ParkRoot);
        Wash->SetRelativeLocation(Fixture+FVector(0,0,34));
        Wash->SetMobility(EComponentMobility::Movable);
        Wash->SetIntensityUnits(ELightUnits::Lumens);
        Wash->SetAttenuationRadius(670);
        Wash->SetCastShadows(false);
        Wash->SetIntensity(0);
        Wash->RegisterComponent();
        ParadeTheatreLights.Add(Wash);
    }
    const FVector Rosette = At(2576,0,517);
    const FVector Across = AcrossRoad.RotateVector(FVector::RightVector);
    Hoop(EColor::Gold,Rosette,Across,FVector::UpVector,130,13,30);
    Hoop(EColor::Gold,Rosette,Across,FVector::UpVector,89,8,24);
    for (int32 Ray = 0; Ray < 12; ++Ray)
    {
        const double Angle = UE_DOUBLE_TWO_PI*Ray/12;
        const FVector Radial = Across*FMath::Cos(Angle) + FVector::UpVector*FMath::Sin(Angle);
        Beam(EColor::Gold,Rosette+Radial*28,Rosette+Radial*126,8);
        Form(EForm::Sphere,EColor::IvoryLight,Rosette+Radial*130,{14,14,14});
    }
}

void AOutdoorParkMode::StartParadeTheatre()
{
    ParadeTheatreTime = 0;
    ParadeTheatreLabel->SetText(FText::FromString(TEXT("灯光演出")));
}

void AOutdoorParkMode::UpdateParadeTheatre(float DeltaSeconds)
{
    ParadeTheatreTime += DeltaSeconds;
    constexpr double Duration = 16;
    const double Envelope = FMath::SmoothStep(0.0,1.1,ParadeTheatreTime)
        * (1-FMath::SmoothStep(Duration-2,Duration,ParadeTheatreTime));
    for (int32 Index = 0; Index < ParadeTheatreLights.Num(); ++Index)
    {
        const double Phase = .68*ParadeTheatreTime-.64*Index;
        const double Pulse = .5+.5*FMath::Cos(Phase);
        const auto Tint = FLinearColor::LerpUsingHSV(FLinearColor(.10,.73,1.0),FLinearColor(1.0,.35,.07),
            .5+.5*FMath::Sin(Phase*.78));
        ParadeTheatreLights[Index]->SetLightColor(Tint);
        ParadeTheatreLights[Index]->SetIntensity(Envelope*(180+1230*Pulse*Pulse));
    }
    if (ParadeTheatreTime >= Duration)
    {
        ParadeTheatreTime = -1;
        ParadeTheatreLabel->SetText(FText::FromString(TEXT("点亮舞台")));
    }
}

void AOutdoorParkMode::BuildParadeWaterGarden(FVector Road, FRotator AcrossRoad)
{
    const auto At = [&](double Depth, double Along, double Rise = 0.0)
    {
        return Road + AcrossRoad.RotateVector(FVector(Depth,Along,Rise));
    };
    const FRotator Facing(0,AcrossRoad.Yaw+180,0);
    Box(EColor::Paving,At(1260,0,16),{2750,4680,22},AcrossRoad);
    const FVector Front[] = {At(525,-2025),At(525,2025)};
    const FVector Back[] = {At(2360,-1600),At(2360,1600)};
    const FVector Entrance[] = {At(0,0),At(525,0)};
    RegisterParkFootpath(Front,240);
    RegisterParkFootpath(Back,215);
    RegisterParkFootpath(Entrance,225);
    for (double Side : {-1.0,1.0})
    {
        const FVector Circuit[] = {At(0,Side*1710),At(525,Side*1710),At(1430,Side*1720),At(2360,Side*1600)};
        RegisterParkFootpath(Circuit,220);
        RoundedBox(EColor::Concrete,At(853,Side*1732,177),{83,88,314},AcrossRoad);
        RoundedBox(EColor::Sand,At(853,Side*1732,331),{129,130,24},AcrossRoad);
        Form(EForm::Sphere,EColor::IvoryLight,At(853,Side*1732,362),{46,46,52});
        GardenBed(At(1450,Side*2130,19),{554,158},AcrossRoad,Side<0 ? 2571 : 2512,true);
        PlaceSceneryProp(ParkRoot,BenchMesh,At(2320,Side*970,29),Facing.Yaw,1.04f);
        Fence(At(850,Side*1390,26),At(1855,Side*1390,26),87);
    }

    RoundedBox(EColor::Concrete,At(1460,0,48),{1350,2690,61},AcrossRoad);
    Box(EColor::Water,At(1460,0,82),{1280,2558,5},AcrossRoad);
    for (double Edge : {799.0,2121.0})
    {
        RoundedBox(EColor::Cream,At(Edge,0,88),{55,2695,17},AcrossRoad);
    }
    for (double Side : {-1.0,1.0})
    {
        RoundedBox(EColor::Cream,At(1460,Side*1325,88),{1350,54,17},AcrossRoad);
    }
    for (double Offset : {-836.0,836.0})
    {
        Disk(EColor::Concrete,At(1460,Offset,88),101,27);
        Disk(EColor::Sand,At(1460,Offset,136),59,68);
        Disk(EColor::Teal,At(1460,Offset,176),108,18);
        Disk(EColor::Gold,At(1460,Offset,191),25,24);
    }
    BuildFountain(At(1460,0,4),false);
    const FVector Post = At(459,590);
    RoundedBox(EColor::Concrete,Post+FVector(0,0,68),{80,80,115},AcrossRoad);
    Sign(Post+FVector(0,0,154),TEXT("水景花园"),Facing,1.02);
}
