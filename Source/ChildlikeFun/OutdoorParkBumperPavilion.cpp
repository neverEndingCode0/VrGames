#include "OutdoorParkMode.h"
#include "OutdoorParkLayout.h"
#include "SceneryProp.h"
#include "ProceduralMeshComponent.h"

void AOutdoorParkMode::BuildBumperPavilion(FVector Center)
{
    const auto At = [&](double X, double Y, double Z) { return Center + FVector(X,Y,Z); };
    constexpr double HalfSpan = 1285;
    const auto RoofHeight = [=](double Y)
    {
        return 524 + 211*(1-FMath::Square(Y/HalfSpan));
    };
    const FRotator Front(0,180,0);

    // One masked panel gives the collector shoes a continuous contact plane.
    if (auto* Material = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/BumperContactGrid")))
    {
        constexpr double GridZ = OutdoorParkLayout::BumperContactGridZ;
        const TArray<FVector> Points = {
            At(-730,-1144,GridZ),At(-730,1144,GridZ),
            At(730,1144,GridZ),At(730,-1144,GridZ)
        };
        const TArray<int32> Indices = {0,1,2,0,2,3};
        const TArray<FVector> Normals = {FVector::UpVector,FVector::UpVector,FVector::UpVector,FVector::UpVector};
        const TArray<FVector2D> UV = {{0,0},{0,22.88},{14.6,22.88},{14.6,0}};
        auto* Grid = NewObject<UProceduralMeshComponent>(this);
        Grid->SetupAttachment(ParkRoot);
        Grid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Grid->SetCastShadow(false);
        Grid->CreateMeshSection_LinearColor(0,Points,Indices,Normals,UV,{},{},false);
        Grid->SetMaterial(0,Material);
        Grid->RegisterComponent();
    }

    // The shallow steel vault and its glazed gable leave the loading side open.
    for (int32 Panel = 0; Panel < 24; ++Panel)
    {
        const double A = -HalfSpan + 2*HalfSpan*Panel/24;
        const double B = -HalfSpan + 2*HalfSpan*(Panel+1)/24;
        const double Y = (A+B)*.5;
        const double Z = (RoofHeight(A)+RoofHeight(B))*.5;
        const FVector Slope = At(0,B,RoofHeight(B))-At(0,A,RoofHeight(A));
        const FRotator Roll(0,0,-FMath::RadiansToDegrees(FMath::Atan2(Slope.Z,Slope.Y)));
        Box(Panel%6 == 0 ? EColor::Blue : EColor::Teal, At(0,Y,Z), {1862,Slope.Size()+3,20}, Roll);
        for (double X : {-920.0, 920.0})
        {
            RoundedBox(EColor::Gold, At(X,Y,Z-16), {28,Slope.Size()+5,12}, Roll);
            Beam(EColor::Steel,At(X,A,RoofHeight(A)-39),At(X,B,RoofHeight(B)-39),16);
        }
        Tube(EColor::Cream,At(-921,A,RoofHeight(A)+3),At(921,A,RoofHeight(A)+3),5);
    }
    for (double X : {-846.0,-436.0,0.0,436.0,846.0})
    {
        for (double Side : {-1.0,1.0})
        {
            const FVector Foot = At(X,Side*1196,22);
            RoundedBox(EColor::Concrete,Foot + FVector(0,0,38),{108,87,76});
            RoundedBox(EColor::Teal,Foot + FVector(0,0,266),{47,57,468});
            Beam(EColor::Steel, Foot + FVector(0,0,398), Foot + FVector(0,-Side*248,494), 18);
            Beam(EColor::Steel,At(X,Side*1235,514),At(X,Side*736,618),18);
            Beam(EColor::Steel,At(X,Side*736,618),At(X,0,692),18);
        }
        Tube(EColor::Steel,At(X,-1235,509),At(X,1235,509),11);
        for (double Y : {-748.0,0.0,748.0})
        {
            Tube(EColor::Steel,At(X,Y,521),At(X,Y,RoofHeight(Y)-33),7);
        }
    }

    for (double Y : {-1038.0,-746.0,-454.0,-162.0,130.0,422.0,714.0,1006.0})
    {
        Box(EColor::Cream,At(894,Y,151),{28,280,261});
        Box(EColor::Teal,At(876,Y,76),{15,285,110});
        Box(EColor::Glazing,At(883,Y,372),{8,271,145});
        for (double Post : {-137.0,0.0,137.0})
        {
            Box(EColor::Steel,At(883,Y+Post,372),{20,9,161});
        }
        for (double Z : {290.0,452.0})
        {
            Box(EColor::Teal,At(887,Y,Z),{31,286,12});
        }
    }

    // Broad access canopy and a deep marquee with inset block lettering.
    Box(EColor::Teal,At(-1110,0,494),{420,2501,34});
    Box(EColor::Blue,At(-1325,0,505),{31,2540,88});
    Box(EColor::Cream,At(-1342,0,463),{17,2530,13});
    Box(EColor::Gold,At(-1343,0,551),{24,2540,14});
    RoundedBox(EColor::Gold,At(-1347,0,544),{44,624,127});
    RoundedBox(EColor::Teal,At(-1373,0,544),{25,576,99});
    Sign(At(-1393,0,543),TEXT("碰碰车"),Front,2.05);
    for (int32 Lamp = -19; Lamp <= 19; ++Lamp)
    {
        if (FMath::Abs(Lamp) > 6)
        {
            Form(EForm::Sphere, EColor::IvoryLight, At(-1359,Lamp*64,495), {9,13,13});
        }
    }
    for (double Y : {-1118.0,-510.0,510.0,1118.0})
    {
        Tube(EColor::Teal,At(-1250,Y,18),At(-1250,Y,481),13);
        for (double Side : {-1.0,1.0})
        {
            Beam(EColor::Steel, At(-1250,Y,413), At(-1250,Y+Side*91,477), 7);
        }
    }

    // Separate approach and exit keep the vehicle perimeter fenced during a ride.
    Box(EColor::Concrete,At(-1390,-161,11),{718,2154,20});
    Box(EColor::Paving,At(-1390,-161,21),{700,2146,3});
    for (const bool bEntry : {true,false})
    {
        TArray<FVector> WorldPath;
        for (const FVector& Point : (bEntry ? TConstArrayView<FVector>(OutdoorParkLayout::BumperEntryPath)
            : TConstArrayView<FVector>(OutdoorParkLayout::BumperExitPath)))
        {
            WorldPath.Add(Center+Point);
        }
        RegisterParkFootpath(WorldPath,bEntry ? 80 : 103);
    }
    Fence(At(-1650,-1006,23),At(-971,-1006,23),103);
    Fence(At(-1346,-762,23),At(-1122,-762,23),103);
    Fence(At(-1391,-496,23),At(-1080,-496,23),103);
    Fence(At(-1004,528,23),At(-1360,528,23),103);
    Fence(At(-1004,902,23),At(-1450,902,23),103);
    Sign(At(-1490,-990,189),TEXT("排队入口"),Front,.8);
    Sign(At(-1045,939,188),TEXT("出口"),FRotator(0,-24,0),.85);
    BumperBoardSign = Sign(At(-940,60,160),TEXT("驾驶"),Front,.72);
    Box(EColor::Steel,At(-940,60,78),{13,13,122});

    RoundedBox(EColor::Concrete,At(-864,826,36),{223,252,40});
    Box(EColor::Cream,At(-864,826,152),{202,230,193});
    RoundedBox(EColor::Teal,At(-867,826,258),{245,277,25});
    Box(EColor::Steel,At(-974,826,171),{14,177,92});
    Box(EColor::Glazing,At(-985,826,173),{10,164,78});
    Box(EColor::Wood,At(-993,826,122),{34,181,11});

    GardenBed(At(-1438,-1327,8),{299,181},FRotator(0,-14,0),982,true);
    GardenBed(At(-1520,1108,8),{309,173},FRotator(0,-17,0),401,false);
    PlaceSceneryProp(ParkRoot,TEXT("/Game/RealScenery/Bench/painted_wooden_bench/StaticMeshes/painted_wooden_bench"),
        At(-1507,934,23),90,1.05f);
}
