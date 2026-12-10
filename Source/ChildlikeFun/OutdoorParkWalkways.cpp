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

    FGroundSurface OutsidePaving(const FGroundSurface& Paving) const
    {
        // A curb may follow one road's shoulder through the surface of a crossing.
        // Subtract walkable paving in plan so only exposed shoulders receive curb stone.
        const auto Plan = [](const FVector& Point) { return FVector2D(Point.X, Point.Y); };
        const auto SignedArea = [&](const FVector& A, const FVector& B, const FVector& C)
        {
            return FVector2D::CrossProduct(Plan(B - A), Plan(C - A));
        };
        struct FClipTriangle
        {
            FVector Corners[3];
            FBox2D Bounds = FBox2D(ForceInit);
        };
        TArray<FClipTriangle> Clips;
        Clips.Reserve(Paving.Triangles.Num() / 3);
        for (int32 Index = 0; Index < Paving.Triangles.Num(); Index += 3)
        {
            const FVector A = Paving.Points[Paving.Triangles[Index]];
            const FVector B = Paving.Points[Paving.Triangles[Index+1]];
            const FVector C = Paving.Points[Paving.Triangles[Index+2]];
            const double Area = SignedArea(A,B,C);
            if (FMath::Abs(Area) > UE_DOUBLE_SMALL_NUMBER)
            {
                auto& Clip = Clips.Add_GetRef({{A, Area > 0 ? B : C, Area > 0 ? C : B}});
                Clip.Bounds += Plan(A);
                Clip.Bounds += Plan(B);
                Clip.Bounds += Plan(C);
            }
        }

        using FPolygon = TArray<FVector,TInlineAllocator<8>>;
        FGroundSurface Visible;
        for (int32 Index = 0; Index < Triangles.Num(); Index += 3)
        {
            const FPolygon Triangle{Points[Triangles[Index]],Points[Triangles[Index+1]],Points[Triangles[Index+2]]};
            FBox2D Bounds(ForceInit);
            for (const FVector& Point : Triangle)
            {
                Bounds += Plan(Point);
            }
            TArray<FPolygon,TInlineAllocator<8>> Fragments{Triangle};
            for (const FClipTriangle& Clip : Clips)
            {
                if (Fragments.IsEmpty())
                {
                    break;
                }
                if (!Bounds.Intersect(Clip.Bounds))
                {
                    continue;
                }
                TArray<FPolygon,TInlineAllocator<8>> Kept;
                for (const FPolygon& Piece : Fragments)
                {
                    FPolygon Remainder = Piece;
                    TArray<FPolygon,TInlineAllocator<3>> Outside;
                    for (int32 Edge = 0; Edge < 3 && Remainder.Num() >= 3; ++Edge)
                    {
                        const FVector A = Clip.Corners[Edge];
                        const FVector B = Clip.Corners[(Edge+1)%3];
                        FPolygon Inside, Beyond;
                        FVector Previous = Remainder.Last();
                        double LastDistance = SignedArea(A,B,Previous);
                        for (const FVector& Current : Remainder)
                        {
                            const double Distance = SignedArea(A,B,Current);
                            if ((LastDistance >= 0) != (Distance >= 0))
                            {
                                const FVector Intersection = FMath::Lerp(Previous,Current,
                                    LastDistance / (LastDistance - Distance));
                                Inside.Add(Intersection);
                                Beyond.Add(Intersection);
                            }
                            (Distance >= 0 ? Inside : Beyond).Add(Current);
                            Previous = Current;
                            LastDistance = Distance;
                        }
                        if (Beyond.Num() >= 3)
                        {
                            Outside.Add(MoveTemp(Beyond));
                        }
                        Remainder = MoveTemp(Inside);
                    }
                    if (Remainder.Num() < 3)
                    {
                        Kept.Add(Piece);
                    }
                    else
                    {
                        Kept.Append(MoveTemp(Outside));
                    }
                }
                Fragments = MoveTemp(Kept);
            }

            for (const FPolygon& Piece : Fragments)
            {
                const int32 Base = Visible.Points.Num();
                Visible.Points.Append(Piece);
                for (int32 Corner = 2; Corner < Piece.Num(); ++Corner)
                {
                    if (FMath::Abs(SignedArea(Piece[0],Piece[Corner-1],Piece[Corner])) > .025)
                    {
                        Visible.Triangles.Append({Base,Base+Corner-1,Base+Corner});
                    }
                }
            }
        }
        return Visible;
    }

    void Section(UProceduralMeshComponent* Mesh, int32 Index, const TArray<FLinearColor>& Colors = {}) const
    {
        TArray<FVector2D> UVs;
        UVs.Reserve(Points.Num());
        for (const FVector& P : Points)
        {
            UVs.Emplace(P.X / 100, P.Y / 100);
        }
        TArray<FVector> Normals;
        Normals.Init(FVector::UpVector, Points.Num());
        Mesh->CreateMeshSection_LinearColor(Index, Points, Triangles, Normals, UVs, Colors, {}, false);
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
    const FIntPoint Site(FMath::RoundToInt(Ground.X),FMath::RoundToInt(Ground.Y));
    const int32 Variant = (GetTypeHash(Site) >> 4) % UE_ARRAY_COUNT(ParkPalms);
    auto& Batch = ParkPalms[Variant];
    if (!Batch)
    {
        const TCHAR* Path = Variant == 0 ? TEXT("/Game/RealScenery/Palms/LayeredFanPalm1")
            : TEXT("/Game/RealScenery/Palms/LayeredFanPalm2");
        auto* Mesh = LoadObject<UStaticMesh>(nullptr,Path);
        if (!ensure(Mesh))
        {
            return;
        }
        Batch = NewObject<UInstancedStaticMeshComponent>(this);
        Batch->SetupAttachment(ParkRoot);
        Batch->SetStaticMesh(Mesh);
        Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Batch->SetCanEverAffectNavigation(false);
        Batch->SetCullDistances(12900,16900);
        Batch->RegisterComponent();
    }
    Batch->AddInstance(FTransform(FRotator(0,Yaw,0),Ground,FVector(Scale)));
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
    FGroundSurface Course, Verge, BorderInlay;
    Course.Strip(Axis,-642,642,19);
    RegisterParkFootpath(Axis, 607);
    Course.Section(Avenue,0);
    Verge.Strip(Axis,-687,-642,19.4);
    Verge.Strip(Axis,642,687,19.4);
    Verge.Section(Avenue,1);
    BorderInlay.Strip(Axis,-482,-468,19.4);
    BorderInlay.Strip(Axis,468,482,19.4);
    BorderInlay.Section(Avenue,2);
    Avenue->SetMaterial(0, PavingSurface);
    Avenue->SetMaterial(1, TintMaterial(ConcreteSurface, Avenue, FLinearColor(.59f,.39f,.24f)));
    Avenue->SetMaterial(2,TintMaterial(ConcreteSurface,Avenue,FLinearColor(.65f,.57f,.43f)));
    Avenue->RegisterComponent();

    for (double X : {-14760.0,-10460.0,-7180.0})
    {
        const double Mile = (X-AvenueStart)/(AvenueEnd-AvenueStart);
        const double Y = -175*FMath::Sin(UE_DOUBLE_TWO_PI*Mile);
        const FRotator Facing(0,FMath::RadiansToDegrees(FMath::Atan2(-175*UE_DOUBLE_TWO_PI
            *FMath::Cos(UE_DOUBLE_TWO_PI*Mile),AvenueEnd-AvenueStart)),0);
        for (double Side : {-1.0,1.0})
        {
            const FVector Layby = FVector(X,Y,20)+Facing.RotateVector(FVector(0,Side*532,0));
            Box(EColor::Concrete,Layby,{331,194,2},Facing);
            for (double Offset : {-127.0,127.0})
            {
                Box(EColor::Brick,Layby+Facing.RotateVector(FVector(Offset,0,1.2)),{11,190,1.8},Facing);
            }
        }
    }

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

namespace
{
struct FFernBed
{
    TArray<FVector> Leaves, Normals;
    TArray<int32> LeafTriangles;
    TArray<FLinearColor> LeafColors;
    int32 Count = 0;

    void Add(FVector Foot, double Size, FRandomStream& Plants,
        FLinearColor Tint = FLinearColor(.080f,.205f,.043f,.52f))
    {
        ++Count;
        const double Phase = Plants.FRandRange(0,UE_TWO_PI);
        const FLinearColor Green = Tint*Plants.FRandRange(.68f,1.22f);
        for (int32 Frond = 0; Frond < 7; ++Frond)
        {
            const FVector Out = Bearing(Phase+Frond*2.399963+Plants.FRandRange(-.24,.24));
            const FVector Across(-Out.Y,Out.X,0);
            const double Length = Size*Plants.FRandRange(.69,1.14);
            const double Rise = Length*Plants.FRandRange(.25,.64);
            for (int32 Pair = 0; Pair < 7; ++Pair)
            {
                const double T = .16+Pair*.121;
                const FVector Stem = Foot+Out*(Length*T)
                    + FVector(0,0,Rise*(FMath::Sin(T*2.7)+.41*T));
                const double Span = Length*(.285*FMath::Sin((T+.05)*UE_PI)+.026);
                for (double Side : {-1.0,1.0})
                {
                    const FVector Rib = Stem+Out*(Span*.38)+Across*(Side*Span*.51)+FVector(0,0,Span*.07);
                    const FVector Tip = Stem+Out*(Span*.77)+Across*(Side*Span)-FVector(0,0,Span*.13);
                    const double Width = Span*.24;
                    const int32 Base = Leaves.Num();
                    Leaves.Append({Stem-Out*Width,Rib+Out*Width,Tip,Rib-Out*Width});
                    const FVector Normal = (FVector::UpVector+Out*.33+Across*(Side*.22)).GetSafeNormal();
                    Normals.Append({Normal,Normal,Normal,Normal});
                    LeafColors.Append({Green*.63,Green,Green*.84,Green*.79});
                    if (Side < 0)
                    {
                        LeafTriangles.Append({Base,Base+1,Base+2,Base,Base+2,Base+3});
                    }
                    else
                    {
                        LeafTriangles.Append({Base,Base+2,Base+1,Base,Base+3,Base+2});
                    }
                }
            }
        }
    }

    void SetSection(UProceduralMeshComponent* Mesh, int32 Index) const
    {
        if (auto* Finish = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/RealScenery/Palms/M_ParkPalmFronds")))
        {
            Mesh->CreateMeshSection_LinearColor(Index,Leaves,LeafTriangles,Normals,{},LeafColors,{},false);
            Mesh->SetMaterial(Index,Finish);
        }
    }
};

}

void AOutdoorParkMode::BuildCoasterPlanting(TArray<FTransform>& InteriorTrees)
{
    struct FPlantingBed
    {
        FVector Start, Bend, End;
        double HalfWidth;
        bool bCanopy;
    };
    const FPlantingBed Beds[] = {
        {{10480,17100,0},{7150,16400,0},{3920,15960,0},655,true},
        {{3120,15730,0},{500,16550,0},{-2310,15420,0},475,true},
        {{5890,15190,0},{4740,15260,0},{2930,14810,0},305,true},
        {{3740,18950,0},{1100,19090,0},{-2050,18590,0},340,true},
        {{-1000,14870,0},{-3400,14840,0},{-5740,13620,0},480,true},
        {{7640,13210,0},{5330,13050,0},{3190,13520,0},454,true},
        {{1690,13280,0},{-270,13460,0},{-3080,13700,0},354,true},
        {{-2850,12740,0},{-1560,12690,0},{-520,12970,0},315,false},
        {{-4400,12390,0},{-3520,12110,0},{-3270,11400,0},322,true},
        {{-4850,11400,0},{-3810,10700,0},{-1870,11050,0},332,true},
        {{690,6350,0},{3390,5590,0},{5830,6200,0},520,true},
        {{400,7590,0},{1160,7690,0},{1990,7550,0},168,false},
        {{5050,7590,0},{5850,7370,0},{7480,7970,0},226,false},
        {{1270,11590,0},{2890,11500,0},{4530,11980,0},590,true},
        {{5630,11700,0},{7190,12230,0},{9560,11850,0},630,true},
        {{7430,9980,0},{8980,9570,0},{10720,9950,0},495,true},
        {{9860,11850,0},{10760,11930,0},{11790,11680,0},335,false},
    };
    // Planar setbacks leave room for the largest support feet and the lift walkway.
    const auto ClearWidth = [this](FVector Root, double RailSetback)
    {
        Root.Z = 0;
        double Width = TNumericLimits<double>::Max();
        const auto Along = [&](FVector A, FVector B, double Setback)
        {
            A.Z = B.Z = 0;
            Width = FMath::Min(Width,FVector::Dist2D(Root,FMath::ClosestPointOnSegment(Root,A,B))-Setback);
        };
        for (const FParkFootpath& Path : ParkFootpaths)
        {
            Along(Path.Start,Path.End,Path.HalfWidth+65);
        }
        for (const TArray<FVector>* Course : {&CoasterPath,&FlumeCruise,&FlumeTurn,&FlumeReturn})
        {
            const double Setback = Course == &CoasterPath ? RailSetback : 270;
            for (int32 Point = 1; Point < Course->Num(); ++Point)
            {
                Along((*Course)[Point-1],(*Course)[Point],Setback);
            }
        }
        // Use an ellipse wider than the promenade lagoon's irregular shoreline.
        const FVector2D Lake((Root.X-4650)/2630,(Root.Y-9470)/1190);
        return FMath::Min(Width,(Lake.Size()-1)*1190);
    };

    FGroundSurface Mulch;
    TArray<FLinearColor> MulchColors;
    FFernBed Ferns;
    FRandomStream Plants(91407);
    int32 Shrubs = 0, Trees = 0;

    constexpr double SoilLevel = 12.6;
    for (const FPlantingBed& Bed : Beds)
    {
        const int32 Sections = FMath::CeilToInt((FVector::Dist2D(Bed.Start,Bed.Bend)
            +FVector::Dist2D(Bed.Bend,Bed.End))/132);
        int32 Prior = INDEX_NONE;
        for (int32 Index = 0; Index <= Sections; ++Index)
        {
            const double T = double(Index)/Sections;
            const FVector A = FMath::Lerp(Bed.Start,Bed.Bend,T);
            const FVector B = FMath::Lerp(Bed.Bend,Bed.End,T);
            const FVector Root = FMath::Lerp(A,B,T);
            const FVector Side = FVector::CrossProduct(FVector::UpVector,(B-A).GetSafeNormal2D());
            const double Taper = .10+.90*FMath::Sin(T*UE_PI);
            const double Width = FMath::Min(ClearWidth(Root,407)-66,
                Bed.HalfWidth*Taper*(.89+.11*FMath::Cos(Index*.83)));
            if (Width < 45)
            {
                Prior = INDEX_NONE;
                continue;
            }
            const FVector Level(0,0,SoilLevel);
            const int32 Edge = Mulch.Points.Num();
            constexpr double Profile[] = {-1.,-.68,0.,.54,.83};
            const FLinearColor Grass(.115f,.161f,.052f,1);
            const FLinearColor Humus(.061f,.061f,.025f,1);
            const double Shade = .78+.22*FMath::Square(FMath::Sin(Index*1.83));
            for (int32 Row = 0; Row < UE_ARRAY_COUNT(Profile); ++Row)
            {
                Mulch.Points.Add(Root+Side*(Width*Profile[Row])+Level);
                const double Feather = FMath::SmoothStep(.48,.82,FMath::Abs(Profile[Row]));
                MulchColors.Add(FMath::Lerp(Humus*Shade,Grass,Feather));
                if (Prior != INDEX_NONE && Row > 0)
                {
                    Mulch.Triangles.Append({Prior+Row-1,Prior+Row,Edge+Row,
                        Prior+Row-1,Edge+Row,Edge+Row-1});
                }
            }
            Prior = Edge;

            // Plant in loose groups, leaving open turf near the rails and at the bed ends.
            const double Cluster = FMath::Square(FMath::Sin(Index*.69+Bed.HalfWidth*.017));
            const int32 Count = Width > 225 && Cluster > .55 ? 2 : Index % 2 == 0 ? 1 : 0;
            for (int32 Plant = 0; Plant < Count; ++Plant)
            {
                const FVector Foot = Root+Side*(Width*Plants.FRandRange(-.67,.61));
                const double Size = Plants.FRandRange(49.,111.);
                if (ClearWidth(Foot,407) > Size+32)
                {
                    Ferns.Add(Foot+Level,Size,Plants);
                }
            }
            if (Index % 2 == 1 && Width > 125 && Cluster > .18)
            {
                const FVector Foot = Root+Side*(Width*Plants.FRandRange(-.52,.38));
                const double Height = Plants.FRandRange(82.,157.);
                if (ClearWidth(Foot,407) > Height+48)
                {
                    Shrub(Foot+Level,Height);
                    ++Shrubs;
                }
            }
            if (Bed.bCanopy && Index % 5 == 3 && Width > 235)
            {
                const double Scale = Plants.FRandRange(.76,1.47);
                const FVector Foot = Root+Side*(Width*Plants.FRandRange(-.36,.40));
                if (ClearWidth(Foot,470) > Scale*260+65 && !InteriorTrees.ContainsByPredicate(
                    [&](const FTransform& Other)
                    {
                        return FVector::DistSquared2D(Other.GetLocation(),Foot) < FMath::Square(360.0+45.0*Scale);
                    }))
                {
                    InteriorTrees.Emplace(FRotator(0,Plants.FRandRange(-180,180),0),Foot+Level,FVector(Scale));
                    ++Trees;
                }
            }
        }
    }

    auto* Planting = NewObject<UProceduralMeshComponent>(this);
    Planting->SetupAttachment(ParkRoot);
    Planting->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Planting->SetCanEverAffectNavigation(false);
    Planting->SetCastShadow(false);
    if (auto* Finish = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/RealScenery/Foliage/M_WoodlandCanopy")))
    {
        TArray<FVector> SoilNormals;
        SoilNormals.Init(FVector::UpVector,Mulch.Points.Num());
        Planting->CreateMeshSection_LinearColor(0,Mulch.Points,Mulch.Triangles,
            SoilNormals,{},MulchColors,{},false);
        Planting->SetMaterial(0,Finish);
    }
    Ferns.SetSection(Planting,1);
    Planting->RegisterComponent();
    UE_LOG(LogTemp,Display,TEXT("CHILDLIKE COASTER PLANTING %d ferns, %d shrubs, %d trees, %d triangles"),
        Ferns.Count,Shrubs,Trees,(Ferns.LeafTriangles.Num()+Mulch.Triangles.Num())/3);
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
    FGroundSurface Paving, Granite, Gravel;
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
    Gravel.Strip(Ring,-RingWidth*.5-67,-RingWidth*.5-25,13.3);
    Gravel.Strip(Ring,RingWidth*.5+25,RingWidth*.5+67,13.3);

    const auto PlaceDirection = [&](FVector Post, const FRotator& Facing,const TCHAR* Name, bool bForward, int32 ArrowSide)
    {
        const FVector Panel = Post+FVector(0,0,183);
        auto* Label = Sign(Panel-Facing.RotateVector(FVector(0,ArrowSide*16,0)),Name,Facing,1.04);
        Label->SetWorldSize(26);
        const auto Mark = [&](double Y,double Z) { return Panel+Facing.RotateVector(FVector(15,Y,Z)); };
        if (bForward)
        {
            const FVector Tip = Mark(ArrowSide*64,12);
            Tube(EColor::Gold,Mark(ArrowSide*64,-11),Tip,3.8);
            for (double Offset : {-8.,8.})
            {
                Tube(EColor::Gold,Tip,Mark(ArrowSide*64+Offset,4),3.8);
            }
        }
        else
        {
            const FVector Tip = Mark(ArrowSide*68,0);
            Tube(EColor::Gold,Mark(ArrowSide*45,0),Tip,3.8);
            for (double Offset : {-8.,8.})
            {
                Tube(EColor::Gold,Tip,Mark(ArrowSide*58,Offset),3.8);
            }
        }
    };
    const auto AddPost = [&](FVector Foot)
    {
        RoundedBox(EColor::Concrete,Foot+FVector(0,0,27),{46,46,35});
        Tube(EColor::Teal,Foot+FVector(0,0,40),Foot+FVector(0,0,191),13);
        Disk(EColor::Gold,Foot+FVector(0,0,194),8,7);
    };

    const double LandingLengths[] = {420, 1060, 350, 340, 670, 794, 560, 212, 185};
    TArray<double> SpokeAngles;
    for (int32 Index = 0; Index < Centers.Num(); ++Index)
    {
        const FVector Along = Centers[Index].GetSafeNormal2D();
        SpokeAngles.Add(FMath::Atan2(Along.Y, Along.X));
        const FView& View = Views[Index + 1];
        // The wheel and ship spokes meet their public approaches before the station cameras.
        const FVector Eye = Index == 1 ? Centers[Index] + FVector(-3480,-520,0)
            : Index == 6 ? OutdoorParkLayout::ThrillAvenue[11]
            : Index == 7 ? OutdoorParkLayout::GiantPendulumQueue[0]
            : Index == 8 ? OutdoorParkLayout::DropTowerWalkup[0] : FVector(View.Eye.X, View.Eye.Y, 0);
        const FVector TowardRide = (Index == 1 || Index == 6) ? (Centers[Index] - Eye).GetSafeNormal2D()
            : Index == 7 ? (OutdoorParkLayout::GiantPendulumQueue[1]-Eye).GetSafeNormal2D()
            : Index == 8 ? (OutdoorParkLayout::DropTowerWalkup[1]-Eye).GetSafeNormal2D()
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
        // Blend the stone shoulder into a narrow gravel strip on the inner approaches.
        int32 InnerEnd = 2;
        while (InnerEnd < Path.Num() && Path[InnerEnd].Size2D() < RingRadius + 180)
        {
            ++InnerEnd;
        }
        const auto Approach = MakeArrayView(Path.GetData(),InnerEnd);
        Gravel.Strip(Approach,-RampWidth*.5-57,-RampWidth*.5-17,14);
        Gravel.Strip(Approach,RampWidth*.5+17,RampWidth*.5+57,14);
        const FVector Tangent = FVector::CrossProduct(FVector::UpVector, Along);
        const TCHAR* Name = OutdoorParkLayout::RideNames[Index];
        const FVector PlazaPost = Along*2250 + Tangent*327;
        AddPost(PlazaPost);
        PlaceDirection(PlazaPost,(-Along).Rotation(),Name,true,1);
        const FVector RingPost = Along*(RingRadius-440) + Tangent*353;
        AddPost(RingPost);
        PlaceDirection(RingPost+Tangent*7,Tangent.Rotation(),Name,false,-1);
        PlaceDirection(RingPost-Tangent*7,(-Tangent).Rotation(),Name,false,1);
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
    const TConstArrayView<FVector> PendulumQueue = OutdoorParkLayout::GiantPendulumQueue;
    Paving.Strip(PendulumQueue,-115,115,20.25);
    Granite.Strip(PendulumQueue,-123,-115,21);
    Granite.Strip(PendulumQueue,115,123,21);
    RegisterParkFootpath(PendulumQueue,93);
    Paving.Strip(OutdoorParkLayout::DropTowerWalkup,-157,157,20.2);
    Granite.Strip(OutdoorParkLayout::DropTowerWalkup,-169,-157,20.6);
    Granite.Strip(OutdoorParkLayout::DropTowerWalkup,157,169,20.6);
    RegisterParkFootpath(OutdoorParkLayout::DropTowerWalkup,132);
    const auto& GardenLink = OutdoorParkLayout::EastGardenLink;
    Paving.Strip(GardenLink,-157,157,18.8);
    Granite.Strip(GardenLink,-177,-157,19.2);
    Granite.Strip(GardenLink,157,177,19.2);
    RegisterParkFootpath(GardenLink,131);
    for (int32 Index : {2,4,6})
    {
        const FVector Along = (GardenLink[Index+1]-GardenLink[Index-1]).GetSafeNormal2D();
        const FVector Across = FVector::CrossProduct(FVector::UpVector,Along);
        const FVector Rest = GardenLink[Index]+Across*209;
        const FVector Pad[] = {Rest-Along*205,Rest+Along*205};
        Paving.Strip(Pad,-70,93,19.1);
        RegisterParkFootpath(Pad,85);
        PlaceSceneryProp(ParkRoot,BenchMesh,Rest+Across*43+FVector(0,0,19.1),(-Across).Rotation().Yaw,1);
        PlaceSceneryProp(ParkRoot,LampMesh,Rest+Along*161+Across*58+FVector(0,0,19.1),Along.Rotation().Yaw,.88);
        GardenBed(GardenLink[Index]-Across*391+FVector(0,0,9),{338,149},Along.Rotation(),9170+Index,Index == 2);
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
    using namespace OutdoorParkLayout;
    Paving.Strip(FlightChairWalkup,-163,163,19.8);
    Granite.Strip(FlightChairWalkup,-183,-163,20.4);
    Granite.Strip(FlightChairWalkup,163,183,20.4);
    RegisterParkFootpath(FlightChairWalkup,141);
    Paving.Strip(FlightChairGardenLoop,-124,124,19.6);
    Granite.Strip(FlightChairGardenLoop,-143,-124,20.2);
    Granite.Strip(FlightChairGardenLoop,124,143,20.2);
    Paving.Strip(FlightChairShelterPath,-102,102,19.9);
    RegisterParkFootpath(FlightChairGardenLoop,106);
    RegisterParkFootpath(FlightChairShelterPath,78);

    GardenBed(FlightChairCenter+FVector(-2000,-1070,8),{245,181},FRotator(0,-19,0),4303,true);
    GardenBed(FlightChairCenter+FVector(-2060,-1895,8),{383,146},FRotator(0,-4,0),4333,false);
    GardenBed(FlightChairCenter+FVector(-1120,-1600,8),{254,131},FRotator(0,28,0),4357,false);
    const FVector ShelterPost = FlightChairGardenLoop[5]+FVector(-151,-59,9);
    Tube(EColor::Teal,ShelterPost,ShelterPost+FVector(0,0,197),9);
    Sign(ShelterPost+FVector(0,0,199),TEXT("休息区"),FRotator(0,148,0),.76);
    PlaceSceneryProp(ParkRoot,LampMesh,FlightChairGardenLoop[2]+FVector(-141,-151,9),32,1);
    constexpr double PromenadeHalfWidth = 225;
    Paving.Strip(ThrillPromenade,-PromenadeHalfWidth,PromenadeHalfWidth,19.4);
    Granite.Strip(ThrillPromenade,-247,-PromenadeHalfWidth,20.3);
    Granite.Strip(ThrillPromenade,PromenadeHalfWidth,247,20.3);
    RegisterParkFootpath(ThrillPromenade,PromenadeHalfWidth-26);
    Paving.Strip(PirateWalkup,-127,127,20.1);
    RegisterParkFootpath(PirateWalkup,103);
    Paving.Strip(PirateExitPath,-105,105,19.8);
    Granite.Strip(PirateExitPath,-119,-105,20.2);
    Granite.Strip(PirateExitPath,105,119,20.2);
    RegisterParkFootpath(PirateExitPath,86);

    const FRotator DeckHeading = ThrillOverlookAlong.Rotation();
    const FRotator TowardPath = (-ThrillOverlookNormal).Rotation();
    Paving.Strip(ThrillOverlookPath,-150,150,19.8);
    RegisterParkFootpath(ThrillOverlookPath,121);
    RoundedBox(EColor::Concrete,ThrillOverlookCenter+FVector(0,0,12),{922,495,25},DeckHeading);
    Box(EColor::Paving,ThrillOverlookCenter+FVector(0,0,25),{902,475,4},DeckHeading);
    RestShelter(ThrillOverlookCenter+ThrillOverlookNormal*62+FVector(0,0,19),DeckHeading);
    const FVector DeckRail = ThrillOverlookCenter+ThrillOverlookNormal*242;
    Fence(DeckRail-ThrillOverlookAlong*460+FVector(0,0,27),DeckRail+ThrillOverlookAlong*460+FVector(0,0,27),96);
    GardenBed(DeckRail+ThrillOverlookNormal*379+FVector(0,0,9),{523,201},DeckHeading,4117,true);

    for (int32 Index = 1; Index < UE_ARRAY_COUNT(ThrillPromenade)-1; ++Index)
    {
        if (Index >= 5 && Index <= 7)
        {
            continue;
        }
        const FVector Point = ThrillPromenade[Index];
        const FVector Direction = (ThrillPromenade[Index+1]-ThrillPromenade[Index-1]).GetSafeNormal2D();
        const FVector Cross = FVector::CrossProduct(Direction,FVector::UpVector);
        // At the ship exit junction, the planted island and lamp stay on the far shoulder.
        const double Side = Index != 2 && Index%2 == 0 ? 1 : -1;
        const FVector Island = Point + Cross*Side*626;
        GardenBed(Island+FVector(0,0,9),{430,207},Direction.Rotation(),4120+Index,true);
        const double LampSide = Index == 2 ? Side : -Side;
        PlaceSceneryProp(ParkRoot,LampMesh,Point+Cross*LampSide*310+FVector(0,0,9),Direction.Rotation().Yaw,1.0);
        for (int32 TreeIndex = 0; TreeIndex < 3; ++TreeIndex)
        {
            const FVector Base = Island+Cross*Side*(580+TreeIndex*132)+Direction*(-265+TreeIndex*243);
            Tree(Base,1.08+(TreeIndex%2)*.34,TreeIndex == 2);
            Shrub(Base+Direction*113-Cross*Side*211,108+TreeIndex*18);
        }
    }
    // Low beds frame the view; keep the central sightline to the moving gondola open.
    GardenBed({9690,-6940,9},{508,193},FRotator(0,14,0),4213,false);
    GardenBed({10160,-5630,9},{571,178},FRotator(0,41,0),4229,false);
    GardenBed({9880,-5095,9},{324,183},FRotator(0,16,0),4241,true);
    Shrub({10360,-6630,9},127);
    Shrub({10270,-6730,9},97);
    Shrub({9760,-5480,9},115);

    const FVector DeckPost = ThrillOverlookCenter-ThrillOverlookAlong*358-ThrillOverlookNormal*149;
    Tube(EColor::Teal,DeckPost+FVector(0,0,22),DeckPost+FVector(0,0,223),11);
    Sign(DeckPost+FVector(0,0,223),TEXT("观景台"),TowardPath,1.01);
    for (int32 End : {1,int32(UE_ARRAY_COUNT(ThrillPromenade))-2})
    {
        const int32 FacingSign = End == 1 ? -1 : 1;
        const FVector Direction = (ThrillPromenade[End+1]-ThrillPromenade[End-1]).GetSafeNormal2D();
        const FVector Shoulder = FVector::CrossProduct(Direction,FVector::UpVector)*270;
        const FVector Post = ThrillPromenade[End]+Shoulder;
        RoundedBox(EColor::Concrete,Post+FVector(0,0,40),{48,48,48});
        Tube(EColor::Steel,Post+FVector(0,0,58),Post+FVector(0,0,233),11);
        Sign(Post+FVector(0,0,220),End == 1 ? TEXT("大摆锤方向") : TEXT("海盗船方向"),
            (Direction*FacingSign).Rotation(),1.03);
    }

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
    GardenBed({8040,1810,9}, {440,195}, FRotator(0,47,0), 913, true);
    RestShelter({7560,2790,9}, FRotator(0,189,0));
    PlaceSceneryProp(ParkRoot, LampMesh, {7020,2190,9}, 70, .87f);
    BuildParkFrontage({8230,3240,0},{7800,2550,0},FRotator(0,69,0),3);

    auto* Walkways = NewObject<UProceduralMeshComponent>(this);
    Walkways->SetupAttachment(ParkRoot);
    Walkways->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Walkways->SetCastShadow(false);
    Paving.Section(Walkways,0);
    Granite.OutsidePaving(Paving).Section(Walkways,1);
    Gravel.OutsidePaving(Paving).Section(Walkways,2);
    if (auto* Pavement = TintMaterial(PavingSurface, Walkways, FLinearColor(.96f,.93f,.86f)))
    {
        Walkways->SetMaterial(0, Pavement);
    }
    if (auto* Curb = TintMaterial(ConcreteSurface, Walkways, FLinearColor(.53f,.47f,.37f)))
    {
        Walkways->SetMaterial(1, Curb);
    }
    Walkways->SetMaterial(2,TintMaterial(ConcreteSurface,Walkways,FLinearColor(.37f,.28f,.19f)));
    Walkways->RegisterComponent();
    BuildCentralPlaza(SpokeAngles);
    BuildEastLake();
}

void AOutdoorParkMode::BuildCentralPlaza(TConstArrayView<double> ApproachAngles)
{
    using OutdoorParkLayout::PlazaPavingHeight;
    constexpr double Inner = 635;
    constexpr double Outer = 2070;
    constexpr int32 Slices = 192;
    const auto Elevation = [](double Radius)
    {
        return FMath::Lerp(PlazaPavingHeight,20.2,FMath::Clamp((Radius-715)/(Outer-715),0.0,1.0));
    };
    const auto At = [](double Radius,double Angle,double Height)
    {
        return Bearing(Angle)*Radius+FVector(0,0,Height);
    };
    const auto IsAtApproach = [&](double Angle,double Radius,double Margin)
    {
        for (const double Axis : ApproachAngles)
        {
            const double Offset = FMath::FindDeltaAngleRadians(Axis,Angle);
            const double HalfWidth = FMath::IsNearlyEqual(Axis,-UE_DOUBLE_PI) ? 670 : RampWidth*.5;
            if (FMath::Abs(Offset) < UE_DOUBLE_HALF_PI && FMath::Abs(FMath::Sin(Offset))*Radius < HalfWidth+Margin)
            {
                return true;
            }
        }
        return false;
    };
    const auto AddSector = [&](FGroundSurface& Surface,double Angle,double Next,double Start,double End,
        double StartZ,double EndZ)
    {
        const int32 Base = Surface.Points.Num();
        Surface.Points.Append({At(Start,Angle,StartZ),At(Start,Next,StartZ),
            At(End,Next,EndZ),At(End,Angle,EndZ)});
        Surface.Triangles.Append({Base,Base+1,Base+2,Base,Base+2,Base+3});
    };

    FGroundSurface Stone, Edging, Gravel;
    for (int32 Slice = 0; Slice < Slices; ++Slice)
    {
        const double A = Slice*UE_DOUBLE_TWO_PI/Slices;
        const double B = (Slice+1)*UE_DOUBLE_TWO_PI/Slices;
        AddSector(Stone,A,B,Inner,715,PlazaPavingHeight,PlazaPavingHeight);
        AddSector(Stone,A,B,715,Outer,PlazaPavingHeight,Elevation(Outer));
        if (!IsAtApproach((A+B)*.5,Outer,30))
        {
            AddSector(Edging,A+.00035,B-.00035,Outer-18,Outer+6,Elevation(Outer-18)+.42,20.35);
            AddSector(Edging,A+.00035,B-.00035,Outer+6,Outer+7,20.35,13.0);
            AddSector(Gravel,A,B,Outer+7,Outer+49,13.0,10.2);
        }
    }

    auto* Plaza = NewObject<UProceduralMeshComponent>(this);
    Plaza->SetupAttachment(ParkRoot);
    Plaza->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Plaza->SetCastShadow(false);
    Stone.Section(Plaza,0);
    Edging.Section(Plaza,1);
    Gravel.Section(Plaza,2);
    if (auto* Pavers = TintMaterial(PavingSurface,Plaza,FLinearColor(.94f,.93f,.89f)))
    {
        Pavers->SetScalarParameterValue(TEXT("CircularPlaza"),1);
        Plaza->SetMaterial(0,Pavers);
    }
    Plaza->SetMaterial(1,TintMaterial(ConcreteSurface,Plaza,FLinearColor(.32f,.34f,.31f)));
    Plaza->SetMaterial(2,TintMaterial(ConcreteSurface,Plaza,FLinearColor(.37f,.32f,.24f)));
    Plaza->RegisterComponent();

    // Set the drains and marker lenses into the verge, clear of entrances.
    for (int32 Bay = 0; Bay < 16; ++Bay)
    {
        const double Angle = (Bay+.38)*UE_DOUBLE_TWO_PI/16;
        if (IsAtApproach(Angle,Outer,88))
        {
            continue;
        }
        const FVector Radial = Bearing(Angle);
        const FVector Along = FVector::CrossProduct(FVector::UpVector,Radial);
        const FRotator Heading = Along.Rotation();
        const FVector Drain = At(Outer-48,Angle,Elevation(Outer-48));
        Box(EColor::Asphalt,Drain+FVector(0,0,-.20),{74,21,1.75},Heading);
        for (int32 Slot = -4; Slot <= 4; ++Slot)
        {
            Box(EColor::Steel,Drain+Along*(Slot*7.2)+FVector(0,0,.9),{2.1,17,1.2},Heading);
        }
        for (double Offset : {-69.,69.})
        {
            const FVector Light = At(Outer-75,Angle,Elevation(Outer-75))+Along*Offset;
            Disk(EColor::Steel,Light+FVector(0,0,.22),6.7,1.1);
            Disk(EColor::Cream,Light+FVector(0,0,.94),4.6,.6);
        }
    }
}

void AOutdoorParkMode::BuildEastGardenVerges()
{
    struct FPlantingBand
    {
        FVector Start, Bend, End;
        double HalfWidth;
        bool bStoneEdge;
    };
    TArray<FPlantingBand> Bands = {
        {{3010,440,0},{3720,510,0},{4530,620,0},180,true},
        {{3160,-460,0},{4000,-610,0},{4960,-515,0},154,true},
        {{4850,1370,0},{5380,1375,0},{5880,1470,0},217,false},
        {{6510,1060,0},{7235,880,0},{8020,1225,0},240,false},
        {{9040,-140,0},{9850,-10,0},{10650,250,0},224,false},
        {{11510,-115,0},{12320,30,0},{13225,-365,0},245,false},
    };
    // Low planting groups occupy grass pockets around the ring and leave avenue mouths open.
    const FVector2D Sectors[] = {
        {8,19}, {36,49}, {61,70}, {86,98}, {108,118}, {145,157}, {164,172},
        {195,207}, {222,233}, {257,268}, {279,291}, {321,332}, {347,354}
    };
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Sectors); ++Index)
    {
        const FVector2D Sector = Sectors[Index];
        const double A = FMath::DegreesToRadians(Sector.X);
        const double B = FMath::DegreesToRadians(Sector.Y);
        const bool bOuter = Index % 4 != 1;
        const double Direction = bOuter ? 1 : -1;
        const auto Root = [&](double Angle,double Offset)
        {
            return Bearing(Angle)*(RingRadius+120*FMath::Sin(2*Angle)+Direction*Offset);
        };
        const double Setback = 570 + (Index%3)*64;
        Bands.Add({Root(A,Setback-36),Root((A+B)*.5,Setback+155),Root(B,Setback+27),
            143.0 + (Index%4)*36,false});
    }
    const auto AvailableWidth = [this](FVector Point)
    {
        double Clearance = TNumericLimits<double>::Max();
        for (const FParkFootpath& Path : ParkFootpaths)
        {
            const FVector Closest = FMath::ClosestPointOnSegment(Point,Path.Start,Path.End);
            Clearance = FMath::Min(Clearance,FVector::Dist2D(Point,Closest)-Path.HalfWidth);
        }
        return Clearance;
    };
    FGroundSurface Soil, Stone;
    const auto AppendSection = [](FGroundSurface& Ground, int32& Previous, FVector Left, FVector Right)
    {
        const int32 Here = Ground.Points.Num();
        Ground.Points.Append({Left,Right});
        if (Previous != INDEX_NONE)
        {
            Ground.Triangles.Append({Previous,Previous+1,Here+1,Previous,Here+1,Here});
        }
        Previous = Here;
    };
    FFernBed Ferns;
    FRandomStream Plants(73071);
    FRandomStream Understory(20741);
    const FLinearColor LeafColors[] = {{.126f,.258f,.069f,.52f}, {.204f,.308f,.062f,.52f}, {.098f,.276f,.103f,.52f}};
    for (int32 BandIndex = 0; BandIndex < Bands.Num(); ++BandIndex)
    {
        const FPlantingBand& Band = Bands[BandIndex];
        const int32 Steps = FMath::CeilToInt((FVector::Dist2D(Band.Start,Band.Bend)
            + FVector::Dist2D(Band.Bend,Band.End))/74);
        int32 PreviousSoil = INDEX_NONE;
        int32 PreviousLeft = INDEX_NONE;
        int32 PreviousRight = INDEX_NONE;
        for (int32 Index = 0; Index <= Steps; ++Index)
        {
            const double T = double(Index)/Steps;
            const FVector Begin = FMath::Lerp(Band.Start,Band.Bend,T);
            const FVector Finish = FMath::Lerp(Band.Bend,Band.End,T);
            const FVector Center = FMath::Lerp(Begin,Finish,T);
            const FVector Across = FVector::CrossProduct(FVector::UpVector,(Finish-Begin).GetSafeNormal2D());
            const double Taper = .16+.84*FMath::Sin(T*UE_DOUBLE_PI*.5);
            const double Width = FMath::Min(Band.HalfWidth*Taper*(1+.10*FMath::Sin(T*21)),AvailableWidth(Center)-77);
            if (Width < 20)
            {
                PreviousSoil = PreviousLeft = PreviousRight = INDEX_NONE;
                continue;
            }
            const FVector Left = Center-Across*Width+FVector(0,0,14);
            const FVector Right = Center+Across*Width+FVector(0,0,14);
            AppendSection(Soil,PreviousSoil,Left,Right);
            if (Band.bStoneEdge)
            {
                const FVector Lift(0,0,3.7);
                AppendSection(Stone,PreviousLeft,Left-Across*9+Lift,Left+Across*8+Lift);
                AppendSection(Stone,PreviousRight,Right-Across*8+Lift,Right+Across*9+Lift);
            }
            if (Width < 51 || Index == 0 || Index == Steps)
            {
                continue;
            }
            const double Side = Index%2 == 0 ? -1 : 1;
            const double Group = FMath::Sin(T*17.3+BandIndex*1.64)+.34*FMath::Cos(T*31.4);
            if (Group > -.36)
            {
                const FVector Root = Center+Across*(Width*Understory.FRandRange(-.30,.30))+FVector(0,0,15);
                const double Spread = FMath::Min(Width*.70,Understory.FRandRange(59,112));
                const int32 Color = FMath::Clamp(int32((Group+1.34)*1.15),0,2);
                Ferns.Add(Root,Spread,Understory,LeafColors[Color]);
            }
            if (Group < .23 || (Width > 160 && Index%5 == 2))
            {
                Shrub(Center+Across*Side*Width*.31+FVector(0,0,15),Plants.FRandRange(58,102));
            }
        }
    }

    auto* Mesh = NewObject<UProceduralMeshComponent>(this);
    Mesh->SetupAttachment(ParkRoot);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCastShadow(false);
    Soil.Section(Mesh,0);
    Stone.Section(Mesh,1);
    Ferns.SetSection(Mesh,2);
    Mesh->SetMaterial(0,TintMaterial(ConcreteSurface,Mesh,FLinearColor(.31f,.205f,.12f)));
    Mesh->SetMaterial(1,TintMaterial(ConcreteSurface,Mesh,FLinearColor(.63f,.57f,.47f)));
    Mesh->RegisterComponent();
    UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARK VERGE FERN GROUPS %d"),Ferns.Count);
}

void AOutdoorParkMode::BuildEastLake()
{
    using namespace OutdoorParkLayout;
    auto* Mesh = NewObject<UProceduralMeshComponent>(this);
    Mesh->SetupAttachment(ParkRoot);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCastShadow(false);
    FGroundSurface Walk, Edging, Water, WetEdge;
    for (const TConstArrayView<FVector> Path : {TConstArrayView<FVector>(EastLakeTowerPath),
        TConstArrayView<FVector>(EastLakeWheelPath)})
    {
        Walk.Strip(Path,-189,189,20.4);
        Edging.Strip(Path,-209,-189,21);
        Edging.Strip(Path,189,209,21);
        RegisterParkFootpath(Path,168);
    }

    // The gravel shelf follows the irregular waterline between clusters of natural stone.
    constexpr int32 ShoreSamples = 72;
    const auto Shore = [](int32 Sample, double Extra)
    {
        const double Angle = UE_DOUBLE_TWO_PI*(Sample%ShoreSamples)/ShoreSamples;
        const double Outline = 1+.066*FMath::Cos(3*Angle+.48)+.063*FMath::Sin(5*Angle-.67);
        return EastLakeCenter+FVector(FMath::Cos(Angle)*(1895*Outline+Extra),
            FMath::Sin(Angle)*(1110*Outline+Extra),0);
    };
    TArray<FVector> Bank;
    Water.Points.Add(EastLakeCenter);
    TArray<FLinearColor> Depth{FLinearColor::White};
    for (int32 Index = 0; Index <= ShoreSamples; ++Index)
    {
        const FVector Edge = Shore(Index,0);
        Water.Points.Append({Shore(Index,-148),Edge});
        Depth.Append({FLinearColor::White,FLinearColor::Black});
        Bank.Add(FVector(Edge.X,Edge.Y,0));
        if (Index > 0)
        {
            const int32 InnerA = Index*2-1;
            const int32 OuterA = InnerA+1;
            const int32 InnerB = InnerA+2;
            const int32 OuterB = InnerA+3;
            Water.Triangles.Append({0,InnerB,InnerA,InnerA,OuterB,OuterA,InnerA,InnerB,OuterB});
        }
        if (Index < ShoreSamples && Index%4 == 1)
        {
            const FVector DryEdge = Shore(Index,37)-FVector(0,0,7);
            PlaceSceneryProp(ParkRoot,TEXT("/Game/RealScenery/FlumeBoulder/Boulder/StaticMeshes/Boulder"),
                DryEdge,Index*31,.46+.11*(Index%5));
            const FVector Plant = Shore(Index,91)-FVector(0,0,7);
            Shrub(Plant,69+(Index%3)*16);
            Shrub(Plant+FVector(65,-39,0),49+(Index%5)*11);
        }
    }
    Edging.Strip(Bank,-57,-10,19.7);
    WetEdge.Strip(Bank,-12,7,18.2);
    Walk.Section(Mesh,0);
    Edging.Section(Mesh,1);
    Water.Section(Mesh,2,Depth);
    WetEdge.Section(Mesh,3);
    Mesh->SetMaterial(0,PavingSurface);
    Mesh->SetMaterial(1,TintMaterial(ConcreteSurface,Mesh,FLinearColor(.62f,.54f,.39f)));
    Mesh->SetMaterial(3,TintMaterial(ConcreteSurface,Mesh,FLinearColor(.235f,.27f,.21f)));
    auto* LakeWater = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Materials/ParkWaterEffects/LagoonReflection.LagoonReflection"));
    if (LakeWater)
    {
        EastLakeWater = UMaterialInstanceDynamic::Create(LakeWater,Mesh);
        Mesh->SetMaterial(2,EastLakeWater);
    }
    else
    {
        Mesh->SetMaterial(2,WaterSurface);
    }
    Mesh->RegisterComponent();

    const auto NearLakePath = [this](const FVector& Root)
    {
        return ParkFootpaths.ContainsByPredicate([&](const FParkFootpath& Path)
        {
            const FVector Near = FMath::ClosestPointOnSegment(Root,Path.Start,Path.End);
            return FVector::DistSquared2D(Root,Near) < FMath::Square(Path.HalfWidth+77);
        });
    };
    // Low reed pockets leave room for unobstructed sightlines from the deck.
    TArray<FVector> Reeds, ReedNormals;
    TArray<FLinearColor> ReedColors;
    TArray<int32> ReedTriangles;
    FRandomStream Margins(3151);
    for (int32 Anchor : {9,15,21,29,34,42,51,59,65})
    {
        const FVector BankPoint = Shore(Anchor,-17);
        const FVector AtDeck = FMath::ClosestPointOnSegment(BankPoint,EastLakeBoardwalk[0],EastLakeBoardwalk[2]);
        if (FVector::DistSquared2D(BankPoint,AtDeck) < FMath::Square(410.0))
        {
            continue;
        }
        for (int32 Cluster = 0; Cluster < 5; ++Cluster)
        {
            const FVector Foot = Shore(Anchor+Cluster/2-1,Margins.FRandRange(-46,18));
            if (NearLakePath(Foot))
            {
                continue;
            }
            for (int32 Blade = 0; Blade < 10; ++Blade)
            {
                const double Angle = Margins.FRandRange(0,UE_TWO_PI);
                const FVector Leaf = Bearing(Angle);
                const FVector Across(-Leaf.Y,Leaf.X,0);
                const FVector Root = Foot+Leaf*Margins.FRandRange(1,24)-FVector(0,0,4);
                const double Height = Margins.FRandRange(30,96);
                const double Spread = Margins.FRandRange(1.3,3.5);
                const FVector Elbow = Root+Leaf*(Height*.12)+FVector(0,0,Height*.55);
                const FVector Tip = Root+Leaf*(Height*.33)+FVector(0,0,Height);
                const FLinearColor Dark(.068f,.120f,.039f,0);
                const FLinearColor BladeColor = FLinearColor(.203f,.238f,.077f,0)*Margins.FRandRange(.66,1.23);
                const int32 First = Reeds.Num();
                Reeds.Append({Root-Across*Spread,Root+Across*Spread,Elbow-Across*Spread*.68,
                    Elbow+Across*Spread*.68,Tip});
                for (int32 Point = 0; Point < 5; ++Point)
                {
                    ReedNormals.Add((Leaf+FVector(0,0,.36)).GetSafeNormal());
                    ReedColors.Add(Point < 2 ? Dark : BladeColor);
                }
                ReedTriangles.Append({First,First+1,First+2,First+1,First+3,First+2,First+2,First+3,First+4,
                    First,First+2,First+1,First+1,First+2,First+3,First+2,First+4,First+3});
            }
        }
    }
    if (auto* ReedMaterial = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/RealScenery/Foliage/M_WoodlandCanopy.M_WoodlandCanopy")))
    {
        Mesh->CreateMeshSection_LinearColor(4,Reeds,ReedTriangles,ReedNormals,{},ReedColors,{},false);
        Mesh->SetMaterial(4,ReedMaterial);
    }

    for (int32 Anchor : {8,22,30,37,44,52,58,66})
    {
        for (int32 Offset = -1; Offset <= 2; ++Offset)
        {
            const FVector Root = Shore(Anchor+Offset,88+11*FMath::Abs(Offset))-FVector(0,0,6);
            const FVector Deck = FMath::ClosestPointOnSegment(Root,EastLakeBoardwalk[0],EastLakeBoardwalk[2]);
            if (!NearLakePath(Root) && FVector::DistSquared2D(Root,Deck) > FMath::Square(226.0))
            {
                Shrub(Root,42+(Anchor*13+Offset*17)%45);
            }
        }
    }

    const FVector JettyRoot = EastLakeBoardwalk[0];
    const FVector JettyEnd = EastLakeBoardwalk[2];
    RegisterParkFootpath(EastLakeBoardwalk,117);
    const FVector DeckWidth[] = {JettyEnd-FVector(215,0,0),JettyEnd+FVector(215,0,0)};
    RegisterParkFootpath(DeckWidth,100);
    for (double Y = JettyRoot.Y+147; Y <= JettyEnd.Y+103; Y += 24)
    {
        const bool bViewingBay = Y >= JettyEnd.Y-148;
        Box(EColor::Wood,{JettyRoot.X,Y,27},{bViewingBay ? 607.0 : 309.0,23,10});
    }
    for (double Side : {-1.0,1.0})
    {
        const FVector Near = JettyRoot+FVector(Side*152,180,24);
        const FVector Widen = JettyEnd+FVector(Side*152,-151,24);
        const FVector Corner = JettyEnd+FVector(Side*301,-151,24);
        const FVector Far = JettyEnd+FVector(Side*301,108,24);
        Fence(Near,Widen,94);
        Fence(Widen,Corner,94);
        Fence(Corner,Far,94);
        for (double Y : {1130.0,1530.0,1870.0})
        {
            Box(EColor::Concrete,{JettyRoot.X+Side*127,Y,14},{35,41,37});
        }
        for (double Along : {-126.,73.})
        {
            const FVector Foot = JettyEnd+FVector(Side*251,Along,0);
            RoundedBox(EColor::Concrete,Foot+FVector(0,0,10),{39,44,20});
            RoundedBox(EColor::Steel,Foot+FVector(0,0,21),{28,32,10});
            Box(EColor::Steel,Foot+FVector(0,0,31),{44,27,2});
            for (double Offset : {-14.,14.})
            {
                Disk(EColor::Steel,Foot+FVector(Offset,0,33),2,2);
            }
        }
    }
    const FVector AcrossJetty(301,0,0);
    const FVector FrontRail = JettyEnd+FVector(0,108,24);
    Fence(FrontRail-AcrossJetty,FrontRail+AcrossJetty,94);
    Tube(EColor::Wood,FrontRail-AcrossJetty+FVector(0,0,97),
        FrontRail+AcrossJetty+FVector(0,0,97),8);
    PlaceSceneryProp(ParkRoot,BenchMesh,JettyEnd+FVector(-197,-101,32),0,1.02);
    PlaceSceneryProp(ParkRoot,LampMesh,JettyRoot+FVector(207,160,23),90,.88);

    // A shallow gravel shelf meets the water, with irregular stone outcrops on the bank.
    const FVector Island(10365,2900,0);
    const FRotator IslandBearing(0,26,0);
    const auto IslandPoint = [&](double Angle,double Radius,double Height)
    {
        const double Rim = 1+.13*FMath::Sin(3*Angle+.52)+.071*FMath::Cos(5*Angle-.23);
        const FVector Offset = IslandBearing.RotateVector(FVector(425*FMath::Cos(Angle),248*FMath::Sin(Angle),0));
        return Island+Offset*(Radius*Rim)+FVector(0,0,Height+Radius*4*FMath::Sin(3*Angle));
    };
    const auto IslandBand = [&](FGroundSurface& Band,double InnerRadius,double OuterRadius,double InnerZ,double OuterZ)
    {
        constexpr int32 Sides = 48;
        for (int32 Index = 0; Index <= Sides; ++Index)
        {
            const double Angle = Index*UE_DOUBLE_TWO_PI/Sides;
            Band.Points.Append({IslandPoint(Angle,InnerRadius,InnerZ),IslandPoint(Angle,OuterRadius,OuterZ)});
            if (Index > 0)
            {
                const int32 A = (Index-1)*2;
                Band.Triangles.Append({A,A+2,A+1,A+1,A+2,A+3});
            }
        }
    };
    FGroundSurface IslandSoil, IslandGravel;
    constexpr int32 SoilSides = 48;
    IslandSoil.Points.Add(Island+FVector(0,0,66));
    for (int32 Side = 0; Side < SoilSides; ++Side)
    {
        IslandSoil.Points.Add(IslandPoint(Side*UE_DOUBLE_TWO_PI/SoilSides,.75,40));
        IslandSoil.Triangles.Append({0,(Side+1)%SoilSides+1,Side+1});
    }
    IslandBand(IslandGravel,.75,1.10,40,15);
    IslandSoil.Section(Mesh,5);
    IslandGravel.Section(Mesh,6);
    Mesh->SetMaterial(5,TintMaterial(ConcreteSurface,Mesh,FLinearColor(.31f,.27f,.17f)));
    Mesh->SetMaterial(6,TintMaterial(ConcreteSurface,Mesh,FLinearColor(.47f,.41f,.31f)));
    for (int32 Group : {0,1,4,5,8,11,12,15,17,18})
    {
        const double Angle = Group*UE_DOUBLE_TWO_PI/20;
        const FVector Rock = IslandPoint(Angle,.92,23);
        PlaceSceneryProp(ParkRoot,TEXT("/Game/RealScenery/FlumeBoulder/Boulder/StaticMeshes/Boulder"),
            Rock,Group*46,.37+.077*(Group%6));
    }
    for (int32 Plant = 0; Plant < 13; ++Plant)
    {
        const double Angle = Plant*2.39996323;
        const double Radius = .30+.37*FMath::Sqrt((Plant+.5)/13.0);
        Shrub(IslandPoint(Angle,Radius,62-Radius*34),57+Plant%4*14);
    }
    Tree(IslandPoint(2.3,.19,59),.88,false);
    Tree(IslandPoint(.7,.43,52),.67,false);

    GardenBed({9260,512,9},{417,153},FRotator(0,-20,0),5273,true);
    GardenBed({11640,405,9},{510,165},FRotator(0,16,0),5279,true);
    GardenBed({12970,567,9},{314,148},FRotator(0,-29,0),5293,false);
    GardenBed({9260,4460,9},{342,126},FRotator(0,26,0),5303,true);
    GardenBed({10880,4770,9},{461,162},FRotator(0,13,0),5329,false);
    // Backless seating sits below the north path, facing the lake.
    for (const FVector& Bench : {FVector(9820,4004,21),FVector(10475,4020,21)})
    {
        const FRotator Align(0,5,0);
        Box(EColor::Paving,Bench-FVector(0,0,2),{358,171,8},Align);
        for (double Side : {-1.0,1.0})
        {
            RoundedBox(EColor::Concrete,Bench+Align.RotateVector(FVector(Side*101,0,19)),{34,48,43},Align);
        }
        for (double Slat : {-20.0,0.0,20.0})
        {
            RoundedBox(EColor::Wood,Bench+Align.RotateVector(FVector(0,Slat,47)),{279,17,7},Align);
        }
    }
    Tree({10060,4920,0},1.19,false);
    Tree({10480,5060,0},1.31,true);
    RestShelter({11710,4980,9},FRotator(0,17,0));

    for (const FVector& Lamp : {FVector(8920,1290,9),FVector(10190,578,9),FVector(12100,721,9),
        FVector(13210,1100,9),FVector(9650,4510,9),FVector(11210,4660,9)})
    {
        PlaceSceneryProp(ParkRoot,LampMesh,Lamp,0,.94);
    }
    const auto Waymarker = [&](FVector Ground, const TCHAR* Caption, double Yaw, FVector Branch)
    {
        Tube(EColor::Teal,Ground+FVector(0,0,24),Ground+FVector(0,0,205),11);
        const FRotator Facing(0,Yaw,0);
        const double ArrowSide = FMath::Sign(FVector::DotProduct(Branch,Facing.RotateVector(FVector::RightVector)));
        const FVector Plate = Ground+FVector(0,0,202);
        auto* Label = Sign(Plate-Facing.RotateVector(FVector(0,ArrowSide*10,0)),Caption,Facing,1.10);
        Label->SetTextRenderColor(FColor(255,238,197));
        const auto Mark = [&](double Y,double Z) { return Plate+Facing.RotateVector(FVector(15,Y,Z)); };
        const FVector Tip = Mark(ArrowSide*87,0);
        const FVector Tail = Mark(ArrowSide*65,0);
        Tube(EColor::Gold,Tail,Tip,3.4);
        for (double Z : {-7.,7.})
        {
            Tube(EColor::Gold,Tip,Mark(ArrowSide*78,Z),3.4);
        }
    };
    Waymarker(EastLakeBoardwalk[0]+FVector(-229,-220,0),TEXT("湖畔栈道"),182,EastLakeBoardwalk[1]-EastLakeBoardwalk[0]);
    Waymarker({8665,2752,0},TEXT("摩天轮"),202,EastLakeWheelPath[1]-EastLakeWheelPath[0]);
    Waymarker({8690,2220,0},TEXT("跳楼机"),198,EastLakeTowerPath[3]-EastLakeTowerPath[2]);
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

    // These are distances along the paving centerline, including the bends on each branch.
    const auto PathLength = [](TConstArrayView<FVector> Path)
    {
        double Centimeters = 0;
        for (int32 Index = 1; Index < Path.Num(); ++Index)
        {
            Centimeters += FVector::Dist2D(Path[Index-1],Path[Index]);
        }
        return Centimeters;
    };
    struct FParadeDestination
    {
        int32 Section;
        const TCHAR* Name;
        double ApproachLength;
    };
    const FParadeDestination Stops[] = {
        {9,TEXT("摩天轮方向"),PathLength(ParadeEastLink)},
        {ParadeWaterGardenSection,TEXT("水景花园"),525},
        {63,TEXT("激流勇进方向"),PathLength(ParadeNorthLink)},
        {96,TEXT("入口"),PathLength(ParadeWestLink)},
        {ParadeMarketSection,TEXT("休息街区"),930},
        {ParadeTheatreSection,TEXT("演艺广场"),850},
        {154,TEXT("海盗船方向"),PathLength(ParadeSouthLink)}
    };
    for (int32 Stop = 0; Stop < UE_ARRAY_COUNT(Stops); ++Stop)
    {
        const int32 Next = (Stop+1)%UE_ARRAY_COUNT(Stops);
        const int32 First = Stops[Stop].Section;
        const int32 Last = Stops[Next].Section + (Next == 0 ? ParadeSections : 0);
        const int32 Station = (First+Last)/2;
        const FVector Along = (ParadePoint(Station+1)-ParadePoint(Station-1)).GetSafeNormal2D();
        const FVector Out = FVector::CrossProduct(Along,FVector::UpVector);
        const FVector Post = ParadePoint(Station) + Out*467;
        RoundedBox(EColor::Concrete,Post+FVector(0,0,35),{64,64,42});
        Tube(EColor::Steel,Post+FVector(0,0,50),Post+FVector(0,0,250),11);
        Disk(EColor::Gold,Post+FVector(0,0,254),13,11);
        for (int32 Direction : {-1,1})
        {
            const int32 TargetSection = Direction > 0 ? Last : First;
            const FParadeDestination& Destination = Stops[Direction > 0 ? Next : Stop];
            double Remaining = Destination.ApproachLength;
            for (int32 Section = Station; Section != TargetSection; Section += Direction)
            {
                Remaining += FVector::Dist2D(ParadePoint(Section),ParadePoint(Section+Direction));
            }
            const FString Distance = FString::Printf(TEXT("%d m"),FMath::RoundToInt(Remaining/100));
            const FRotator Facing = (-Along*Direction).Rotation();
            const FVector Blade = Post + Facing.Vector()*19 - Out*70;
            Sign(Blade+FVector(0,0,212),Destination.Name,Facing,1.06);
            Sign(Blade+FVector(0,0,162),*Distance,Facing,.76);
        }
    }

    // A recessed lay-by gives the east approach room to stop and look out toward the coaster.
    const FVector Inbound = EastOverlookHeading;
    const FVector TowardView = EastOverlookNormal;
    const FRotator Outlook = Inbound.Rotation();
    const FVector Terrace = EastOverlookCenter;
    Road.Strip(EastOverlookAccess,-158,158,19.4);
    RegisterParkFootpath(EastOverlookAccess,134);
    const FVector Front[] = {Terrace-Inbound*455,Terrace+Inbound*455};
    Road.Strip(Front,-224,224,19.6);
    RegisterParkFootpath(Front,195);
    RestShelter(Terrace+TowardView*4+FVector(0,0,8),Outlook);
    Fence(Terrace-Inbound*475+TowardView*254+FVector(0,0,18),
        Terrace+Inbound*475+TowardView*254+FVector(0,0,18),100);
    for (double Side : {-1.0,1.0})
    {
        const FVector Bed = Terrace+Inbound*Side*508+TowardView*205;
        GardenBed(Bed+FVector(0,0,9),{202,146},Outlook,Side < 0 ? 2801 : 2803,true);
        FanPalm(Bed+TowardView*91,.82,Outlook.Yaw+Side*65);
    }
    const FVector NamePost = Terrace-Inbound*345-TowardView*150;
    Tube(EColor::Teal,NamePost+FVector(0,0,19),NamePost+FVector(0,0,223),10);
    Sign(NamePost+FVector(0,0,224),TEXT("观景台"),(-TowardView).Rotation(),.98);

    Road.Strip(ParadeMarketPath,-205,205,19.6);
    Curb.Strip(ParadeMarketPath,-222,-205,20.1);
    Curb.Strip(ParadeMarketPath,205,222,20.1);
    RegisterParkFootpath(ParadeMarketPath,176);
    BuildParadeMarket();

    Road.Section(Mesh,0);
    Curb.OutsidePaving(Road).Section(Mesh,1);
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
    if (BlocksParadeWalking(Previous,Requested))
    {
        return Previous;
    }
    const FVector Ground(Requested.X, Requested.Y, 0);
    const double Radius = Ground.Size2D();
    if (Radius >= OutdoorParkLayout::FountainWalkRadius && Radius <= 1990)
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
    Compare(Radial * FMath::Clamp(Radius, OutdoorParkLayout::FountainWalkRadius, 1990.0));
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
        bAwayFromParkDirectory |= FVector::DistSquared2D(Previous, OutdoorParkLayout::PlazaArrival) > FMath::Square(170.0);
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
