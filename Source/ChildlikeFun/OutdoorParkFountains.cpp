#include "OutdoorParkMode.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
struct FFountainMesh
{
    TArray<FVector> Points;
    TArray<int32> Indices;
    TArray<FVector> Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> Colors;

    void Vertex(FVector Position, FVector Normal, FVector2D UV, double Phase = 0)
    {
        Points.Add(Position);
        Normals.Add(Normal);
        UVs.Add(UV);
        Colors.Emplace(Phase, 0, 0);
    }

    void AddRing(FVector Center, double Inner, double Outer)
    {
        constexpr int32 Sides = 72;
        const int32 Start = Points.Num();
        for (int32 I = 0; I <= Sides; ++I)
        {
            const double Angle = I * UE_DOUBLE_TWO_PI / Sides;
            const FVector Radial(FMath::Cos(Angle), FMath::Sin(Angle), 0);
            for (const double Radius : {Inner, Outer})
            {
                const FVector Position = Center + Radial * Radius;
                Vertex(Position, FVector::UpVector, FVector2D(Position.X, Position.Y) / 100);
            }
            if (I > 0)
            {
                const int32 A = Start + (I - 1) * 2;
                Indices.Append({A, A+2, A+3, A, A+3, A+1});
            }
        }
    }

    void AddWake(FVector Center, double Radius, double Phase)
    {
        const int32 A = Points.Num();
        Vertex(Center + FVector(-Radius,-Radius,0), FVector::UpVector, {0,0}, Phase);
        Vertex(Center + FVector(-Radius, Radius,0), FVector::UpVector, {0,1}, Phase);
        Vertex(Center + FVector( Radius, Radius,0), FVector::UpVector, {1,1}, Phase);
        Vertex(Center + FVector( Radius,-Radius,0), FVector::UpVector, {1,0}, Phase);
        Indices.Append({A, A+1, A+2, A, A+2, A+3});
    }

    void AddJet(FVector Start, FVector End, double Rise, double Radius, double Phase)
    {
        constexpr int32 Segments = 24;
        constexpr int32 Sides = 7;
        const int32 Base = Points.Num();
        const FVector Horizontal = (End - Start).GetSafeNormal2D();
        const FVector Across = FVector::CrossProduct(Horizontal, FVector::UpVector);
        for (int32 Step = 0; Step <= Segments; ++Step)
        {
            const double T = double(Step) / Segments;
            const double Arc = 4 * Rise * T * (1 - T);
            const double Wander = FMath::Sin(T * 12 + Phase * UE_DOUBLE_TWO_PI) * T * T;
            const FVector At = FMath::Lerp(Start, End, T) + FVector(0,0,Arc) + Across * (Radius * .65 * Wander);
            const FVector Axis = (End - Start + FVector(0,0,4 * Rise * (1 - 2 * T))).GetSafeNormal();
            const FVector Other = FVector::CrossProduct(Axis, Across);
            const double Width = Radius * (1 + .28 * T + .14 * FMath::Sin(T * 24 + Phase * 4));
            for (int32 Side = 0; Side <= Sides; ++Side)
            {
                const double V = double(Side) / Sides;
                const double Angle = V * UE_DOUBLE_TWO_PI;
                const FVector Out = Across * FMath::Cos(Angle) + Other * FMath::Sin(Angle);
                Vertex(At + Out * Width, Out, {T,V}, Phase);
                if (Step > 0 && Side > 0)
                {
                    const int32 D = Base + Step * (Sides + 1) + Side;
                    const int32 B = D - Sides - 1;
                    Indices.Append({B-1, D, B, B-1, D-1, D});
                }
            }
        }
    }

    void Apply(UProceduralMeshComponent* Mesh, int32 Section, UMaterialInterface* Material) const
    {
        if (Material && !Points.IsEmpty())
        {
            Mesh->CreateMeshSection_LinearColor(Section, Points, Indices, Normals, UVs, Colors, {}, false, false);
            Mesh->SetMaterial(Section, Material);
        }
    }
};
}

void AOutdoorParkMode::BuildFountain(FVector Center, bool bFlightChairs)
{
    constexpr double PlazaLevel = 96;
    constexpr double ChairLevel = 75;
    const double Level = bFlightChairs ? ChairLevel : PlazaLevel;
    const double NozzleRadius = bFlightChairs ? 1270 : 480;
    const double CatchRadius = bFlightChairs ? 1180 : 195;
    const int32 Count = bFlightChairs ? 26 : 15;
    const auto At = [&](double Radius, double Angle, double Z)
    {
        return Center + FVector(FMath::Cos(Angle)*Radius, FMath::Sin(Angle)*Radius, Z);
    };

    FFountainMesh Pool, Wakes, Jets;
    if (bFlightChairs)
    {
        Pool.AddRing(Center + FVector(0,0,Level), 1110, 1323);
    }
    else
    {
        Disk(EColor::Concrete, Center + FVector(0,0,62), 620, 60);
        Disk(EColor::Sand, Center + FVector(0,0,44), 632, 17);
        Disk(EColor::Concrete, Center + FVector(0,0,98), 139, 56);
        Disk(EColor::Sand, Center + FVector(0,0,146), 81, 42);
        Disk(EColor::Cream, Center + FVector(0,0,179), 143, 24);
        Disk(EColor::Concrete, Center + FVector(0,0,188), 141, 21);
        Pool.AddRing(Center + FVector(0,0,Level), .25, 594);
        Pool.AddRing(Center + FVector(0,0,199), .25, 129);
    }

    const double Rim = bFlightChairs ? 1333 : 602;
    constexpr int32 Blocks = 56;
    for (int32 I = 0; I < Blocks; ++I)
    {
        const double Angle = (I + .5) * UE_DOUBLE_TWO_PI / Blocks;
        const FRotator Tangent(0, FMath::RadiansToDegrees(Angle) + 90, 0);
        const FVector Border = At(Rim, Angle, Level);
        RoundedBox(I % 5 == 0 ? EColor::Sand : EColor::Cream, Border + FVector(0,0,9),
            {Rim * UE_DOUBLE_TWO_PI/Blocks+.8, bFlightChairs ? 54.0 : 62.0, 16}, Tangent);
        if (bFlightChairs)
        {
            RoundedBox(EColor::Concrete, At(1116, Angle, 85),
                {1116 * UE_DOUBLE_TWO_PI/Blocks, 29, 14}, Tangent);
        }
        else
        {
            RoundedBox(EColor::Concrete, Border - FVector(0,0,19),
                {Rim * UE_DOUBLE_TWO_PI/Blocks+.7, 59, 38}, Tangent);
        }
    }

    for (int32 I = 0; I < Count; ++I)
    {
        const double Angle = I * UE_DOUBLE_TWO_PI / Count;
        // The west bridge crosses the fly-chair pond at the boarding lane.
        if (bFlightChairs && FMath::Cos(Angle) < -.975)
        {
            continue;
        }
        const double Phase = FMath::Frac(I * .61803398);
        const FVector Nozzle = At(NozzleRadius, Angle, Level + 5);
        const FVector Impact = At(CatchRadius, Angle + .031, Level + .4);
        Disk(EColor::Steel, Nozzle - FVector(0,0,3), 12, 5);
        Disk(EColor::Gold, Nozzle + FVector(0,0,1), 5.8, 5.5);
        Jets.AddJet(Nozzle, Impact, bFlightChairs ? 104 + 37*Phase : 118 + 47*Phase,
            bFlightChairs ? 3.1 : 3.55, Phase);
        Wakes.AddWake(Impact + FVector(0,0,.7), bFlightChairs ? 50 : 62, Phase);
    }
    if (!bFlightChairs)
    {
        Disk(EColor::Gold, Center + FVector(0,0,202), 19, 8);
        for (int32 I = 0; I < 5; ++I)
        {
            const double Angle = I * UE_DOUBLE_TWO_PI / 5;
            const FVector Impact = At(77, Angle + .15, 199.5);
            Jets.AddJet(At(8, Angle, 208), Impact, I % 2 ? 108 : 142, 3.9, I / 5.0);
            Wakes.AddWake(Impact + FVector(0,0,.7), 42, I / 5.0);
        }
    }
    auto* Water = NewObject<UProceduralMeshComponent>(this);
    Water->SetupAttachment(ParkRoot);
    Water->SetCastShadow(false);
    Water->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (WaterSurface)
    {
        auto* PoolFinish = UMaterialInstanceDynamic::Create(WaterSurface, Water);
        PoolFinish->SetVectorParameterValue(TEXT("Tint"), FLinearColor(.060f, .27f, .27f));
        Pool.Apply(Water, 0, PoolFinish);
    }
    Water->RegisterComponent();

    // Water columns and foam use two combined meshes per basin. All flow is animated in the shader.
    auto* Spray = NewObject<UProceduralMeshComponent>(this);
    Spray->SetupAttachment(ParkRoot);
    Spray->SetCastShadow(false);
    Spray->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Spray->SetTranslucentSortPriority(1);
    Jets.Apply(Spray, 0, LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Materials/ParkWaterEffects/FountainStream")));
    Wakes.Apply(Spray, 1, LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Materials/ParkWaterEffects/FountainWake")));
    Spray->RegisterComponent();
}
