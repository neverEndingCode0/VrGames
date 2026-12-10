#include "OutdoorParkMode.h"
#include "SceneryProp.h"

#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

void AOutdoorParkMode::BuildTowerDriveHead(FVector Center, double CrownHeight)
{
    const FVector Crown = Center+FVector(0,0,CrownHeight);
    const auto At = [&](double X,double Y,double Z) { return Crown+FVector(X,Y,Z); };
    Box(EColor::Steel,At(0,0,-56),{474,461,29});
    Box(EColor::Teal,At(0,0,-37),{480,464,12});
    RoundedBox(EColor::Teal,At(0,0,51),{275,248,161});
    RoundedBox(EColor::Gold,At(0,0,133),{294,273,28});
    for (double Side : {-1.0,1.0})
    {
        Box(EColor::Steel,At(Side*139,0,54),{8,198,98});
        for (int32 Slat = -3; Slat <= 3; ++Slat)
        {
            Box(EColor::Teal,At(Side*147,0,54+Slat*11),{10,175,5});
        }
        for (double Y : {-218.0,218.0})
        {
            Beam(EColor::Steel,At(Side*208,Y,-69),At(Side*114,Y*.50,-181),20);
            Tube(EColor::Gold,At(Side*225,Y,-31),At(Side*225,Y,68),6);
        }
        for (double Z : {17.0,68.0})
        {
            Tube(EColor::Gold,At(Side*225,-218,Z),At(Side*225,218,Z),7);
        }
        for (double X : {-225.0,0.0,225.0})
        {
            Tube(EColor::Gold,At(X,Side*218,-31),At(X,Side*218,68),6);
        }
        for (double Z : {17.0,68.0})
        {
            Tube(EColor::Gold,At(-225,Side*218,Z),At(225,Side*218,Z),7);
        }
        RoundedBox(EColor::Steel,At(Side*218,Side*198,92),{27,27,17});
        Disk(EColor::Coral,At(Side*218,Side*198,106),11,17);
    }
}

void AOutdoorParkMode::BuildTowerStation(FVector Center)
{
    const auto At = [&](double X,double Y,double Z) { return Center+FVector(X,Y,Z); };
    const FVector Booth = At(-1105,-531,20);
    const auto BoothPart = [&](double X,double Y,double Z) { return Booth+FVector(X,Y,Z); };
    RoundedBox(EColor::Concrete,Booth,{309,275,28});
    Box(EColor::Concrete,BoothPart(0,0,58),{265,233,100});
    Box(EColor::Teal,BoothPart(0,0,111),{277,245,12});
    Box(EColor::Steel,BoothPart(10,-112,170),{262,14,114});
    Box(EColor::Glazing,BoothPart(-129,0,168),{9,218,105});
    Box(EColor::Glazing,BoothPart(0,111,168),{249,8,105});
    Box(EColor::Steel,BoothPart(131,0,168),{10,215,106});
    for (double Y : {-111.0,0.0,111.0})
    {
        Box(EColor::Teal,BoothPart(-135,Y,169),{14,10,116});
    }
    for (double X : {0.0,131.0})
    {
        Box(EColor::Teal,BoothPart(X,115,169),{10,13,116});
    }
    RoundedBox(EColor::Teal,BoothPart(-10,0,228),{307,279,26});
    Box(EColor::Steel,BoothPart(-82,77,136),{95,39,39},FRotator(-14,0,0));
    for (double Y : {66.0,78.0,90.0})
    {
        Disk(EColor::Gold,BoothPart(-93,Y,157),3.4,3.2);
    }
    Box(EColor::Steel,BoothPart(136,-33,103),{7,72,197});
    Tube(EColor::Gold,BoothPart(142,-10,95),BoothPart(142,-10,114),4);
    GardenBed(At(-1400,-720,6),{198,132},FRotator(0,-17,0),459,false);
    GardenBed(At(-758,1002,6),{267,111},FRotator(0,12,0),673,true);
    for (double X : {-1227.0,-679.0})
    {
        for (double Y : {387.0,854.0})
        {
            RoundedBox(EColor::Concrete,At(X,Y,29),{59,57,37});
            Box(EColor::Teal,At(X,Y,161),{17,17,233});
            Beam(EColor::Steel,At(X,Y,231),At(FMath::Lerp(X,-950.0,.18),Y,267),8);
        }
        Beam(EColor::Steel,At(X,362,273),At(X,881,273),13);
    }
    for (int32 Panel = 0; Panel < 5; ++Panel)
    {
        const double Y = 399+Panel*110;
        Box(EColor::Teal,At(-953,Y,292),{609,111,12});
        Box(EColor::Steel,At(-953,Y-49,280),{578,10,15});
    }
    Box(EColor::Gold,At(-1262,619,284),{12,550,29});
    Box(EColor::IvoryLight,At(-954,626,272),{135,20,7});
    FixtureLight(At(-954,626,269),100,320);

    constexpr int32 Segments = 40;
    constexpr double Inner = 408;
    constexpr double Outer = 775;
    constexpr double Top = 197;
    TArray<FVector> Points, Normals;
    TArray<FVector2D> UVs;
    TArray<int32> Triangles;
    for (int32 Segment = 0; Segment < Segments; ++Segment)
    {
        const double Step = UE_DOUBLE_TWO_PI/Segments;
        const double A = Segment*Step+.002;
        const double B = (Segment+1)*Step-.002;
        const FVector From(FMath::Cos(A),FMath::Sin(A),0);
        const FVector To(FMath::Cos(B),FMath::Sin(B),0);
        const int32 Start = Points.Num();
        for (const FVector& Point : {From*Inner,From*Outer,To*Outer,To*Inner})
        {
            Points.Add(Center+Point+FVector(0,0,Top));
            Normals.Add(FVector::UpVector);
            UVs.Emplace(Point.X/120,Point.Y/120);
        }
        Triangles.Append({Start,Start+2,Start+1,Start,Start+3,Start+2});
        const FVector Out = (From+To).GetSafeNormal2D();
        const FVector Edge = Center+Out*(Outer-1);
        const FVector InnerEdge = Center+Out*(Inner+9);
        const FRotator Facing = Out.Rotation();
        RoundedBox(Segment%4 == 0 ? EColor::Teal : EColor::Steel,Edge+FVector(0,0,143),
            {14,119,96},Facing);
        Box(EColor::CoasterGrip,InnerEdge+Out*12+FVector(0,0,Top+.5),{38,61,1.2},Facing);
        Box(EColor::Gold,InnerEdge+FVector(0,0,Top+.8),{10,56,2},Facing);
        for (double Side : {-1.0,1.0})
        {
            const FVector Across(-Out.Y,Out.X,0);
            Disk(EColor::Steel,Edge-Out*15+Across*Side*29+FVector(0,0,Top+1),3.1,2.8);
        }
    }
    auto* Deck = NewObject<UProceduralMeshComponent>(this);
    Deck->SetupAttachment(ParkRoot);
    Deck->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Deck->CreateMeshSection_LinearColor(0,Points,Triangles,Normals,UVs,{},{},false);
    if (UMaterialInterface* Finish = ConcreteSurface ? ConcreteSurface.Get() : Surface.Get())
    {
        auto* Coating = UMaterialInstanceDynamic::Create(Finish,Deck);
        Coating->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.41f,.49f,.50f));
        Coating->SetScalarParameterValue(TEXT("Roughness"),.82f);
        Deck->SetMaterial(0,Coating);
    }
    Deck->RegisterComponent();

    for (int32 Step = 0; Step < 6; ++Step)
    {
        const FVector Tread = Center+FVector(-1010+Step*48,0,20+Step*31);
        RoundedBox(EColor::Concrete,Tread,{53,279,41});
        Box(EColor::Steel,Tread+FVector(0,0,20),{49,278,4});
        Box(EColor::Gold,Tread+FVector(-23,0,22),{8,277,4});
        for (int32 Groove = 0; Groove < 3; ++Groove)
        {
            Box(EColor::Teal,Tread+FVector(-8+Groove*9,0,22),{2.2,251,1.1});
        }
    }

    UMaterialInstanceDynamic* Paint = nullptr;
    if (Surface)
    {
        Paint = UMaterialInstanceDynamic::Create(Surface,this);
        Paint->SetVectorParameterValue(TEXT("Tint"),FLinearColor(FColor(194,150,59)));
        Paint->SetScalarParameterValue(TEXT("Roughness"),.61);
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(TowerBoardingGates); ++Index)
    {
        const double Side = Index == 0 ? -1 : 1;
        const FVector Socket = Center+FVector(-749,Side*145,192);
        RoundedBox(EColor::Steel,Socket+FVector(0,0,48),{20,20,111});
        auto* Gate = NewObject<USceneComponent>(this);
        Gate->SetupAttachment(ParkRoot);
        Gate->SetRelativeLocation(Socket);
        Gate->RegisterComponent();
        TowerBoardingGates[Index] = Gate;
        const auto Rail = [&](FVector Location,FVector Scale)
        {
            if (auto* Mesh = PlaceSceneryProp(Gate,TEXT("/Engine/BasicShapes/Cube"),Location,0,1))
            {
                Mesh->SetRelativeScale3D(Scale);
                if (Paint)
                {
                    Mesh->SetMaterial(0,Paint);
                }
            }
        };
        for (double Z : {31.0,88.0})
        {
            Rail({0,-Side*70,Z},{.062,1.38,.062});
        }
        for (double Y : {14.0,37.0,60.0,83.0,106.0,131.0})
        {
            Rail({0,-Side*Y,60},{.037,.037,.57});
        }
    }
    const FVector Status = Center+FVector(-813,-315,254);
    Tube(EColor::Steel,Status-FVector(0,0,58),Status,9);
    TowerBoardingStatus = Sign(Status,TEXT("可以登车"),FRotator(0,180,0),.81);
    TowerBoardingStatus->SetTextRenderColor(FColor(211,246,218));
    PositionTowerGates(1);
}

void AOutdoorParkMode::PositionTowerGates(double OpenAmount)
{
    const bool bReady = OpenAmount >= .99;
    if (TowerBoardingStatus && bReady != bTowerBoarding)
    {
        TowerBoardingStatus->SetText(FText::FromString(bReady ? TEXT("可以登车") : TEXT("暂停登车")));
        TowerBoardingStatus->SetTextRenderColor(bReady ? FColor(211,246,218) : FColor(255,206,131));
    }
    bTowerBoarding = bReady;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(TowerBoardingGates); ++Index)
    {
        if (auto* Gate = TowerBoardingGates[Index].Get())
        {
            const double Side = Index == 0 ? -1 : 1;
            Gate->SetRelativeRotation(FRotator(0,Side*90*OpenAmount,0));
        }
    }
}
