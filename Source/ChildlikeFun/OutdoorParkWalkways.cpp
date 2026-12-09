#include "OutdoorParkMode.h"
#include "OutdoorParkLayout.h"
#include "SceneryProp.h"
#include "Camera/CameraActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
using OutdoorParkLayout::RingRadius;
constexpr double RampWidth = 550.0;
constexpr double RingWidth = 460.0;
constexpr TCHAR BenchMesh[] = TEXT("/Game/RealScenery/Bench/painted_wooden_bench/StaticMeshes/painted_wooden_bench");
constexpr TCHAR LampMesh[] = TEXT("/Game/RealScenery/LampPost/street_lamp_01/StaticMeshes/street_lamp_01");

FVector Bearing(double Angle)
{
    return FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0);
}

struct FGroundSurface
{
    TArray<FVector> Points;
    TArray<int32> Triangles;

    void Strip(TConstArrayView<FVector> Axis, double Left, double Right, double Height)
    {
        const int32 Base = Points.Num();
        const bool bCircuit = Axis.Num() > 2 && Axis[0].Equals(Axis.Last());
        for (int32 i = 0; i < Axis.Num(); ++i)
        {
            const FVector& Before = Axis[i == 0 && bCircuit ? Axis.Num() - 2 : FMath::Max(0, i - 1)];
            const FVector& After = Axis[i == Axis.Num() - 1 && bCircuit ? 1 : FMath::Min(Axis.Num() - 1, i + 1)];
            const FVector Across = FVector::CrossProduct(FVector::UpVector, (After - Before).GetSafeNormal2D());
            Points.Add(Axis[i] + Across * Left + FVector(0, 0, Height));
            Points.Add(Axis[i] + Across * Right + FVector(0, 0, Height));
            if (i > 0)
            {
                const int32 A = Base + (i - 1) * 2;
                Triangles.Append({A, A + 1, A + 3, A, A + 3, A + 2});
            }
        }
    }

    void Section(UProceduralMeshComponent* Mesh, int32 Index) const
    {
        TArray<FVector2D> UVs;
        UVs.Reserve(Points.Num());
        for (const FVector& P : Points)
        {
            UVs.Emplace(P.X / 100, P.Y / 100);
        }
        TArray<FVector> Normals;
        Normals.Init(FVector::UpVector, Points.Num());
        Mesh->CreateMeshSection_LinearColor(Index, Points, Triangles, Normals, UVs, {}, {}, false);
    }
};

UMaterialInstanceDynamic* TintMaterial(UMaterialInterface* Base, UObject* Owner, FLinearColor Tint)
{
    if (!Base)
    {
        return nullptr;
    }
    auto* Material = UMaterialInstanceDynamic::Create(Base, Owner);
    Material->SetVectorParameterValue(TEXT("Tint"), Tint);
    return Material;
}
}

void AOutdoorParkMode::FanPalm(FVector Ground, double Scale, double Yaw)
{
    if (!ParkPalms)
    {
        auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/RealScenery/Palms/FanPalm/StaticMeshes/FanPalm"));
        if (!ensure(Mesh))
        {
            return;
        }
        ParkPalms = NewObject<UInstancedStaticMeshComponent>(this);
        ParkPalms->SetupAttachment(ParkRoot);
        ParkPalms->SetStaticMesh(Mesh);
        ParkPalms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        ParkPalms->SetCanEverAffectNavigation(false);
        ParkPalms->SetCullDistances(12900, 16900);
        ParkPalms->RegisterComponent();
    }
    ParkPalms->AddInstance(FTransform(FRotator(0, Yaw, 0), Ground, FVector(Scale)));
}

void AOutdoorParkMode::GardenBed(FVector Center, FVector2D Radius, FRotator Facing, int32 Seed, bool bPalm)
{
    FRandomStream Random(Seed);
    const auto Local = [&](double X, double Y, double Z)
    {
        return Center + Facing.RotateVector(FVector(X, Y, Z));
    };
    const double Height = Random.FRandRange(29, 47);
    const int32 Segments = FMath::Max(12, FMath::CeilToInt(UE_PI * (Radius.X + Radius.Y) / 90));
    TArray<FVector> Border;
    FGroundSurface Soil;
    Soil.Points.Add(Local(0, 0, Height - 5));
    for (int32 Index = 0; Index <= Segments; ++Index)
    {
        const double A = Index == Segments ? 0 : Index * UE_DOUBLE_TWO_PI / Segments;
        const double Irregular = 1 + FMath::Sin(3 * A + Seed * .37) * .065 + FMath::Sin(2 * A) * .045;
        const double X = FMath::Cos(A) * Radius.X * Irregular;
        const double Y = FMath::Sin(A) * Radius.Y * Irregular;
        Border.Add(Local(X, Y, 0));
        Soil.Points.Add(Local(X, Y, Height - 5));
        if (Index > 0)
        {
            Soil.Triangles.Append({0, Index + 1, Index});
        }
    }
    auto* Topsoil = NewObject<UProceduralMeshComponent>(this);
    Topsoil->SetupAttachment(ParkRoot);
    Topsoil->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Topsoil->SetCastShadow(false);
    Soil.Section(Topsoil, 0);
    if (auto* Mulch = TintMaterial(ConcreteSurface, Topsoil, FLinearColor(.24f, .15f, .085f)))
    {
        Topsoil->SetMaterial(0, Mulch);
    }

    TArray<FVector> Wall, WallNormals;
    TArray<int32> WallIndices;
    TArray<FVector2D> WallUVs;
    double Station = 0;
    for (int32 Index = 1; Index < Border.Num(); ++Index)
    {
        const FVector Delta = Border[Index] - Border[Index - 1];
        const FVector Middle = (Border[Index] + Border[Index - 1]) * .5;
        const FVector A = Border[Index - 1] + (Border[Index - 1] - Center).GetSafeNormal2D() * 10;
        const FVector B = Border[Index] + (Border[Index] - Center).GetSafeNormal2D() * 10;
        const FVector Normal = FVector::CrossProduct(B - A, FVector::UpVector).GetSafeNormal();
        const int32 First = Wall.Num();
        const double Next = Station + FVector::Distance(A, B);
        Wall.Append({A - FVector(0,0,1), B - FVector(0,0,1), B + FVector(0,0,Height), A + FVector(0,0,Height)});
        WallNormals.Append({Normal, Normal, Normal, Normal});
        WallUVs.Append({{Station / 100, Height / 100}, {Next / 100, Height / 100}, {Next / 100, 0}, {Station / 100, 0}});
        WallIndices.Append({First, First + 2, First + 1, First, First + 3, First + 2});
        Station = Next;
        RoundedBox(Index % 7 == 0 ? EColor::Sand : EColor::Concrete, Middle + FVector(0,0,Height),
            {Delta.Size() - 1.2, 32, 11}, Delta.Rotation());
    }
    Topsoil->CreateMeshSection_LinearColor(1, Wall, WallIndices, WallNormals, WallUVs, {}, {}, false);
    Topsoil->SetMaterial(1, TintMaterial(ConcreteSurface, Topsoil, FLinearColor(.72f, .66f, .55f)));
    Topsoil->RegisterComponent();
    if (bPalm)
    {
        FanPalm(Local(-Radius.X * .26, Radius.Y * .12, Height - 9),
            Random.FRandRange(.78,1.29), Random.FRandRange(-180,180));
        FanPalm(Local(Radius.X * .27, -Radius.Y * .32, Height - 9),
            Random.FRandRange(.68,1.01), Random.FRandRange(-180,180));
    }
    else
    {
        Tree(Local(-Radius.X * .16, 0, Height - 6), Random.FRandRange(.97,1.38), Seed % 4 == 0);
    }
    const int32 Shrubs = FMath::Max(5, FMath::CeilToInt(Radius.X / 49));
    for (int32 Plant = 0; Plant < Shrubs; ++Plant)
    {
        const double T = (Plant + .5) / Shrubs * 2 - 1;
        const double Y = Radius.Y * Random.FRandRange(.26,.62) * (Plant % 2 == 0 ? -1 : 1)
            * FMath::Sqrt(FMath::Max(.12, 1-T*T));
        Shrub(Local(Radius.X * T*.85, Y, Height - 5), Random.FRandRange(80,157));
        if (Radius.Y > 160 && Plant % 2 == 0)
        {
            Shrub(Local(Radius.X * T*.83, -Y * 1.1, Height - 5), Random.FRandRange(62,95));
        }
    }
}

void AOutdoorParkMode::RestShelter(FVector Ground, FRotator Facing)
{
    const auto Local = [&](double X, double Y, double Z)
    {
        return Ground + Facing.RotateVector(FVector(X,Y,Z));
    };
    RoundedBox(EColor::Concrete, Local(0,0,13), {591,447,26}, Facing);
    Box(EColor::Paving, Local(0,0,28), {561,421,6}, Facing);
    for (double X : {-242.0, 0.0, 242.0})
    {
        for (double Y : {-169.0,169.0})
        {
            Box(EColor::Concrete, Local(X,Y,43), {35,35,28}, Facing);
            Tube(EColor::Teal, Local(X,Y,55), Local(X,Y,309), 14);
            Tube(EColor::Teal, Local(X,Y,263), Local(X + (X > 0 ? -61 : 61),Y,307), 6);
        }
    }
    constexpr int32 Across = 12;
    constexpr int32 Lengthwise = 10;
    const auto RidgeZ = [](double AcrossRatio)
    {
        return 309 + 48 * (1.0 - AcrossRatio * AcrossRatio);
    };
    for (double X : {-265.0, -135.0, 0.0, 135.0, 265.0})
    {
        for (int32 Span = 0; Span < Across; ++Span)
        {
            const double A = Span * 2.0 / Across - 1;
            const double B = (Span + 1) * 2.0 / Across - 1;
            Tube(EColor::Teal, Local(X, A * 194, RidgeZ(A)),
                Local(X, B * 194, RidgeZ(B)), 5.5);
        }
    }
    auto* Roof = NewObject<UProceduralMeshComponent>(this);
    Roof->SetupAttachment(ParkRoot);
    Roof->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    for (int32 Side = 0; Side < 2; ++Side)
    {
        TArray<FVector> Points, Normals;
        TArray<FVector2D> UVs;
        TArray<int32> Triangles;
        for (int32 R = 0; R <= Lengthwise; ++R)
        {
            const double T = double(R) / Lengthwise;
            for (int32 C = 0; C <= Across; ++C)
            {
                const double A = C * 2.0 / Across - 1;
                const double Sag = FMath::Square(FMath::Sin(T * UE_DOUBLE_TWO_PI)) * (1 - .6 * A*A);
                Points.Add(Local(T * 548 - 274, A * 197, RidgeZ(A) + (Side == 0 ? 5 : 4) - 8*Sag));
                FVector Normal(0, 96.0 * A / 197, 1);
                Normals.Add(Facing.RotateVector(Normal.GetSafeNormal() * (Side == 0 ? 1 : -1)));
                UVs.Emplace(T * 4, A * 2);
                if (R > 0 && C > 0)
                {
                    const int32 D = Points.Num() - 1;
                    const int32 B = D - Across - 1;
                    Triangles.Append(Side == 0
                        ? TArray<int32>{B - 1, B, D, B - 1, D, D - 1}
                        : TArray<int32>{B - 1, D, B, B - 1, D - 1, D});
                }
            }
        }
        Roof->CreateMeshSection_LinearColor(Side, Points, Triangles, Normals, UVs, {}, {}, false);
        if (auto* Canvas = TintMaterial(Surface, Roof, Side == 0
            ? FLinearColor(.58f,.21f,.075f) : FLinearColor(.57f,.29f,.11f)))
        {
            Canvas->SetScalarParameterValue(TEXT("Roughness"), .86f);
            Roof->SetMaterial(Side, Canvas);
        }
    }
    Roof->RegisterComponent();
    for (double Seat : {-110.0,110.0})
    {
        PlaceSceneryProp(ParkRoot, BenchMesh, Local(Seat,81,31), Facing.Yaw - 90, 1.0f);
    }
}

void AOutdoorParkMode::BuildEntryAvenue()
{
    auto* Avenue = NewObject<UProceduralMeshComponent>(this);
    Avenue->SetupAttachment(ParkRoot);
    Avenue->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Avenue->SetCastShadow(false);
    TArray<FVector> Axis;
    const double AvenueStart = OutdoorParkLayout::EntryGateX + 350;
    const double AvenueEnd = -1960;
    for (int32 Step = 0; Step <= 72; ++Step)
    {
        const double T = Step / 72.0;
        Axis.Emplace(FMath::Lerp(AvenueStart, AvenueEnd, T), -175 * FMath::Sin(UE_DOUBLE_TWO_PI * T), 0);
    }
    FGroundSurface Course, Verge;
    Course.Strip(Axis,-642,642,19);
    RegisterParkFootpath(Axis, 607);
    Course.Section(Avenue,0);
    Verge.Strip(Axis,-687,-642,19.4);
    Verge.Strip(Axis,642,687,19.4);
    Verge.Section(Avenue,1);
    Avenue->SetMaterial(0, PavingSurface);
    Avenue->SetMaterial(1, TintMaterial(ConcreteSurface, Avenue, FLinearColor(.59f,.39f,.24f)));
    Avenue->RegisterComponent();

    BuildParkFrontage({-14750,1560,0},{-14750,467,0},FRotator(0,90,0),1);
    BuildParkFrontage({-10450,-1550,0},{-10450,-542,0},FRotator(0,-90,0),2);
    BuildParkFrontage({-7170,1640,0},{-7170,595,0},FRotator(0,90,0),0);

    for (double Side : {-1.0,1.0})
    {
        for (int32 Bay = 0; Bay < 9; ++Bay)
        {
            const double X = FMath::Lerp(AvenueStart + 650, AvenueEnd - 1740, Bay / 8.0);
            const double T = (X - AvenueStart) / (AvenueEnd - AvenueStart);
            const double Offset = -175 * FMath::Sin(UE_DOUBLE_TWO_PI * T);
            const double Y = Offset + Side * (1000 + 85 * FMath::Sin(Bay * 1.93));
            if ((Side > 0 && (FMath::Abs(X+14750) < 940 || FMath::Abs(X+7170) < 940))
                || (Side < 0 && FMath::Abs(X+10450) < 870))
            {
                continue;
            }
            const bool bPalm = Bay % 2 == 0;
            GardenBed({X,Y,9}, {Bay % 2 == 0 ? 549.0 : 422.0, 195 + (Bay % 4) * 18.0},
                FRotator(0, Side * FMath::Sin(Bay * 1.9) * 11, 0), 519 + Bay + (Side > 0 ? 37 : 0), bPalm);
            if (Bay % 2 == 0)
            {
                PlaceSceneryProp(ParkRoot, LampMesh, {X + 620, Offset + Side * 798,9}, Side > 0 ? 90 : -90, .91f);
            }
        }
        const FRotator Facing(0, Side < 0 ? 180 : 0, 0);
        RestShelter({-4150,175 + Side * 1240,9}, Facing);
        const FVector Link[] = {{-4140,175 + Side * 606,0}, {-4140,175 + Side * 1060,0}};
        auto* Landing = NewObject<UProceduralMeshComponent>(this);
        Landing->SetupAttachment(ParkRoot);
        Landing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        FGroundSurface Pad;
        Pad.Strip(Link,-235,235,19.6);
        Pad.Section(Landing,0);
        Landing->SetMaterial(0, PavingSurface);
        Landing->RegisterComponent();
    }
}

void AOutdoorParkMode::BuildCoasterPromenade()
{
    using OutdoorParkLayout::CoasterPromenade;
    constexpr double HalfWidth = 161;
    auto* Surfaces = NewObject<UProceduralMeshComponent>(this);
    Surfaces->SetupAttachment(ParkRoot);
    Surfaces->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Surfaces->SetCastShadow(false);

    FGroundSurface Path, Curb;
    Path.Strip(CoasterPromenade, -HalfWidth, HalfWidth, 18.8);
    Curb.Strip(CoasterPromenade, -HalfWidth-19, -HalfWidth, 20);
    Curb.Strip(CoasterPromenade, HalfWidth, HalfWidth+19, 20);
    RegisterParkFootpath(CoasterPromenade, HalfWidth-27);
    Path.Section(Surfaces, 0);
    Curb.Section(Surfaces, 1);
    Surfaces->SetMaterial(0, PavingSurface);
    Surfaces->SetMaterial(1, TintMaterial(ConcreteSurface, Surfaces, FLinearColor(.84f,.76f,.65f)));

    // The irregular shoreline covers the level ground with a shallow, contained lagoon.
    const FVector LakeCenter(4650, 9470, 18);
    FGroundSurface Water;
    Water.Points.Add(LakeCenter);
    constexpr int32 Sides = 64;
    FVector Last;
    for (int32 Index = 0; Index <= Sides; ++Index)
    {
        const double A = Index * UE_DOUBLE_TWO_PI / Sides;
        const double Break = 1 + .083 * FMath::Sin(A*3+.44) + .044 * FMath::Cos(A*5);
        const FVector Edge = LakeCenter + FVector(FMath::Cos(A)*2360, FMath::Sin(A)*1030,0)*Break;
        Water.Points.Add(Edge);
        if (Index > 0)
        {
            Water.Triangles.Append({0, Index+1, Index});
            const FVector Delta = Edge - Last;
            RoundedBox(EColor::Concrete, (Edge+Last)*.5 + FVector(0,0,6),
                {Delta.Size()+3,38,22}, Delta.Rotation());
        }
        if ((Index >= 2 && Index <= 27 && Index%4 == 2) || Index == 43 || Index == 57)
        {
            const FVector Seat = Edge + (Edge-LakeCenter).GetSafeNormal2D()*35 - FVector(0,0,15);
            PlaceSceneryProp(ParkRoot, TEXT("/Game/RealScenery/FlumeBoulder/Boulder/StaticMeshes/Boulder"),
                Seat, Index*31, .52f+.14f*(Index%3));
        }
        Last = Edge;
    }
    Water.Section(Surfaces, 2);
    auto* LakeFinish = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Materials/ParkWaterEffects/LagoonWater.LagoonWater"));
    Surfaces->SetMaterial(2, LakeFinish ? LakeFinish : WaterSurface.Get());
    Surfaces->RegisterComponent();

    // Inland viewing bays widen the promenade without bringing walkers beneath the lower rails.
    struct FLookout
    {
        FVector Point;
        FVector2D Size;
    };
    const FLookout Lookouts[] = {
        {{3260,8230,0}, {660,400}},
        {{5720,8250,0}, {620,390}},
    };
    for (int32 Bay = 0; Bay < UE_ARRAY_COUNT(Lookouts); ++Bay)
    {
        const auto& [Point, Size] = Lookouts[Bay];
        Box(EColor::Concrete, Point + FVector(0,0,10), {Size.X+24,Size.Y+24,16});
        const int32 Planks = FMath::FloorToInt(Size.Y / 25);
        for (int32 Index = 0; Index < Planks; ++Index)
        {
            const double Y = (Index - (Planks-1)*.5)*25;
            RoundedBox(EColor::Wood,
                Point + FVector(0,Y,20), {Size.X,24.1,4});
        }
        const double Half = Size.X*.5;
        const double Depth = Size.Y*.5;
        const FVector BayAxis[] = {Point - FVector(Half-105,34,0), Point + FVector(Half-105,34,0)};
        RegisterParkFootpath(BayAxis, 99);
        const FVector Rail = Point + FVector(0,Depth-10,22);
        Fence(Rail - FVector(Half-10,0,0), Rail + FVector(Half-10,0,0), 102);
        Tube(EColor::Wood, Rail + FVector(-Half+8,0,107), Rail + FVector(Half-8,0,107), 10);
        for (double Side : {-1.0,1.0})
        {
            const FVector End = Rail + FVector(Side*(Half-10),0,0);
            Fence(End, End - FVector(0,147,0), 102);
        }
        PlaceSceneryProp(ParkRoot, BenchMesh, Point + FVector(0,97,23), 90, 1.05f);
        PlaceSceneryProp(ParkRoot, LampMesh, Point + FVector(-Half+30,-94,19), 0, .85f);
    }

    const FVector Banks[] = {
        {1890,8630,7}, {2450,10290,7}, {3520,11230,7},
        {5430,11220,7}, {6760,10260,7}, {7310,9440,7},
        {2620,7690,7}, {4620,7630,7}, {6200,7780,7},
    };
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Banks); ++Index)
    {
        GardenBed(Banks[Index], {265.0 + 43*(Index % 3),138.0+29*(Index % 2)},
            FRotator(0,19*Index-24,0), 537+Index*13, Index % 3 != 1);
    }
    for (const FVector Lamp : {FVector(1340,7830,9), FVector(4450,7790,9),
        FVector(6900,8180,9), FVector(7970,8730,9)})
    {
        PlaceSceneryProp(ParkRoot, LampMesh, Lamp, 105, .87f);
    }
}

void AOutdoorParkMode::BuildWoodlandTrail()
{
    const auto& Axis = OutdoorParkLayout::WoodlandTrail;
    constexpr double HalfWidth = 198;
    auto* Trail = NewObject<UProceduralMeshComponent>(this);
    Trail->SetupAttachment(ParkRoot);
    Trail->SetCastShadow(false);
    Trail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FGroundSurface Course, Edges;
    Course.Strip(Axis, -HalfWidth, HalfWidth, 21.2);
    Edges.Strip(Axis, -HalfWidth-23, -HalfWidth, 22);
    Edges.Strip(Axis, HalfWidth, HalfWidth+23, 22);
    Course.Section(Trail,0);
    Edges.Section(Trail,1);
    Trail->SetMaterial(0, TintMaterial(ConcreteSurface, Trail, FLinearColor(.69f,.56f,.41f)));
    Trail->SetMaterial(1, TintMaterial(ConcreteSurface, Trail, FLinearColor(.83f,.77f,.61f)));
    Trail->RegisterComponent();
    RegisterParkFootpath(Axis, HalfWidth-27);

    // Shade varies along the outer hillside. Keep the inside of each turn open.
    for (int32 Index = 2; Index < UE_ARRAY_COUNT(Axis)-1; ++Index)
    {
        const FVector Along = (Axis[Index+1] - Axis[Index-1]).GetSafeNormal2D();
        const FVector Across = FVector::CrossProduct(FVector::UpVector, Along);
        const FVector Outer = Axis[Index] - Across*382 + FVector(0,0,7);
        const FVector Inner = Axis[Index] + Across*358 + FVector(0,0,8);
        if (Index == 5 || Index == 9 || Index == 13)
        {
            const FVector Rest = Axis[Index] - Across*550;
            const FVector Approach[] = {Axis[Index], Axis[Index]-Across*372};
            RegisterParkFootpath(Approach, 100);
            Box(EColor::Paving, Axis[Index] - Across*304 + FVector(0,0,11), {440,418,20}, Along.Rotation());
            RestShelter(Rest + FVector(0,0,6), Along.Rotation());
            PlaceSceneryProp(ParkRoot, LampMesh, Inner, 15, .87f);
        }
        else
        {
            GardenBed(Outer, {285.0+58*(Index%3), 122.0+16*(Index%2)}, Along.Rotation(),
                1409+Index*11, Index%3 == 0);
        }
        if (Index % 2 == 0)
        {
            PlaceSceneryProp(ParkRoot, LampMesh, Inner, Along.Rotation().Yaw, .87f);
            Shrub(Inner + Along*104, 94);
        }
    }

    const auto DirectionSign = [&](int32 Index, double Side, const TCHAR* Caption)
    {
        const FVector Heading = (Axis[Index+1] - Axis[Index-1]).GetSafeNormal2D();
        const FVector Across = FVector::CrossProduct(FVector::UpVector, Heading);
        const FVector Post = Axis[Index] + Across*Side*253;
        RoundedBox(EColor::Concrete, Post + FVector(0,0,29), {42,42,28});
        Box(EColor::Wood, Post + FVector(0,0,88), {13,13,130});
        Sign(Post + FVector(0,0,173), Caption, (-Heading).Rotation());
    };
    DirectionSign(1,1,TEXT("碰碰车"));
    DirectionSign(14,-1,TEXT("碰碰车"));
    const FVector ReturnSign = Axis[15] + FVector(-185,-199,174);
    Box(EColor::Wood, ReturnSign - FVector(0,0,74), {13,13,147});
    Sign(ReturnSign, TEXT("激流勇进"), (Axis[16]-Axis[15]).Rotation());
}

void AOutdoorParkMode::BuildFamilyPromenade()
{
    const auto& Axis = OutdoorParkLayout::FamilyPromenade;
    constexpr double HalfWidth = 237;
    auto* Promenade = NewObject<UProceduralMeshComponent>(this);
    Promenade->SetupAttachment(ParkRoot);
    Promenade->SetCastShadow(false);
    Promenade->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FGroundSurface Pavers, Inlay;
    Pavers.Strip(Axis,-HalfWidth,HalfWidth,22.5);
    for (double Side : {-1.0,1.0})
    {
        Inlay.Strip(Axis,Side*HalfWidth-13,Side*HalfWidth+13,22.9);
    }
    Pavers.Section(Promenade,0);
    Inlay.Section(Promenade,1);
    Promenade->SetMaterial(0,PavingSurface);
    Promenade->SetMaterial(1,TintMaterial(ConcreteSurface,Promenade,FLinearColor(.62f,.36f,.23f)));
    Promenade->RegisterComponent();
    RegisterParkFootpath(Axis,HalfWidth-31);

    for (int32 Index : {1,2,6,7,8,9,10,12,13})
    {
        const FVector Along = (Axis[Index+1]-Axis[Index-1]).GetSafeNormal2D();
        const FVector Across = FVector::CrossProduct(FVector::UpVector,Along);
        const double Side = Index%2 == 0 ? -1 : 1;
        const FVector Garden = Axis[Index] + Across*Side*445 + FVector(0,0,9);
        GardenBed(Garden,{299.0+Index%3*47,155},Along.Rotation(),1720+Index*37,Index%3!=0);
        const FVector Lamp = Axis[Index] - Across*Side*289 + Along*105 + FVector(0,0,8);
        PlaceSceneryProp(ParkRoot,LampMesh,Lamp,Along.Rotation().Yaw,.93f);
        if (Index == 8 || Index == 12)
        {
            const FVector Stop = Axis[Index] - Across*Side*582;
            const FVector Link[] = {Axis[Index],Stop + Across*Side*184};
            RegisterParkFootpath(Link,102);
            Box(EColor::Paving,Stop + Across*Side*263 + FVector(0,0,12),{436,415,20},Along.Rotation());
            RestShelter(Stop + FVector(0,0,9),Along.Rotation());
        }
    }

    const FVector First = Axis[4] + FVector(-312,128,0);
    for (double H : {25.0,99.0})
    {
        Box(EColor::Wood,First + FVector(0,0,H),{23,25,H<30 ? 39.0 : 148.0});
    }
    Sign(First + FVector(0,0,198),TEXT("旋转木马"),FRotator(0,90,0));
    Sign(First + FVector(0,0,132),TEXT("碰碰车"),FRotator(0,-90,0));
}

void AOutdoorParkMode::BuildParkWalkways(TConstArrayView<FVector> Centers)
{
    FGroundSurface Paving, Granite;
    constexpr int32 PlazaSegments = 96;
    Paving.Points.Emplace(0,0,33);
    for (int32 Segment = 0; Segment < PlazaSegments; ++Segment)
    {
        Paving.Points.Add(Bearing(Segment*UE_DOUBLE_TWO_PI/PlazaSegments)*1710+FVector(0,0,33));
        Paving.Triangles.Append({0,(Segment+1)%PlazaSegments+1,Segment+1});
    }
    TArray<FVector> Ring;
    constexpr int32 ArcSteps = 104;
    for (int32 Step = 0; Step <= ArcSteps; ++Step)
    {
        const double A = Step == ArcSteps ? 0 : Step * UE_DOUBLE_TWO_PI / ArcSteps;
        Ring.Add(Bearing(A) * (RingRadius + 120 * FMath::Sin(2 * A)));
    }
    Paving.Strip(Ring, -RingWidth*.5, RingWidth*.5, 16);
    RegisterParkFootpath(Ring, RingWidth*.5 - 30);
    Granite.Strip(Ring, -RingWidth*.5-28, -RingWidth*.5, 16.4);
    Granite.Strip(Ring, RingWidth*.5, RingWidth*.5+28, 16.4);

    const double LandingLengths[] = {420, 1060, 350, 340, 670, 794, 560, 940, 600};
    TArray<double> SpokeAngles;
    for (int32 Index = 0; Index < Centers.Num(); ++Index)
    {
        const FVector Along = Centers[Index].GetSafeNormal2D();
        SpokeAngles.Add(FMath::Atan2(Along.Y, Along.X));
        const FView& View = Views[Index + 1];
        // The wheel's public approach meets the forecourt before the station camera.
        const FVector Eye = Index == 1 ? Centers[Index] + FVector(-3480,-520,0)
            : FVector(View.Eye.X, View.Eye.Y, 0);
        const FVector TowardRide = Index == 1 ? (Centers[Index] - Eye).GetSafeNormal2D()
            : (View.LookAt - View.Eye).GetSafeNormal2D();
        const FVector Start = Along * 2040;
        const FVector Join = Along * (RingRadius - 330);
        const double Curve = FMath::Min(1750.0, FVector::Distance(Eye, Join) * .42);
        const FVector StartTangent = Along * (Curve * 3);
        const FVector EndTangent = TowardRide * (Curve * 3);
        TArray<FVector> Path{Start, Along * 2320};
        for (int32 Step = 0; Step <= 16; ++Step)
        {
            Path.Add(FMath::CubicInterp(Join, StartTangent, Eye, EndTangent, Step / 16.0));
        }
        Path.Add(Eye + TowardRide * LandingLengths[Index]);
        Paving.Strip(Path, -RampWidth*.5, RampWidth*.5, 17.3);
        RegisterParkFootpath(Path, RampWidth*.5 - 30);
        Granite.Strip(Path, -RampWidth*.5-19, -RampWidth*.5, 17.5);
        Granite.Strip(Path, RampWidth*.5, RampWidth*.5+19, 17.5);
        const FVector Tangent = FVector::CrossProduct(FVector::UpVector, Along);
        const double GardenSide = Index % 2 ? -1.0 : 1.0;
        const FVector GardenCenter = Along * (4640 + (Index % 3)*300) + Tangent * (GardenSide*610);
        GardenBed(GardenCenter + FVector(0,0,9), {469,210}, Along.Rotation(), 636 + Index, Index % 3 == 0);
        const FVector Verge = GardenCenter - Tangent*(GardenSide*237) - Along*88;
        PlaceSceneryProp(ParkRoot, BenchMesh, Verge + FVector(0,0,10), (Tangent*GardenSide).Rotation().Yaw, 1.0f);

        if (Index == 4 || Index == 5 || Index == 8)
        {
            const FVector Across = FVector::CrossProduct(FVector::UpVector, TowardRide);
            const double Sign = Index == 5 ? -1 : 1;
            const FVector Garden = Eye + TowardRide * 345 + Across * Sign * 476;
            GardenBed(Garden + FVector(0,0,9), {275,111}, TowardRide.Rotation(), 171 + Index, false);
        }
    }
    BuildCoasterPromenade();
    BuildWoodlandTrail();
    BuildFamilyPromenade();
    const auto BuildOuterAvenue = [&](TConstArrayView<FVector> Path, const TCHAR* Destination)
    {
        constexpr double HalfWidth = 285;
        Paving.Strip(Path,-HalfWidth,HalfWidth,18.3);
        Granite.Strip(Path,-HalfWidth-22,-HalfWidth,18.5);
        Granite.Strip(Path,HalfWidth,HalfWidth+22,18.5);
        RegisterParkFootpath(Path,HalfWidth-31);
        for (int32 Index = 2; Index < Path.Num()-2; Index += 2)
        {
            const FVector Along = (Path[Index+1]-Path[Index-1]).GetSafeNormal2D();
            const FVector Across = FVector::CrossProduct(FVector::UpVector,Along);
            const FRotator Facing = Along.Rotation();
            GardenBed(Path[Index]+Across*436+FVector(0,0,9),{292,123},Facing,2140+Index,Index%4 == 0);
            PlaceSceneryProp(ParkRoot,LampMesh,Path[Index]-Across*327+FVector(0,0,9),Facing.Yaw,1.0f);
        }
        const int32 Turn = Path.Num()-3;
        const FVector Heading = (Path[Turn+1]-Path[Turn]).GetSafeNormal2D();
        const FVector Across = FVector::CrossProduct(FVector::UpVector,Heading);
        const FVector Post = Path[Turn]-Across*323;
        Box(EColor::Wood,Post+FVector(0,0,111),{16,16,198});
        Sign(Post+FVector(0,0,216),Destination,(-Heading).Rotation());
    };
    BuildOuterAvenue(OutdoorParkLayout::GardenAvenue,TEXT("飞椅"));
    BuildOuterAvenue(OutdoorParkLayout::ThrillAvenue,TEXT("海盗船"));
    SpokeAngles.Add(-UE_PI);
    SpokeAngles.Sort();
    for (int32 Index = 0; Index < SpokeAngles.Num(); ++Index)
    {
        const double A = SpokeAngles[Index];
        const double B = Index + 1 < SpokeAngles.Num() ? SpokeAngles[Index + 1] : SpokeAngles[0] + UE_DOUBLE_TWO_PI;
        if (B - A < .41)
        {
            continue;
        }
        const FVector Radial = Bearing((A+B)*.5);
        const FVector Across = FVector::CrossProduct(FVector::UpVector, Radial);
        const FVector Bed = Radial * (2780 + 190 * FMath::Sin(Index * 1.86)) + FVector(0,0,9);
        const double HalfLength = FMath::Clamp(1260 * (B - A) - 260,261.0,748.0);
        GardenBed(Bed, {HalfLength, 188 + 55 * FMath::Square(FMath::Sin(Index*1.50))},
            Across.Rotation(), 199 + Index, Index % 3 != 1);
        if (B - A > .57)
        {
            const FVector Rest = Bed - Radial * 292;
            const FVector Pad[] = {Rest - Across * 147, Rest + Across * 147};
            Paving.Strip(Pad, -104, 104, 15.8);
            PlaceSceneryProp(ParkRoot, BenchMesh, Rest + FVector(0,0,17), (-Radial).Rotation().Yaw, 1.0f);
        }
    }

    const FVector CourtLink[] = {{6320,1580,0}, {6580,1840,0}, {6900,2350,0},
        {7510,2445,0}, {7820,2580,0}};
    Paving.Strip(CourtLink,-175,175,18.1);
    RegisterParkFootpath(CourtLink, 145);
    Granite.Strip(CourtLink,-197,-175,18.2);
    Granite.Strip(CourtLink,175,197,18.2);
    GardenBed({6800,2700,9}, {430,253}, FRotator(0,36,0), 881, true);
    GardenBed({7330,1940,9}, {498,173}, FRotator(0,8,0), 887, false);
    GardenBed({8130,2350,9}, {586,225}, FRotator(0,47,0), 913, true);
    RestShelter({7560,2790,9}, FRotator(0,189,0));
    PlaceSceneryProp(ParkRoot, LampMesh, {7020,2190,9}, 70, .87f);
    BuildParkFrontage({8230,3240,0},{7800,2550,0},FRotator(0,69,0),3);

    auto* Walkways = NewObject<UProceduralMeshComponent>(this);
    Walkways->SetupAttachment(ParkRoot);
    Walkways->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Walkways->SetCastShadow(false);
    Paving.Section(Walkways,0);
    Granite.Section(Walkways,1);
    if (auto* Pavement = TintMaterial(PavingSurface, Walkways, FLinearColor(.96f,.93f,.86f)))
    {
        Walkways->SetMaterial(0, Pavement);
    }
    if (auto* Curb = TintMaterial(ConcreteSurface, Walkways, FLinearColor(.53f,.47f,.37f)))
    {
        Walkways->SetMaterial(1, Curb);
    }
    Walkways->RegisterComponent();
}

void AOutdoorParkMode::BuildParadeWalk()
{
    using namespace OutdoorParkLayout;
    auto* Mesh = NewObject<UProceduralMeshComponent>(this);
    Mesh->SetupAttachment(ParkRoot);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCastShadow(false);
    FGroundSurface Road, Curb, Inlay;

    TArray<FVector> Circuit;
    Circuit.Reserve(ParadeSections+1);
    for (int32 Section = 0; Section <= ParadeSections; ++Section)
    {
        Circuit.Add(ParadePoint(Section));
    }
    Road.Strip(Circuit,-ParadeHalfWidth,ParadeHalfWidth,18);
    RegisterParkFootpath(Circuit,ParadeHalfWidth-25);
    for (double Side : {-1.0,1.0})
    {
        Curb.Strip(Circuit,Side*ParadeHalfWidth-18,Side*ParadeHalfWidth+18,18.7);
        Inlay.Strip(Circuit,Side*365-11,Side*365+11,18.3);
    }

    const TConstArrayView<FVector> Approaches[] = {ParadeWestLink,ParadeNorthLink,ParadeEastLink,ParadeSouthLink};
    const TCHAR* Destinations[] = {TEXT("入口"),TEXT("激流勇进"),TEXT("摩天轮"),TEXT("海盗船")};
    for (int32 Route = 0; Route < UE_ARRAY_COUNT(Approaches); ++Route)
    {
        const auto Path = Approaches[Route];
        Road.Strip(Path,-310,310,19.2);
        Inlay.Strip(Path,-319,-300,19.45);
        Inlay.Strip(Path,300,319,19.45);
        RegisterParkFootpath(Path,285);
        const FVector Along = (Path[1]-Path[0]).GetSafeNormal2D();
        const FVector Across = FVector::CrossProduct(FVector::UpVector,Along);
        const FVector Post = FMath::Lerp(Path[0],Path[1],.34) + Across*358;
        Box(EColor::Concrete,Post+FVector(0,0,29),{64,64,35});
        Box(EColor::Wood,Post+FVector(0,0,116),{16,18,178});
        Sign(Post+FVector(0,0,216),Destinations[Route],(-Along).Rotation(),.88);
        for (int32 Point = 1; Point < Path.Num()-1; ++Point)
        {
            const FVector Heading = (Path[Point+1]-Path[Point-1]).GetSafeNormal2D();
            const FVector Edge = FVector::CrossProduct(FVector::UpVector,Heading);
            PlaceSceneryProp(ParkRoot,LampMesh,Path[Point]+Edge*368+FVector(0,0,9),Heading.Rotation().Yaw,1.0f);
            if (Point%2 == 0)
            {
                GardenBed(Path[Point]-Edge*582+FVector(0,0,9),{386,155},Heading.Rotation(),1805+Route*53+Point,false);
            }
        }
    }

    Road.Section(Mesh,0);
    Curb.Section(Mesh,1);
    Inlay.Section(Mesh,2);
    Mesh->SetMaterial(0,TintMaterial(PavingSurface,Mesh,FLinearColor(.85f,.83f,.78f)));
    Mesh->SetMaterial(1,TintMaterial(ConcreteSurface,Mesh,FLinearColor(.74f,.69f,.57f)));
    Mesh->SetMaterial(2,TintMaterial(ConcreteSurface,Mesh,FLinearColor(.50f,.32f,.22f)));
    Mesh->RegisterComponent();

    const auto AcrossRoad = [](int32 Section)
    {
        const FVector Along = (ParadePoint(Section+1)-ParadePoint(Section-1)).GetSafeNormal2D();
        return FVector::CrossProduct(Along,FVector::UpVector).Rotation();
    };
    BuildParadeTheatre(ParadePoint(ParadeTheatreSection),AcrossRoad(ParadeTheatreSection));
    BuildParadeWaterGarden(ParadePoint(ParadeWaterGardenSection),AcrossRoad(ParadeWaterGardenSection));

    for (int32 Section = 2; Section < ParadeSections; Section += 4)
    {
        const FVector Position = ParadePoint(Section);
        const FRotator Out = AcrossRoad(Section);
        const FVector Radial = Out.Vector();
        const FRotator Along(0,Out.Yaw+90,0);
        const bool bPlaza = FMath::Abs(Section-ParadeTheatreSection) < 6 || FMath::Abs(Section-ParadeWaterGardenSection) < 6;
        if (bPlaza || Section == 94 || Section == 98 || Section == 62 || Section == 10 || Section == 154)
        {
            continue;
        }
        const double Side = Section%8 == 2 ? 1 : -1;
        PlaceSceneryProp(ParkRoot,LampMesh,Position+Radial*Side*519+FVector(0,0,9),Along.Yaw,.98f);
        if (Section%8 == 2)
        {
            GardenBed(Position+Radial*758+FVector(0,0,9),{560,204},Along,2318+Section,false);
        }
        Tree(Position+Radial*(1150+180*FMath::Sin(Section*.71)),1.08+.25*FMath::Square(FMath::Sin(Section*.48)),Section%16 == 6);
        if (Section%16 == 2)
        {
            const FVector Stop = Position-Radial*735;
            const FVector Link[] = {Position,Stop+Radial*135};
            RegisterParkFootpath(Link,145);
            Box(EColor::Paving,Position-Radial*504+FVector(0,0,20),{465,412,5},Out);
            RestShelter(Stop+FVector(0,0,9),Along);
        }
    }
}

void AOutdoorParkMode::RegisterParkFootpath(TConstArrayView<FVector> Points, double HalfWidth)
{
    for (int32 Index = 1; Index < Points.Num(); ++Index)
    {
        ParkFootpaths.Add({Points[Index - 1], Points[Index], HalfWidth});
    }
}

FVector AOutdoorParkMode::ConstrainToParkFootpaths(FVector Previous, FVector Requested) const
{
    const FVector Ground(Requested.X, Requested.Y, 0);
    const double Radius = Ground.Size2D();
    if (Radius >= 681 && Radius <= 1990)
    {
        return Requested;
    }
    FVector Best = Previous;
    double DistanceSquared = FVector::DistSquared2D(Requested, Previous) + 1;
    const auto Compare = [&](FVector Candidate)
    {
        const double Separation = FVector::DistSquared2D(Candidate, Ground);
        if (Separation < DistanceSquared)
        {
            Best = FVector(Candidate.X, Candidate.Y, Requested.Z);
            DistanceSquared = Separation;
        }
    };
    const FVector Radial = Radius > UE_SMALL_NUMBER ? Ground.GetSafeNormal2D() : Previous.GetSafeNormal2D();
    Compare(Radial * FMath::Clamp(Radius, 681.0, 1990.0));
    for (const FParkFootpath& Part : ParkFootpaths)
    {
        const FVector Closest = FMath::ClosestPointOnSegment(Ground, Part.Start, Part.End);
        const FVector Offset = Ground - Closest;
        if (Offset.SizeSquared2D() <= FMath::Square(Part.HalfWidth))
        {
            return Requested;
        }
        Compare(Closest + Offset.GetSafeNormal2D() * Part.HalfWidth);
    }
    return Best;
}

void AOutdoorParkMode::UpdateParkWalking(APlayerController* PC, float DeltaSeconds)
{
    if (SelectedView != 0 || !CaptureDirectory.IsEmpty())
    {
        return;
    }
    const auto Pressed = [&](const FKey& Key) { return PC->IsInputKeyDown(Key) ? 1 : 0; };
    FVector2D Input(Pressed(EKeys::D)-Pressed(EKeys::A), Pressed(EKeys::W)-Pressed(EKeys::S));
    FVector2D Stick(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX), PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY));
    static const FKey StickAxes[][2] = {
        {FKey(TEXT("PICONeo3_Left_Thumbstick_X")), FKey(TEXT("PICONeo3_Left_Thumbstick_Y"))},
        {FKey(TEXT("OculusTouch_Left_Thumbstick_X")), FKey(TEXT("OculusTouch_Left_Thumbstick_Y"))},
        {FKey(TEXT("PICOG3_Left_Thumbstick_X")), FKey(TEXT("PICOG3_Left_Thumbstick_Y"))},
    };
    for (const auto& Axis : StickAxes)
    {
        const FVector2D Candidate(
            PC->GetInputAnalogKeyState(Axis[0]), PC->GetInputAnalogKeyState(Axis[1]));
        if (Candidate.SizeSquared() > Stick.SizeSquared())
        {
            Stick = Candidate;
        }
    }
    const double Magnitude = Stick.Size();
    if (Magnitude > .2)
    {
        Input += Stick * (FMath::Min(1.0,(Magnitude-.2)/.8) / Magnitude);
    }
    FRotator Heading = ViewCamera->GetActorRotation();
    bool bLookChanged = false;
    if (!bWasXR)
    {
        const int32 Yaw = Pressed(EKeys::Right)-Pressed(EKeys::Left);
        const int32 Pitch = Pressed(EKeys::Up)-Pressed(EKeys::Down);
        if (Yaw || Pitch)
        {
            const double FrameTurn = FMath::Min(.05f, DeltaSeconds)*68;
            Heading.Yaw += Yaw * FrameTurn;
            Heading.Pitch = FMath::Clamp(Heading.Pitch + Pitch * FrameTurn, -48.0, 48.0);
            ViewCamera->SetActorRotation(Heading);
            bLookChanged = true;
        }
    }
    else if (!Input.IsNearlyZero())
    {
        FVector Eye;
        PC->GetPlayerViewPoint(Eye, Heading);
    }
    if (!Input.IsNearlyZero())
    {
        const FVector Forward = FRotator(0, Heading.Yaw, 0).Vector();
        const FVector Across = FVector::CrossProduct(FVector::UpVector, Forward);
        const FVector Direction = (Forward*Input.Y + Across*Input.X).GetClampedToMaxSize(1);
        const FVector Previous = ViewCamera->GetActorLocation();
        const FVector Requested = Previous + Direction * (198 * FMath::Min(.05f, DeltaSeconds));
        FVector Destination = ConstrainToParkFootpaths(Previous, Requested);
        Destination.Z = (bWasXR ? 0 : 181) + FMath::Max(FlumeDockRiseAt(Destination),CarouselWalkRiseAt(Destination));
        ViewCamera->SetActorLocation(Destination);
        bAwayFromParkDirectory |= FVector::DistSquared2D(Previous, FVector(-2080,0,0)) > FMath::Square(170.0);
    }
    if (bAwayFromParkDirectory && ReturnLabel && (!Input.IsNearlyZero() || bLookChanged))
    {
        ReturnLabel->SetText(FText::FromString(TEXT("回广场")));
        PositionRideControls();
    }
}

void AOutdoorParkMode::BuildParkFrontage(FVector Front, FVector Walkway, FRotator Heading, int32 Style)
{
    const auto Local = [&](double X, double Y, double Z)
    {
        return Front + Heading.RotateVector(FVector(X,Y,Z));
    };
    const EColor Paint[] = {EColor::Teal, EColor::Coral, EColor::Blue, EColor::Teal};
    const EColor Trim = Paint[Style];
    const bool bNarrow = Style == 2;
    const double HalfWidth = bNarrow ? 290 : 396;
    const double Depth = Style == 3 ? 570 : 408;
    const double Eave = bNarrow ? 312 : 365;
    const FVector Terrace = Local(-106,0,0);
    const FVector PathDelta = Terrace-Walkway;
    Box(EColor::Concrete, (Walkway+Terrace)*.5+FVector(0,0,11),
        {PathDelta.Size()+54, 280, 19}, PathDelta.Rotation());
    Box(EColor::Paving, (Walkway+Terrace)*.5+FVector(0,0,21),
        {PathDelta.Size()+50,276,3}, PathDelta.Rotation());
    const FVector Access[] = {Walkway, Terrace, Local(-14,0,0)};
    RegisterParkFootpath(Access, 112);
    const FVector Apron[] = {Local(-111,-HalfWidth+90,0),Local(-111,HalfWidth-90,0)};
    RegisterParkFootpath(Apron, 55);
    Box(EColor::Paving, Local(-108,0,12), {291,HalfWidth*2+88,17}, Heading);
    RoundedBox(EColor::Concrete, Local(Depth*.5,0,23), {Depth+33,HalfWidth*2+35,43}, Heading);
    Box(EColor::Cream, Local(Depth,0,Eave*.49), {23,HalfWidth*2,Eave}, Heading);
    for (double Side : {-1.0,1.0})
    {
        Box(EColor::Sand, Local(Depth*.52,Side*HalfWidth,Eave*.51), {Depth,27,Eave-15}, Heading);
        Box(EColor::Concrete, Local(Depth*.49,Side*(HalfWidth+16),46), {Depth+21,12,47}, Heading);
        for (double Panel : {.28,.74})
        {
            const FVector Frame = Local(Depth*Panel,Side*(HalfWidth+15),Eave*.64);
            RoundedBox(Trim, Frame, {96,13,128}, Heading);
            Box(EColor::Steel, Frame+Heading.RotateVector(FVector(0,8*Side,0)), {78,6,107}, Heading);
            Box(EColor::Cream, Frame+Heading.RotateVector(FVector(0,12*Side,0)), {4,5,107}, Heading);
        }
    }
    for (double Bay : {-1.0,0.0,1.0})
    {
        const double Y = Bay*(HalfWidth - 7);
        RoundedBox(Trim, Local(0,Y,Eave*.5), {55,47,Eave}, Heading);
        RoundedBox(EColor::Concrete, Local(-4,Y,31), {64,57,55}, Heading);
        RoundedBox(EColor::Cream, Local(1,Y,Eave-31), {68,56,18}, Heading);
    }
    Box(EColor::Wood, Local(34,0,Eave-49), {57,HalfWidth*2-30,71}, Heading);
    Tube(EColor::Gold, Local(-6,-HalfWidth,Eave-16), Local(-6,HalfWidth,Eave-16), 7);
    const double Rise = (Style%2 ? 114 : 148);
    for (int32 Panel = -12; Panel <= 12; ++Panel)
    {
        const double Y = Panel * (HalfWidth / 12);
        const double Height = Rise*(1-FMath::Abs(Y)/(HalfWidth+39)) - 2;
        Box(Panel%3 == 0 ? Trim : EColor::Wood, Local(-12,Y,Eave+Height*.5),
            {18,HalfWidth/12+.6,Height+12}, Heading);
    }
    const FVector SignAt = Local(-28,0,Eave+48);
    const TCHAR* Captions[] = {TEXT("休息区"),TEXT("游客服务"),TEXT("小卖部"),TEXT("观景区")};
    Sign(SignAt,Captions[Style], FRotator(0,Heading.Yaw+180,0));
    for (double Side : {-1.0,1.0})
    {
        const double Y = Side*HalfWidth*.49;
        RoundedBox(Trim, Local(15,Y,93), {61,HalfWidth*.83,123}, Heading);
        RoundedBox(EColor::Wood, Local(4,Y,159), {89,HalfWidth*.90,12}, Heading);
        Box(EColor::Sand, Local(Depth*.44,Y,145), {29,HalfWidth*.78,220}, Heading);
        for (double Shelf : {102.0,159.0,213.0})
        {
            Box(EColor::Wood, Local(Depth*.43-24,Y,Shelf), {76,HalfWidth*.76,8}, Heading);
            for (int32 Item = -2; Item <= 2; ++Item)
            {
                const EColor Colors[] = {EColor::Cream, EColor::Teal, EColor::Coral, EColor::Gold};
                const int32 Design = (Item+2+Style+int32(Shelf)) % UE_ARRAY_COUNT(Colors);
                const FVector Product = Local(Depth*.43-36,Y+Item*34,Shelf+14);
                if (Design%2 == 0)
                {
                    Disk(Colors[Design], Product, 8.5, 23);
                    Disk(EColor::Cream, Product + FVector(0,0,13), 5, 5);
                }
                else
                {
                    RoundedBox(Colors[Design], Product, {22,25,25}, Heading);
                }
            }
        }
        const FVector Light = Local(80,Y, Eave-47);
        Disk(EColor::Steel, Light, 18, 8);
        Disk(EColor::IvoryLight, Light - FVector(0,0,5), 14, 6);
    }

    for (double Side : {-1.0,1.0})
    {
        const FVector Inner = Local(Depth*.5,0,Eave+Rise);
        const FVector Outer = Local(Depth*.5,Side*(HalfWidth+39),Eave+14);
        const FVector Slope = Inner-Outer;
        Box(Trim, (Inner+Outer)*.5, {Depth+127,Slope.Size()+12,19},
            FRotator(0,Heading.Yaw,Side*FMath::RadiansToDegrees(FMath::Atan2(Rise-14,HalfWidth+39))));
        Tube(EColor::Cream, Outer-Heading.RotateVector(FVector(Depth*.5+62,0,0)),
            Outer+Heading.RotateVector(FVector(Depth*.5+62,0,0)), 12);
    }
    const double StripeWidth = (2*HalfWidth+44)/15;
    const FVector Drop(-206,0,-57);
    for (int32 Stripe = 0; Stripe < 15; ++Stripe)
    {
        const double Y = (Stripe-7)*StripeWidth;
        const EColor Cloth = Stripe%2 ? EColor::Cream : Trim;
        RoundedBox(Cloth, Local(-104,Y,Eave-31), {Drop.Size(),StripeWidth+.2,7},
            FRotator(15.45,Heading.Yaw,0));
        RoundedBox(Cloth, Local(-209,Y,Eave-68), {12,StripeWidth-.5,25}, Heading);
    }
    for (double Side : {-1.0,1.0})
    {
        Tube(EColor::Steel, Local(-206,Side*(HalfWidth-37),Eave-56),
            Local(-21,Side*(HalfWidth-37),Eave-139), 5.5);
        const FVector Seat = Local(-86,Side*(HalfWidth+110),20);
        PlaceSceneryProp(ParkRoot, BenchMesh, Seat, Heading.Yaw+180, .99f);
        Disk(EColor::Brick, Local(-166,Side*(HalfWidth+31),36), 33, 34);
        Shrub(Local(-166,Side*(HalfWidth+31),53), 69);
    }
}
