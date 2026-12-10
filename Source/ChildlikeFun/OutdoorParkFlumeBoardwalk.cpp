#include "OutdoorParkMode.h"
#include "SceneryProp.h"

#include "Components/TextRenderComponent.h"
#include "KismetProceduralMeshLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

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
    FlumeDockLanding = At(-1725,16,0);
    const FVector DockPath[] = {At(-2110,16,0), FlumeDockRampStart, At(-1641,16,0)};
    RegisterParkFootpath(DockPath, 61);
    Box(EColor::Steel,At(-1589,110,165),{10,10,114});
    FlumeDockBoardSign = Sign(At(-1587,100,221),TEXT("登船"),FRotator(0,205,0),.62);
    FlumeDockBoardSign->SetTextRenderColor(FColor(211,246,218));

    // A hinged plate spans the gap from the fixed landing to the stopped hull.
    const FVector Hinge = At(-1556,16,111);
    FlumeGangway = NewObject<USceneComponent>(this);
    FlumeGangway->SetupAttachment(ParkRoot);
    FlumeGangway->SetRelativeLocation(Hinge);
    FlumeGangway->RegisterComponent();
    auto* Hardware = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/PendulumBoardingHardware"));
    UMaterialInterface* HardwareBase = Hardware ? Hardware : Surface.Get();
    const auto PlateFinish = [&](FColor Color, bool bGrip) -> UMaterialInterface*
    {
        if (!HardwareBase)
        {
            return nullptr;
        }
        auto* Material = UMaterialInstanceDynamic::Create(HardwareBase,FlumeGangway);
        Material->SetVectorParameterValue(TEXT("Tint"),FLinearColor(Color));
        Material->SetScalarParameterValue(TEXT("Roughness"),.8f);
        Material->SetScalarParameterValue(TEXT("Grip"),bGrip ? 1.f : 0.f);
        return Material;
    };
    UMaterialInterface* Tread = PlateFinish(FColor(78,97,96),true);
    UMaterialInterface* LipFinish = PlateFinish(FColor(220,167,74),false);
    const auto Fit = [&](FVector Position, FVector Dimensions, UMaterialInterface* Material)
    {
        if (auto* Part = PlaceSceneryProp(FlumeGangway,TEXT("/Engine/BasicShapes/Cube"),Position,0,1))
        {
            Part->SetRelativeScale3D(Dimensions/100);
            Part->SetCastShadow(false);
            if (Material)
            {
                Part->SetMaterial(0,Material);
            }
        }
    };
    Fit({21,0,0},{46,124,4.5},Tread);
    Fit({43,0,2.6},{5,124,1.4},LipFinish);
    Tube(EColor::Steel,Hinge+FVector(0,-75,-2),Hinge+FVector(0,75,-2),8);
    for (double Side : {-1.,1.})
    {
        RoundedBox(EColor::Teal,Hinge+FVector(-7,Side*74,-10),{43,17,24});
        Box(EColor::BumperRubber,Hinge+FVector(-1,Side*79,-26),{12,27,28});
    }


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

    // Grade the south bank from the pool coping into the planted ground.
    // The near edge stays east of the boardwalk and outside the boat channel.
    struct FBankSection
    {
        double X;
        double InnerY;
        double RidgeY;
        double OuterY;
        double Height;
    };
    const FBankSection Sections[] = {
        {-1760,-815,-965,-1160,8}, {-1530,-785,-1045,-1335,41},
        {-1280,-795,-1125,-1510,71}, {-1010,-805,-1080,-1475,85},
        {-735,-815,-1060,-1360,56}, {-475,-845,-1115,-1435,46},
        {-180,-880,-1130,-1370,11},
    };
    TArray<FVector> BankVertices;
    TArray<FVector2D> BankUVs;
    TArray<int32> BankFaces;
    for (const FBankSection& Section : Sections)
    {
        const FVector Profile[] = {
            At(Section.X,Section.InnerY,3),
            At(Section.X,Section.RidgeY,Section.Height),
            At(Section.X,Section.OuterY,3)
        };
        for (const FVector& Vertex : Profile)
        {
            BankVertices.Add(Vertex);
            BankUVs.Add(FVector2D(Vertex.X,Vertex.Y)/100);
        }
        const int32 Front = BankVertices.Num()-3;
        if (Front > 0)
        {
            for (int32 Edge = 0; Edge < 2; ++Edge)
            {
                const int32 A = Front+Edge-3;
                BankFaces.Append({A,A+3,A+4,A,A+4,A+1});
            }
        }
    }
    auto* Bank = NewObject<UProceduralMeshComponent>(this);
    Bank->SetupAttachment(ParkRoot);
    Bank->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Bank->SetCanEverAffectNavigation(false);
    TArray<FVector> BankNormals;
    TArray<FProcMeshTangent> BankTangents;
    UKismetProceduralMeshLibrary::CalculateTangentsForMesh(BankVertices,BankFaces,BankUVs,BankNormals,BankTangents);
    Bank->CreateMeshSection_LinearColor(0,BankVertices,BankFaces,BankNormals,BankUVs,{},BankTangents,false);
    if (MeadowSurface || TurfSurface)
    {
        auto* Finish = UMaterialInstanceDynamic::Create(MeadowSurface ? MeadowSurface : TurfSurface,Bank);
        Finish->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.79f,.87f,.78f));
        Bank->SetMaterial(0,Finish);
    }
    Bank->RegisterComponent();

    const TCHAR* ShoreRock = TEXT("/Game/RealScenery/FlumeBoulder/Boulder/StaticMeshes/Boulder");
    PlaceSceneryProp(ParkRoot,ShoreRock,At(-1690,-934,13),-41,.72f);
    PlaceSceneryProp(ParkRoot,ShoreRock,At(-1390,-954,30),32,1.07f);
    PlaceSceneryProp(ParkRoot,ShoreRock,At(-1210,-865,19),-19,.57f);
    PlaceSceneryProp(ParkRoot,ShoreRock,At(-648,-962,29),72,1.24f);
    PlaceSceneryProp(ParkRoot,ShoreRock,At(-540,-885,13),-52,.56f);

    FanPalm(At(-1155,-1140,71),.96,-38);
    FanPalm(At(-959,-1270,50),.68,74);
    FanPalm(At(-507,-1115,43),.84,24);
    for (const FVector& Plant : {
        FVector(-1645,-1055,15), FVector(-1500,-998,30), FVector(-1380,-1100,49),
        FVector(-1260,-1180,59), FVector(-1148,-1005,49), FVector(-1030,-1160,69),
        FVector(-912,-1050,67), FVector(-814,-1130,57), FVector(-719,-960,32),
        FVector(-638,-1050,46), FVector(-576,-1160,38), FVector(-409,-1030,28),
        FVector(-312,-922,12)
    })
    {
        Shrub(Center+Plant,62 + FMath::Abs(FMath::Sin(Plant.X*.03))*65);
    }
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
