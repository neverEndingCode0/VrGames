#include "OutdoorParkMode.h"
#include "OutdoorParkLayout.h"
#include "SceneryProp.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

void AOutdoorParkMode::BuildParkScenery()
{
    constexpr int32 Spokes = 192;
    constexpr int32 Rows = 28;
    constexpr double Inner = OutdoorParkLayout::TerrainStart;
    constexpr double Outer = 68900;
    const auto TerrainHeight = [](const FVector2D& Point, double Fraction)
    {
        const FVector2D Low = Point / 15800.0 + FVector2D(27.0,41.0);
        const double Mountain = FMath::PerlinNoise2D(Low)*0.7
            + FMath::PerlinNoise2D(Low*2.1)*0.26 + FMath::PerlinNoise2D(Low*4.3)*0.046;
        const double Ramp = FMath::SmoothStep(0.0,0.45,Fraction);
        const double Belt = FMath::SmoothStep(0.18,0.76,Fraction);
        return -31.0 + Ramp*330 + Belt*1040 + FMath::Square(FMath::Max(0.0,Mountain+0.26))*4050*Ramp;
    };
    TArray<FVector> TerrainPoints, TerrainNormals;
    TArray<FVector2D> TerrainUVs;
    TArray<int32> TerrainIndices;
    for (int32 Row = 0; Row <= Rows; ++Row)
    {
        const double Fraction = double(Row)/Rows;
        const double Radius = FMath::Lerp(Inner,Outer,Fraction);
        for (int32 Spoke = 0; Spoke <= Spokes; ++Spoke)
        {
            const double Angle = Spoke*UE_DOUBLE_TWO_PI/Spokes;
            const FVector2D Point(FMath::Cos(Angle)*Radius,FMath::Sin(Angle)*Radius);
            TerrainPoints.Emplace(Point,TerrainHeight(Point,Fraction));
            TerrainUVs.Add(Point/100);
            TerrainNormals.Add(FVector::ZeroVector);
            if (Row && Spoke)
            {
                const int32 D = TerrainPoints.Num()-1;
                const int32 C = D-1;
                const int32 B = D-Spokes-1;
                TerrainIndices.Append({B-1,B,D,B-1,D,C});
            }
        }
    }
    for (int32 I = 0; I < TerrainIndices.Num(); I += 3)
    {
        const int32 A = TerrainIndices[I], B = TerrainIndices[I+1], C = TerrainIndices[I+2];
        const FVector Normal = FVector::CrossProduct(TerrainPoints[C]-TerrainPoints[A],TerrainPoints[B]-TerrainPoints[A]);
        TerrainNormals[A] += Normal;
        TerrainNormals[B] += Normal;
        TerrainNormals[C] += Normal;
    }
    for (auto& Normal : TerrainNormals)
    {
        Normal.Normalize();
    }
    auto* Terrain = NewObject<UProceduralMeshComponent>(this);
    Terrain->SetupAttachment(ParkRoot);
    Terrain->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Terrain->SetCastShadow(false);
    Terrain->CreateMeshSection_LinearColor(0,TerrainPoints,TerrainIndices,TerrainNormals,TerrainUVs,{},{},false);
    if (TurfSurface)
    {
        auto* Grass = UMaterialInstanceDynamic::Create(TurfSurface,Terrain);
        Grass->SetVectorParameterValue(TEXT("Tint"),FLinearColor(0.085,0.143,0.09));
        Grass->SetScalarParameterValue(TEXT("Tiling"),1.0/2300.0);
        Terrain->SetMaterial(0,Grass);
    }
    Terrain->RegisterComponent();

    FRandomStream Scenery(41981);
    for (int32 Grove = 0; Grove < 22; ++Grove)
    {
        const double A = (Grove+0.73)*UE_DOUBLE_TWO_PI/22;
        const double R = Scenery.FRandRange(26200,31500);
        for (int32 TreeIndex = 0; TreeIndex < 5; ++TreeIndex)
        {
            const double Bearing = A + Scenery.FRandRange(-0.032f,0.032f);
            const double Distance = R + Scenery.FRandRange(-430,430);
            const FVector2D P(FMath::Cos(Bearing)*Distance,FMath::Sin(Bearing)*Distance);
            Tree(FVector(P,TerrainHeight(P,(Distance-Inner)/(Outer-Inner))), Scenery.FRandRange(1.6f,2.4f), false);
        }
    }
    // Stagger the wooded perimeter, with the south entry kept open.
    for (int32 I = 0; I < 132; ++I)
    {
        const double A = UE_DOUBLE_TWO_PI * I / 132.0 + Scenery.FRandRange(-0.022f, 0.022f);
        const double R = Scenery.FRandRange(1.015f, 1.28f);
        const FVector Base(OutdoorParkLayout::HalfWidth * R * FMath::Cos(A), OutdoorParkLayout::HalfDepth * R * FMath::Sin(A), 0);
        if (Base.X < OutdoorParkLayout::EntryGateX && FMath::Abs(Base.Y) < 2550)
        {
            continue;
        }
        const double Fraction = FMath::Clamp((Base.Size2D()-Inner)/(Outer-Inner),0.0,1.0);
        const FVector2D Point(Base.X,Base.Y);
        Tree(Base+FVector(0,0,FMath::Max(-12.0,TerrainHeight(Point,Fraction))),
            Scenery.FRandRange(1.05f, 1.94f), I % 14 == 0);
    }

    BuildEntryAvenue();
    BuildParkGroves();

    for (int32 Bay = 0; Bay < 8; ++Bay)
    {
        const double A = (Bay + 0.46) * UE_DOUBLE_TWO_PI / 8;
        const FVector Radial(FMath::Cos(A), FMath::Sin(A), 0);
        const FVector Along(-Radial.Y,Radial.X,0);
        const FVector Bench = Radial*1015 + FVector(0,0,34);
        PlaceSceneryProp(ParkRoot, TEXT("/Game/RealScenery/Bench/painted_wooden_bench/StaticMeshes/painted_wooden_bench"),
            Bench, (-Radial).Rotation().Yaw, 1.0f);
        for (double Side : {-1.0,1.0})
        {
            const FVector Planter = Radial*747 + Along*Side*111 + FVector(0,0,33);
            Disk(EColor::Brick, Planter + FVector(0,0,25), 53, 48);
            Disk(EColor::DarkLeaf, Planter + FVector(0,0,50), 48, 8);
            Shrub(Planter + FVector(0,0,54), 86 + Bay%3*7);
        }
    }
}

void AOutdoorParkMode::BuildParkGroves()
{
    struct FGroveSite
    {
        FVector2D Center;
        FVector2D Radius;
        double Height;
        int32 Trees;
    };
    const FGroveSite Sites[] = {
        {{-14900,7300}, {2130,2640}, 195, 35},
        {{-13800,-4800}, {1920,2490}, 260, 32},
        {{-6300,-10900}, {2270,1560}, 145, 30},
        {{2790,-12750}, {3050,2040}, 258, 38},
        {{11800,-11500}, {2480,2410}, 281, 36},
        {{17700,-5050}, {1810,2490}, 164, 31},
        {{17930,7090}, {1610,2100}, 202, 31},
        {{-9000,14600}, {3370,1530}, 260, 41},
        {{-14800,12100}, {2430,2040}, 225, 31},
        {{-17000,-13200}, {2550,2040}, 240, 44},
        {{-4100,-19500}, {3600,2360}, 214, 47},
        {{17200,-12450}, {2730,2000}, 265, 38},
        {{100,20600}, {3780,1940}, 225, 48},
    };

    constexpr int32 Spans = 32;
    constexpr int32 Rings = 9;
    TArray<FVector> Vertices, Normals;
    TArray<FVector2D> UVs;
    TArray<int32> Indices;
    FRandomStream Random(79031);
    const auto NorthLinkDistance = [](FVector2D Point)
    {
        double Nearest = TNumericLimits<double>::Max();
        const FVector Flat(Point,0);
        const auto& Route = OutdoorParkLayout::ParadeNorthLink;
        for (int32 Index = 1; Index < UE_ARRAY_COUNT(Route); ++Index)
        {
            const FVector Closest = FMath::ClosestPointOnSegment(Flat,Route[Index-1],Route[Index]);
            Nearest = FMath::Min(Nearest,FVector::DistSquared2D(Flat,Closest));
        }
        return FMath::Sqrt(Nearest);
    };
    for (const FGroveSite& Site : Sites)
    {
        const auto HeightAt = [&](FVector2D Unit)
        {
            const double Shoulder = FMath::Max(0.0, 1-Unit.SizeSquared());
            const double Verge = FMath::SmoothStep(375.0,720.0,NorthLinkDistance(Site.Center+Unit*Site.Radius));
            return 8 + Site.Height * Shoulder * Shoulder * Verge *
                (1 + .15*FMath::PerlinNoise2D(Unit*2.2+Site.Center/1300));
        };
        const int32 Start = Vertices.Num();
        for (int32 Row = 0; Row <= Rings; ++Row)
        {
            for (int32 Column = 0; Column <= Spans; ++Column)
            {
                const double Angle = Column * UE_DOUBLE_TWO_PI / Spans;
                const FVector2D Unit = FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*(double(Row)/Rings);
                const FVector2D Point = Site.Center + Unit * Site.Radius;
                const double Height = HeightAt(Unit);
                const double Dx = (HeightAt(Unit+FVector2D(.01,0)) - Height) / (.01*Site.Radius.X);
                const double Dy = (HeightAt(Unit+FVector2D(0,.01)) - Height) / (.01*Site.Radius.Y);
                Vertices.Emplace(Point,Height);
                Normals.Add(FVector(-Dx,-Dy,1).GetSafeNormal());
                UVs.Add(Point/100);
                if (Row > 0 && Column > 0)
                {
                    const int32 D = Start + Row*(Spans+1) + Column;
                    const int32 B = D-Spans-1;
                    Indices.Append({B-1,B,D,B-1,D,D-1});
                }
            }
        }
        for (int32 Index = 0; Index < Site.Trees; ++Index)
        {
            const double Angle = Index * 2.39996323 + Random.FRandRange(-.18,.18);
            const double Radius = FMath::Sqrt((Index + .5) / Site.Trees) * Random.FRandRange(.74,.96);
            const FVector2D Unit = FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*Radius;
            const FVector2D Point = Site.Center + Unit*Site.Radius;
            const float Scale = Random.FRandRange(.98,1.92);
            if (NorthLinkDistance(Point) > 480)
            {
                Tree(FVector(Point, HeightAt(Unit)),Scale,Index%19==0);
            }
            if (Index%5==0)
            {
                const FVector2D Understory = Unit + FVector2D(.07,-.09);
                const FVector2D ShrubPoint = Site.Center+Understory*Site.Radius;
                const float RadiusInCm = Random.FRandRange(82,152);
                if (NorthLinkDistance(ShrubPoint) > 380)
                {
                    Shrub(FVector(ShrubPoint,HeightAt(Understory)),RadiusInCm);
                }
            }
        }
    }

    auto* GrassBanks = NewObject<UProceduralMeshComponent>(this);
    GrassBanks->SetupAttachment(ParkRoot);
    GrassBanks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GrassBanks->SetCastShadow(false);
    GrassBanks->CreateMeshSection_LinearColor(0, Vertices, Indices, Normals, UVs, {}, {}, false);
    if (TurfSurface)
    {
        auto* Finish = UMaterialInstanceDynamic::Create(TurfSurface, GrassBanks);
        Finish->SetVectorParameterValue(TEXT("Tint"),FLinearColor(FColor(107,125,67)));
        GrassBanks->SetMaterial(0, Finish);
    }
    GrassBanks->RegisterComponent();
}
