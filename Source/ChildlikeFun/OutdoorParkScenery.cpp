#include "OutdoorParkMode.h"
#include "OutdoorParkLayout.h"
#include "SceneryProp.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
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
        // Overlapping ridges give the park a low wooded shoulder and a second skyline behind it.
        const double Ridges = FMath::PerlinNoise2D(Low*FVector2D(1.26,.72)+FVector2D(4.7,8.9));
        const double RidgeLift = FMath::SmoothStep(.02,.39,Fraction)
            * FMath::Square(FMath::Clamp(.53+Ridges,0.,1.))*2700;
        return -31.0 + Ramp*330 + Belt*1040 + RidgeLift
            + FMath::Square(FMath::Max(0.0,Mountain+0.26))*4050*Ramp;
    };
    const auto WoodlandNoise = [](const FVector2D& Point)
    {
        const FVector2D Field = Point / FVector2D(9140,7230) + FVector2D(21.7,33.1);
        return FVector2D(FMath::PerlinNoise2D(Field),
            FMath::PerlinNoise2D(Field*2.71+FVector2D(13.2,4.6)));
    };
    const auto WoodlandCover = [](const FVector2D& Noise)
    {
        return FMath::SmoothStep(-.18,.25,Noise.X+.43*Noise.Y);
    };
    TArray<FVector> TerrainPoints, TerrainNormals;
    TArray<FLinearColor> TerrainColors;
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
            const double CanopyShade = FMath::SmoothStep(0.0,.12,Fraction)
                * (1-FMath::SmoothStep(.68,.89,Fraction))*WoodlandCover(WoodlandNoise(Point));
            TerrainColors.Add(FMath::Lerp(FLinearColor::White,FLinearColor(.58f,.69f,.57f),float(CanopyShade)));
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
    const auto VisibleSlopeHeight = [&](FVector2D Point,double Distance)
    {
        const double Turn = FMath::Atan2(Point.Y,Point.X);
        const double Bearing = Turn < 0 ? Turn + UE_DOUBLE_TWO_PI : Turn;
        const int32 Sector = FMath::Clamp(int32(Bearing/UE_DOUBLE_TWO_PI*Spokes),0,Spokes-1);
        const int32 Row = FMath::Clamp(int32((Distance-Inner)/(Outer-Inner)*Rows),0,Rows-1);
        // Read the same planar triangles as the generated terrain so trunks reach its surface.
        const auto Weights = [&](const FVector& A,const FVector& B,const FVector& C)
        {
            const FVector2D AB(B-A), AC(C-A), AP = Point-FVector2D(A);
            const double Area = FVector2D::CrossProduct(AB,AC);
            const double WeightB = FVector2D::CrossProduct(AP,AC)/Area;
            const double WeightC = FVector2D::CrossProduct(AB,AP)/Area;
            return FVector(1-WeightB-WeightC,WeightB,WeightC);
        };
        // A straight mesh chord can put a point just inside the next radial quad.
        for (int32 Ring = Row; Ring <= FMath::Min(Row+1,Rows-1); ++Ring)
        {
            const int32 A = Ring*(Spokes+1)+Sector;
            const int32 B = A+1;
            const int32 C = A+Spokes+1;
            const int32 D = C+1;
            for (const int32 Middle : {B,C})
            {
                const FVector W = Weights(TerrainPoints[A],TerrainPoints[Middle],TerrainPoints[D]);
                if (W.GetMin() >= -.0001)
                {
                    return W.X*TerrainPoints[A].Z + W.Y*TerrainPoints[Middle].Z + W.Z*TerrainPoints[D].Z;
                }
            }
        }
        return TerrainHeight(Point,(Distance-Inner)/(Outer-Inner));
    };
    auto* Terrain = NewObject<UProceduralMeshComponent>(this);
    Terrain->SetupAttachment(ParkRoot);
    Terrain->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Terrain->SetCastShadow(false);
    Terrain->CreateMeshSection_LinearColor(0,TerrainPoints,TerrainIndices,TerrainNormals,TerrainUVs,TerrainColors,{},false);
    if (MeadowSurface || TurfSurface)
    {
        auto* Grass = UMaterialInstanceDynamic::Create(MeadowSurface ? MeadowSurface : TurfSurface,Terrain);
        Grass->SetVectorParameterValue(TEXT("Tint"),MeadowSurface ? FLinearColor(.73,.88,.94) : FLinearColor(.085,.143,.09));
        Grass->SetScalarParameterValue(TEXT("Tiling"),1.0/2300.0);
        if (MeadowSurface)
        {
            Grass->SetScalarParameterValue(TEXT("ForestFloor"),1.f);
        }
        Terrain->SetMaterial(0,Grass);
    }
    Terrain->RegisterComponent();

    BuildEntryAvenue();
    TArray<FTransform> InteriorTrees;
    BuildParkGroves(InteriorTrees);
    BuildCoasterPlanting(InteriorTrees);
    BuildPendulumLandscape(OutdoorParkLayout::GiantPendulumGround);
    BuildEastGardenVerges();
    auto* Broadleaf = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/RealScenery/Foliage/ParkBroadleaf.ParkBroadleaf"));
    BuildParkPathTrees(Broadleaf);
    if (Broadleaf)
    {
        auto* Trees = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
        Trees->SetupAttachment(ParkRoot);
        Trees->SetStaticMesh(Broadleaf);
        Trees->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Trees->SetCanEverAffectNavigation(false);
        Trees->SetCastShadow(false);
        Trees->RegisterComponent();

        TArray<FTransform> Instances;
        Instances.Reserve(InteriorTrees.Num());
        for (const FTransform& Pose : InteriorTrees)
        {
            FTransform Instance = Pose;
            // Keep an asymmetric crown inside the route clearance used to place the tree.
            Instance.SetScale3D(Pose.GetScale3D()*FVector(.76,.70,1));
            Instances.Add(Instance);
            AddParkTreeShadow(Pose.GetLocation(),Pose.GetScale3D().Z*.87);
        }
        Trees->AddInstances(Instances,false,false,false);
        InteriorTrees.Reset();
    }

    UMaterialInterface* Woodland = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/RealScenery/Foliage/M_WoodlandCanopy.M_WoodlandCanopy"));
    if (Woodland)
    {
        // Use the compact broadleaf LOD where the raised track runs beside the outer grove.
        struct FWoodlandMesh
        {
            TArray<FVector> Points, Normals;
            TArray<int32> Indices;
            TArray<FLinearColor> Colors;
        };
        FWoodlandMesh Meshes[4];
        TArray<FTransform> TracksideTrees;
        TArray<FTransform> LakesideTrees;
        TArray<FTransform> FamilyWoodlandTrees;
        int32 Stems = 0;
        FRandomStream Scenery(41981);
        const auto PlaceCrown = [&](FWoodlandMesh& Mesh, FVector Center, FVector Radius, FLinearColor Leaf,
            bool bDetailed = false, double Profile = 0., bool bDraw = true, bool bHillside = false)
        {
            const int32 Stops = bDetailed ? 14 : 7;
            const int32 Rows = bDetailed ? 7 : bHillside ? 4 : 5;
            const int32 Base = Mesh.Points.Num();
            const double Turn = Scenery.FRandRange(0,UE_TWO_PI);
            const double Variation = Scenery.FRandRange(1,7);
            if (!bDraw)
            {
                return;
            }
            for (int32 Row = 0; Row < Rows; ++Row)
            {
                const double Inclination = FMath::Lerp(.11,UE_DOUBLE_PI-.11,double(Row)/(Rows-1));
                const double Height = FMath::Cos(Inclination);
                for (int32 Lane = 0; Lane < Stops; ++Lane)
                {
                    const double Angle = Turn+Lane*UE_DOUBLE_TWO_PI/Stops;
                    const double CrownLobes = FMath::Sin(3*Angle+Variation+1.6*Height);
                    const double OuterLeaves = FMath::Cos(5*Angle-2.8*Height);
                    const double Fine = bDetailed ? .088*FMath::Sin(6*Angle+Variation+Height*5)
                        +.044*FMath::Cos(9*Angle-Height*4) : 0;
                    const double Around = FMath::Sin(Inclination)*(1+.19*CrownLobes+.105*OuterLeaves+Fine)
                        *(1+Profile*Height);
                    const double Lean = .082*Height;
                    const FVector Radial(Around*FMath::Cos(Angle)+Lean*FMath::Cos(Turn),
                        Around*FMath::Sin(Angle)+Lean*FMath::Sin(Turn),
                        Height+Around*(.09*CrownLobes+.049*OuterLeaves+.67*Fine));
                    Mesh.Points.Add(Center+Radial*Radius);
                    Mesh.Normals.Add((Radial/Radius).GetSafeNormal());
                    const double LeafPocket = bDetailed ? .10*FMath::Cos(5*Angle+Height*9-Variation) : 0;
                    const double Light = .54+.49*(.5+.5*Height)+.10*CrownLobes
                        +.11*FMath::Cos(2*Angle+Variation-Height*.86)+LeafPocket;
                    const FLinearColor LeafGradient(.045f,.025f,.003f);
                    Mesh.Colors.Add((Leaf*Light+LeafGradient*FMath::Square(FMath::Max(0.,Height))).CopyWithNewOpacity(1));
                    if (Row > 0)
                    {
                        const int32 A = Base+(Row-1)*Stops+Lane;
                        const int32 B = Base+(Row-1)*Stops+(Lane+1)%Stops;
                        Mesh.Indices.Append({A,B,B+Stops,A,B+Stops,A+Stops});
                    }
                }
            }
            const int32 Bottom = Base+(Rows-1)*Stops;
            for (int32 Lane = 1; Lane < Stops-1; ++Lane)
            {
                Mesh.Indices.Append({Base,Base+Lane+1,Base+Lane,Bottom,Bottom+Lane,Bottom+Lane+1});
            }
        };

        const auto PlaceTrunk = [](FWoodlandMesh& Mesh, FVector Foot, double Height, double Radius)
        {
            constexpr int32 Sides = 6;
            const int32 Base = Mesh.Points.Num();
            for (int32 Ring = 0; Ring < 2; ++Ring)
            {
                for (int32 Side = 0; Side < Sides; ++Side)
                {
                    const double Angle = Side*UE_DOUBLE_TWO_PI/Sides;
                    const FVector Normal(FMath::Cos(Angle),FMath::Sin(Angle),0);
                    const double Taper = Ring ? .63 : 1.;
                    Mesh.Points.Add(Foot + Normal*(Radius*Taper) + FVector(0,0,Ring*Height));
                    Mesh.Normals.Add(Normal);
                    Mesh.Colors.Add(FLinearColor(.054f,.038f,.024f,0));
                    if (Ring)
                    {
                        const int32 A = Base+Side;
                        const int32 B = Base+(Side+1)%Sides;
                        Mesh.Indices.Append({A,B+Sides,B,A,A+Sides,B+Sides});
                    }
                }
            }
        };

        const auto RailSeparation = [this](FVector Foot)
        {
            double NearestSquared = TNumericLimits<double>::Max();
            for (int32 Index = 1; Index < CoasterPath.Num(); ++Index)
            {
                const FVector A(CoasterPath[Index-1].X,CoasterPath[Index-1].Y,0);
                const FVector B(CoasterPath[Index].X,CoasterPath[Index].Y,0);
                NearestSquared = FMath::Min(NearestSquared,
                    FVector::DistSquared2D(Foot,FMath::ClosestPointOnSegment(Foot,A,B)));
            }
            return FMath::Sqrt(NearestSquared);
        };
        const auto SetWoodland = [&](double MinRadius, double MaxRadius, double Step, bool bHillside)
        {
            const FLinearColor Species[] = {
                {.053f,.126f,.039f}, {.068f,.153f,.048f},
                {.123f,.184f,.066f}, {.043f,.108f,.056f},
            };
            for (double X = -MaxRadius; X <= MaxRadius; X += Step)
            {
                for (double Y = -MaxRadius; Y <= MaxRadius; Y += Step)
                {
                    const FVector2D Point(X+Scenery.FRandRange(-.46,.46)*Step,Y+Scenery.FRandRange(-.46,.46)*Step);
                    const double Distance = Point.Size();
                    if (Distance < MinRadius || Distance >= MaxRadius
                        || (Point.X < OutdoorParkLayout::EntryGateX && FMath::Abs(Point.Y) < 3150))
                    {
                        continue;
                    }
                    const FVector2D Noise = WoodlandNoise(Point);
                    const double Stand = Noise.X;
                    const double Cohorts = Noise.Y;
                    const double Density = FMath::SmoothStep(-.19,.26,Stand+.53*Cohorts);
                    const double Grove = WoodlandCover(Noise);
                    const double ForestCover = FMath::Lerp(.13,.94,Grove);
                    if (Scenery.FRand() > (bHillside ? ForestCover : Density*.95))
                    {
                        continue;
                    }
                    const FVector2D FromLake = (Point-FVector2D(OutdoorParkLayout::EastLakeCenter.X,
                        OutdoorParkLayout::EastLakeCenter.Y))/FVector2D(2520,1730);
                    if (FromLake.SizeSquared() < 1)
                    {
                        continue;
                    }
                    const FVector Flat(Point,0);
                    const double LocalMix = FMath::Clamp(.5+.62*Cohorts+.31*Stand,0.,1.);
                    const int32 Form = FMath::Clamp(int32((LocalMix*.71+Scenery.FRand()*.29)*4),0,3);
                    const double FormWidth[] = {.44,.32,.58,.39};
                    const double FormProfile[] = {.14,-.39,.24,-.12};
                    const double Height = (bHillside ? FMath::Lerp(680.,1410.,Grove) : FMath::Lerp(395.,1460.,Density))
                        *Scenery.FRandRange(.65,1.17)*(Form == 2 ? .76 : 1.);
                    const double CrownWidth = Height*FormWidth[Form]*Scenery.FRandRange(.85,1.13)
                        * (bHillside ? FMath::Lerp(.94,1.28,Grove) : 1.);
                    const bool bOnPath = ParkFootpaths.ContainsByPredicate([&](const FParkFootpath& Path)
                    {
                        const FVector Nearest = FMath::ClosestPointOnSegment(Flat,Path.Start,Path.End);
                        return FVector::DistSquared2D(Flat,Nearest) < FMath::Square(Path.HalfWidth+CrownWidth*1.92+115);
                    });
                    if (bOnPath)
                    {
                        continue;
                    }
                    using namespace OutdoorParkLayout;
                    const FVector2D ParkUnit(Point.X/HalfWidth,Point.Y/HalfDepth);
                    const double Ground = bHillside ? VisibleSlopeHeight(Point,Distance)
                        : ParkUnit.SizeSquared() < 1 ? 9 : -18;
                    const FLinearColor Tint = Species[Form]*Scenery.FRandRange(.83,1.14);
                    FWoodlandMesh& Mesh = Meshes[(Point.X >= 0 ? 2 : 0)+(Point.Y >= 0 ? 1 : 0)];
                    const bool bDetailed = Distance < 27600;
                    const double Direction = Scenery.FRandRange(0,UE_TWO_PI);
                    const FVector Side(FMath::Cos(Direction),FMath::Sin(Direction),0);
                    const double CrownDepth = CrownWidth*Scenery.FRandRange(.76,1.23);
                    constexpr double TracksideRange = 4500;
                    const double RailClearance = Broadleaf && !bHillside && Distance < 27200
                        ? RailSeparation(Flat) : TNumericLimits<double>::Max();
                    const bool bTrackside = RailClearance < TracksideRange;
                    const double Space = FMath::Min(RailClearance-410,FMath::Max(CrownWidth,CrownDepth));
                    const bool bLakeside = Broadleaf && !bTrackside && !bHillside && Distance < 26000
                        && FVector::DistSquared2D(Flat,EastLakeCenter) < FMath::Square(14100.0);
                    const bool bFamilyWoodland = Broadleaf && !bTrackside && !bHillside && Distance < 26000
                        && FVector::DistSquared2D(Flat,CarouselGround) < FMath::Square(14400.0);
                    if ((bTrackside && Space > 145) || bLakeside || bFamilyWoodland)
                    {
                        // The mesh has an offset crown. Fit its full radius inside the support setback.
                        const double Spread = bTrackside ? Space/FMath::Max(CrownWidth,CrownDepth) : .91;
                        const FVector Scale(CrownWidth/198*Spread,CrownDepth/328*Spread,Height/523);
                        auto& DetailedTrees = bTrackside ? TracksideTrees
                            : bLakeside ? LakesideTrees : FamilyWoodlandTrees;
                        DetailedTrees.Emplace(FRotator(0,FMath::RadiansToDegrees(Direction),0),
                            Flat+FVector(0,0,Ground-3),Scale);
                    }
                    const bool bProcedural = !bTrackside && !bLakeside && !bFamilyWoodland;
                    if (bProcedural && (!bHillside || Distance < 47800))
                    {
                        PlaceTrunk(Mesh,Flat+FVector(0,0,Ground-27),Height*.66,Height*.027);
                    }
                    ++Stems;
                    // Keep the random sequence stable for the rest of the forest.
                    PlaceCrown(Mesh,Flat+Side*CrownWidth*.12+FVector(0,0,Ground+Height*.64),
                        FVector(CrownWidth,CrownDepth,Height*(Form == 2 ? .34 : .40)),
                        Tint,bDetailed,FormProfile[Form],bProcedural,bHillside);
                    if (Form != 1 && Cohorts > -.1 && Density > .44)
                    {
                        PlaceCrown(Mesh,Flat-Side*CrownWidth*.64+FVector(0,0,Ground+Height*.48),
                            FVector(CrownWidth*.68,CrownWidth*.72,Height*.26),
                            Tint*.83,bDetailed,FormProfile[Form]*.6,bProcedural,bHillside);
                    }
                }
            }
        };
        SetWoodland(18200,Inner,875,false);
        SetWoodland(Inner,60800,1010,true);
        const FLinearColor InteriorLeaf[] = {{.087f,.181f,.061f}, {.123f,.201f,.071f},
            {.068f,.149f,.059f}, {.151f,.207f,.071f}};
        for (int32 Index = 0; Index < InteriorTrees.Num(); ++Index)
        {
            const FTransform& Pose = InteriorTrees[Index];
            const FVector Foot = Pose.GetLocation();
            const FVector Windward = Pose.GetRotation().GetForwardVector();
            const double Height = 500*Pose.GetScale3D().Z;
            const FLinearColor Leaf = InteriorLeaf[Index % UE_ARRAY_COUNT(InteriorLeaf)]
                * Scenery.FRandRange(.9,1.15);
            FWoodlandMesh& Mesh = Meshes[(Foot.X >= 0 ? 2 : 0)+(Foot.Y >= 0 ? 1 : 0)];
            PlaceTrunk(Mesh,Foot-FVector(0,0,14),Height*.72,Height*.045);
            PlaceCrown(Mesh,Foot+Windward*Height*.08+FVector(0,0,Height*.68),
                FVector(.38,.33,.35)*Height,Leaf,true);
            PlaceCrown(Mesh,Foot-Windward*Height*.19+FVector(0,0,Height*.53),
                FVector(.32,.26,.25)*Height,Leaf*.84,true);
            if (Index % 3 != 0)
            {
                const FVector Across = FVector::CrossProduct(FVector::UpVector,Windward);
                PlaceCrown(Mesh,Foot+Across*Height*.24+FVector(0,0,Height*.56),
                    FVector(.26,.29,.24)*Height,Leaf*.91,true);
            }
        }
        int32 Triangles = 0;
        for (const FWoodlandMesh& Batch : Meshes)
        {
            if (Batch.Points.IsEmpty())
            {
                continue;
            }
            auto* Canopies = NewObject<UProceduralMeshComponent>(this);
            Canopies->SetupAttachment(ParkRoot);
            Canopies->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Canopies->SetCanEverAffectNavigation(false);
            Canopies->SetCastShadow(false);
            Canopies->CreateMeshSection_LinearColor(0,Batch.Points,Batch.Indices,Batch.Normals,{},Batch.Colors,{},false);
            Canopies->SetMaterial(0,Woodland);
            Canopies->RegisterComponent();
            Triangles += Batch.Indices.Num()/3;
        }
        const auto AddDistantBroadleaves = [&](const TArray<FTransform>& Instances,int32 MinLOD)
        {
            if (Instances.IsEmpty())
            {
                return;
            }
            auto* Trees = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
            Trees->SetupAttachment(ParkRoot);
            Trees->SetStaticMesh(Broadleaf);
            Trees->bOverrideMinLOD = true;
            Trees->MinLOD = MinLOD;
            Trees->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Trees->SetCanEverAffectNavigation(false);
            Trees->SetCastShadow(false);
            Trees->RegisterComponent();
            Trees->AddInstances(Instances,false,false,false);
        };
        AddDistantBroadleaves(TracksideTrees,2);
        AddDistantBroadleaves(LakesideTrees,3);
        AddDistantBroadleaves(FamilyWoodlandTrees,3);
        UE_LOG(LogTemp,Display,TEXT("CHILDLIKE OUTER WOODLAND %d stems, %d procedural triangles, %d trackside, %d lakeside and %d family woodland broadleaves"),
            Stems,Triangles,TracksideTrees.Num(),LakesideTrees.Num(),FamilyWoodlandTrees.Num());
    }

    for (int32 Bay = 0; Bay < 8; ++Bay)
    {
        const double A = (Bay + 0.46) * UE_DOUBLE_TWO_PI / 8;
        const FVector Radial(FMath::Cos(A), FMath::Sin(A), 0);
        const FVector Bench = Radial*1015 + FVector(0,0,34);
        PlaceSceneryProp(ParkRoot, TEXT("/Game/RealScenery/Bench/painted_wooden_bench/StaticMeshes/painted_wooden_bench"),
            Bench, (-Radial).Rotation().Yaw, 1.0f);
    }
}

void AOutdoorParkMode::BuildParkPathTrees(UStaticMesh* Broadleaf)
{
    // The first-person paths are now known. Fit the crown inside the nearest clear shoulder.
    struct FCandidate
    {
        int32 PlacementIndex;
        double Clearance;
    };
    TArray<FCandidate> Candidates;
    if (Broadleaf)
    {
        for (int32 Index = 0; Index < ParkTreePlacements.Num(); ++Index)
        {
            const auto& Tree = ParkTreePlacements[Index];
            if (Tree.Ground.SizeSquared2D() > FMath::Square(18600.0))
            {
                continue;
            }
            const FVector Ground(Tree.Ground.X,Tree.Ground.Y,0);
            double Clearance = TNumericLimits<double>::Max();
            for (const FParkFootpath& Path : ParkFootpaths)
            {
                const FVector Start(Path.Start.X,Path.Start.Y,0);
                const FVector End(Path.End.X,Path.End.Y,0);
                const FVector Closest = FMath::ClosestPointOnSegment(Ground,Start,End);
                Clearance = FMath::Min(Clearance,FVector::Dist2D(Ground,Closest)-Path.HalfWidth);
            }
            if (Clearance >= 140 && Clearance <= 620)
            {
                Candidates.Add({Index,Clearance});
            }
        }
    }
    Candidates.Sort([](const FCandidate& A, const FCandidate& B)
    {
        return A.Clearance == B.Clearance ? A.PlacementIndex < B.PlacementIndex : A.Clearance < B.Clearance;
    });

    constexpr int32 MaxPathTrees = 96;
    const int32 Count = FMath::Min(Candidates.Num(),MaxPathTrees);
    TBitArray<> Replaced(false,ParkTreePlacements.Num());
    if (!Candidates.IsEmpty())
    {
        const FBoxSphereBounds Bounds = Broadleaf->GetBounds();
        const FVector Reach = Bounds.BoxExtent+Bounds.Origin.GetAbs();
        const int32 Leaves = Broadleaf->GetMaterialIndex(TEXT("Leaves"));
        const FLinearColor Tints[] = {{.94f,1.03f,.98f},{1.11f,1.04f,.83f},{.98f,1.10f,.88f}};
        TArray<FTransform> Cohorts[UE_ARRAY_COUNT(Tints)];
        for (const FCandidate& Candidate : MakeArrayView(Candidates).Left(Count))
        {
            const FParkTreePlacement& Tree = ParkTreePlacements[Candidate.PlacementIndex];
            const double Stand = FMath::PerlinNoise2D(FVector2D(Tree.Ground)/1040);
            FRandomStream Form(HashCombineFast(GetTypeHash(Tree.Ground.X),GetTypeHash(Tree.Ground.Y)));
            const int32 Crown = FMath::Clamp(int32((.5+.48*Stand+.24*Form.FRandRange(-1,1))*3),0,2);
            const double Headroom = (Candidate.Clearance-38)*UE_INV_SQRT_2;
            const double Height = FMath::Min(Tree.Height*Form.FRandRange(.94,1.07),Headroom/.34);
            const double Width = FMath::Min(Headroom,Height*(Crown == 0 ? .37 : .47));
            const double Depth = FMath::Min(Headroom,Width*Form.FRandRange(.82,1.10));
            const FVector Scale(Width/FMath::Max(Reach.X,1.0),Depth/FMath::Max(Reach.Y,1.0),
                Height/FMath::Max(Reach.Z,1.0));
            const FRotator Heading(0,Form.FRandRange(-180,180),0);
            Cohorts[Crown].Emplace(Heading,Tree.Ground,Scale);
            Replaced[Candidate.PlacementIndex] = true;
        }
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Cohorts); ++Index)
        {
            if (Cohorts[Index].IsEmpty())
            {
                continue;
            }
            auto* Trees = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
            Trees->SetupAttachment(ParkRoot);
            Trees->SetStaticMesh(Broadleaf);
#if PLATFORM_ANDROID
            Trees->bOverrideMinLOD = true;
            Trees->MinLOD = 1;
#endif
            Trees->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Trees->SetCanEverAffectNavigation(false);
            Trees->SetCastShadow(false);
            if (Leaves != INDEX_NONE && Broadleaf->GetMaterial(Leaves))
            {
                auto* Finish = UMaterialInstanceDynamic::Create(Broadleaf->GetMaterial(Leaves),Trees);
                Finish->SetVectorParameterValue(TEXT("Tint"),Tints[Index]);
                Finish->SetScalarParameterValue(TEXT("CanopyFill"),.34f);
                Trees->SetMaterial(Leaves,Finish);
            }
            Trees->RegisterComponent();
            Trees->AddInstances(Cohorts[Index],false,false,false);
        }
        UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARK PATH TREES %d canopies (%d dark, %d warm, %d fresh)"),
            Count,Cohorts[0].Num(),Cohorts[1].Num(),Cohorts[2].Num());
    }
    for (int32 Index = 0; Index < ParkTreePlacements.Num(); ++Index)
    {
        if (!Replaced[Index])
        {
            const FParkTreePlacement& Tree = ParkTreePlacements[Index];
            PlantCards(Tree.Ground,Tree.Height,false);
        }
    }
    ParkTreePlacements.Reset();
}

void AOutdoorParkMode::BuildParkGroves(TArray<FTransform>& InteriorTrees)
{
    struct FGroveSite
    {
        FVector2D Center;
        FVector2D Radius;
        double Height;
        int32 Trees;
        bool bInterior = false;
        double TreeScale = 1;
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
        {{-5820,5900}, {1810,1870}, 208, 30, true},
        {{-12600,-2450}, {2260,1470}, 176, 30, true},
        {{-4540,-5740}, {1610,1720}, 228, 29, true},
        {{3860,-4410}, {1720,1430}, 185, 25, true},
        {{7540,5950}, {1820,1530}, 198, 29, true},
        {{20200,4640}, {2070,1950}, 245, 32, true},
        {{5900,21000}, {2810,1710}, 270, 42, true},
        {{4180,12210}, {1870,860}, 128, 18, true},
        {{7410,11910}, {1500,880}, 171, 19, true},
        {{9620,-8620}, {1270,1760}, 279, 20, true},
        {{13210,-8650}, {2050,1350}, 350, 27, true},
        {{14900,-5890}, {1430,1990}, 218, 23, true},
        {{4290,1490}, {1440,760}, 97, 19, true, .87},
        {{3600,3510}, {1330,920}, 101, 17, true, .83},
        {{4870,-1170}, {1460,595}, 72, 16, true, .82},
        {{8110,-1230}, {1310,945}, 142, 22, true, .91},
        {{11980,-1460}, {1720,740}, 121, 21, true, .92},
        // Shallow lawn rises, fitted between the planted beds and the ride foundations.
        {{8100,17680}, {1480,825}, 102, 0, true},
        {{4520,17150}, {1640,660}, 116, 0, true},
        {{8760,14960}, {1220,840}, 119, 0, true},
        {{6650,14710}, {1290,681}, 80, 0, true},
        {{5270,13766}, {1200,480}, 79, 0, true},
        {{2860,14750}, {1470,560}, 112, 0, true},
        {{-636,12530}, {1190,740}, 96, 0, true},
        {{6960,6630}, {1110,590}, 101, 0, true},
        // Grove shoulders outside the pirate ship fences and clear of the thrill promenade.
        {FVector2D(OutdoorParkLayout::PirateGround)+FVector2D(-580,-2170), {1190,708}, 112, 9, true,.91},
        {FVector2D(OutdoorParkLayout::PirateGround)+FVector2D(610,2330), {910,619}, 107, 8, true,.88},
        {FVector2D(OutdoorParkLayout::PirateGround)+FVector2D(1760,1150), {773,778}, 126, 7, true,.87},
        {FVector2D(OutdoorParkLayout::FlightChairCenter)+FVector2D(-2910,-2260), {1240,803}, 122, 11, true,.90},
        {FVector2D(OutdoorParkLayout::FlightChairCenter)+FVector2D(-1520,-2450), {810,757}, 148, 9, true,.87},
        // Lower and taller groups alternate on the open side of the garden link.
        {{4380,-2270}, {839,435}, 92, 9, true, .77},
        {{6510,-4080}, {1020,690}, 131, 12, true, .86},
        {{8650,-4015}, {1140,766}, 145, 13, true, .94},
        {{11380,-3850}, {1480,924}, 170, 18, true, .91},
        {{13915,-2190}, {1060,669}, 104, 10, true, .82},
        {{-14760,-10570}, {1380,960}, 138, 15, true, .88},
        // Filtered views from the family path toward the outer trail.
        {{-15800,-8260}, {1840,820}, 166, 18, true, .94},
        {{-18140,-9350}, {2050,1050}, 285, 24, true, 1.04},
        {{-20410,-11180}, {2155,1330}, 305, 29, true, 1.01},
        {{-18320,-5060}, {1665,1260}, 196, 22, true, .94},
        {{-21610,-6750}, {864,1675}, 192, 19, true, .89},
        // Groups seen below the tower, between the central avenues and garden paths.
        {{-3250,3540}, {1230,880}, 119, 13, true, .84},
        {{-3380,1870}, {835,956}, 105, 12, true, .86},
        {{-4800,-2790}, {1090,1140}, 129, 15, true, .84},
        {{2960,5360}, {1390,704}, 123, 14, true, .83},
        {{2750,-4390}, {958,623}, 106, 11, true, .82},
    };

    constexpr int32 Spans = 32;
    constexpr int32 Rings = 9;
    struct FGrassMesh
    {
        TArray<FVector> Vertices, Normals;
        TArray<FVector2D> UVs;
        TArray<int32> Indices;
    };
    FGrassMesh GroveMesh, LawnMesh;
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
        const bool bLawnRise = Site.Trees == 0;
        FGrassMesh& Mesh = bLawnRise ? LawnMesh : GroveMesh;
        TArray<FParkFootpath> KeepClear;
        const FVector SiteCenter(Site.Center,0);
        const double Extent = Site.Radius.GetMax();
        const auto AddClearance = [&](FVector From, FVector To, double Width)
        {
            From.Z = To.Z = 0;
            const FVector Closest = FMath::ClosestPointOnSegment(SiteCenter,From,To);
            if (FVector::DistSquared2D(SiteCenter,Closest) < FMath::Square(Extent+Width+900))
            {
                KeepClear.Add({From,To,Width});
            }
        };
        if (Site.bInterior)
        {
            for (const FParkFootpath& Path : ParkFootpaths)
            {
                AddClearance(Path.Start,Path.End,Path.HalfWidth);
            }
            for (const TArray<FVector>* Course : {&CoasterPath,&FlumeCruise,&FlumeTurn,&FlumeReturn})
            {
                for (int32 Point = 1; Point < Course->Num(); ++Point)
                {
                    AddClearance((*Course)[Point-1],(*Course)[Point],Course == &CoasterPath ? 365 : 285);
                }
            }
            const FVector Pendulum = OutdoorParkLayout::GiantPendulumGround;
            AddClearance(Pendulum+FVector(0,-1920,0),Pendulum+FVector(0,1730,0),1080);
        }
        const auto ClearanceAt = [&](FVector2D Point)
        {
            const FVector Flat(Point,0);
            double Nearest = TNumericLimits<double>::Max();
            for (const FParkFootpath& Route : KeepClear)
            {
                const FVector Closest = FMath::ClosestPointOnSegment(Flat,Route.Start,Route.End);
                Nearest = FMath::Min(Nearest,FVector::Dist2D(Flat,Closest)-Route.HalfWidth);
            }
            return Nearest;
        };
        const auto HeightAt = [&](FVector2D Unit)
        {
            const FVector2D Point = Site.Center+Unit*Site.Radius;
            const double Shoulder = FMath::Max(0.0,1-Unit.SizeSquared());
            const double Verge = Site.bInterior ? FMath::SmoothStep(95.0,570.0,ClearanceAt(Point))
                : FMath::SmoothStep(375.0,720.0,NorthLinkDistance(Point));
            const double Base = bLawnRise ? 9.1 : Site.bInterior ? 4.0 : 8.0;
            return Base + Site.Height*Shoulder*Shoulder*Verge
                * (1+.24*FMath::PerlinNoise2D(Unit*2.2+Site.Center/1300));
        };
        const int32 Start = Mesh.Vertices.Num();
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
                Mesh.Vertices.Emplace(Point,Height);
                Mesh.Normals.Add(FVector(-Dx,-Dy,1).GetSafeNormal());
                Mesh.UVs.Add(Point/100);
                if (Row > 0 && Column > 0)
                {
                    const int32 D = Start + Row*(Spans+1) + Column;
                    const int32 B = D-Spans-1;
                    Mesh.Indices.Append({B-1,B,D,B-1,D,D-1});
                }
            }
        }
        for (int32 Index = 0; Index < Site.Trees; ++Index)
        {
            const double Angle = Index * 2.39996323 + Random.FRandRange(-.18,.18);
            const double Radius = FMath::Sqrt((Index + .5) / Site.Trees) * Random.FRandRange(.74,.96);
            const FVector2D Unit = FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*Radius;
            const FVector2D Point = Site.Center + Unit*Site.Radius;
            const double Scale = Random.FRandRange(.98,1.92)*Site.TreeScale;
            if (Site.bInterior)
            {
                if (ClearanceAt(Point) > Scale*240+75)
                {
                    InteriorTrees.Emplace(FRotator(0,FMath::RadiansToDegrees(Angle),0),
                        FVector(Point,HeightAt(Unit)),FVector(Scale));
                }
            }
            else if (NorthLinkDistance(Point) > 480)
            {
                Tree(FVector(Point, HeightAt(Unit)),Scale,Index%19==0);
            }
            if (Index % (Site.bInterior ? 2 : 5) == 0)
            {
                const FVector2D Understory = Unit+FVector2D(.07,-.09);
                const FVector2D ShrubPoint = Site.Center+Understory*Site.Radius;
                const float Height = Random.FRandRange(82,152);
                if (Site.bInterior ? ClearanceAt(ShrubPoint) > 180 : NorthLinkDistance(ShrubPoint) > 380)
                {
                    Shrub(FVector(ShrubPoint,HeightAt(Understory)),Height);
                }
            }
        }
    }

    auto* GrassBanks = NewObject<UProceduralMeshComponent>(this);
    GrassBanks->SetupAttachment(ParkRoot);
    GrassBanks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GrassBanks->SetCastShadow(false);
    GrassBanks->CreateMeshSection_LinearColor(0,GroveMesh.Vertices,GroveMesh.Indices,
        GroveMesh.Normals,GroveMesh.UVs,{},{},false);
    GrassBanks->CreateMeshSection_LinearColor(1,LawnMesh.Vertices,LawnMesh.Indices,
        LawnMesh.Normals,LawnMesh.UVs,{},{},false);
    if (MeadowSurface || TurfSurface)
    {
        auto* Finish = UMaterialInstanceDynamic::Create(MeadowSurface ? MeadowSurface : TurfSurface,GrassBanks);
        Finish->SetVectorParameterValue(TEXT("Tint"),MeadowSurface ? FLinearColor(.88,.95,.85) : FLinearColor(FColor(107,125,67)));
        GrassBanks->SetMaterial(0,Finish);
        GrassBanks->SetMaterial(1,MeadowSurface ? MeadowSurface.Get() : Finish);
    }
    GrassBanks->RegisterComponent();
}
