#include "OutdoorParkMode.h"
#include "OutdoorParkLayout.h"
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

    void AddRing(FVector Center, double Inner, double Outer, double StartAngle = 0, double EndAngle = UE_DOUBLE_TWO_PI)
    {
        constexpr int32 Sides = 72;
        const int32 Start = Points.Num();
        for (int32 I = 0; I <= Sides; ++I)
        {
            const double Angle = FMath::Lerp(StartAngle,EndAngle,double(I)/Sides);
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

    void AddStoneProfile(FVector Center, TArrayView<const FVector2D> Profile)
    {
        constexpr int32 Sides = 144;
        double HeightUV = 0;
        for (int32 Segment = 1; Segment < Profile.Num(); ++Segment)
        {
            const FVector2D From = Profile[Segment-1];
            const FVector2D To = Profile[Segment];
            const FVector2D Delta = To-From;
            const FVector2D Normal = FVector2D(Delta.Y,-Delta.X).GetSafeNormal();
            const double NextUV = HeightUV + Delta.Size()/100;
            const int32 Start = Points.Num();
            for (int32 I = 0; I <= Sides; ++I)
            {
                const double Angle = I * UE_DOUBLE_TWO_PI / Sides;
                const FVector Radial(FMath::Cos(Angle),FMath::Sin(Angle),0);
                const FVector SurfaceNormal = Radial*Normal.X + FVector::UpVector*Normal.Y;
                const double Around = Angle * (From.X+To.X) / 200;
                Vertex(Center+Radial*From.X+FVector(0,0,From.Y),SurfaceNormal,{Around,HeightUV});
                Vertex(Center+Radial*To.X+FVector(0,0,To.Y),SurfaceNormal,{Around,NextUV});
                if (I > 0)
                {
                    const int32 A = Start + (I-1)*2;
                    Indices.Append({A,A+3,A+2,A,A+1,A+3});
                }
            }
            HeightUV = NextUV;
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
            const double Spread = FMath::SmoothStep(.47,1.0,T);
            const double Width = Radius * (1-.28*T+.62*Spread+.10*FMath::Sin(T*36+Phase*4));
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
        Disk(EColor::Concrete, Center + FVector(0,0,62), 616, 60);
        const FVector2D BasinProfile[] = {
            {630,26}, {637,30}, {637,37}, {630,43}, {619,48}, {619,81},
            {625,86}, {631,92}, {631,102}, {626,108}, {618,110}, {605,110},
            {598,107}, {593,101}, {591,89}
        };
        const FVector2D BowlProfile[] = {
            {114,90}, {111,102}, {96,109}, {89,120}, {86,143},
            {91,156}, {103,165}, {126,173}, {147,182}, {158,190},
            {162,198}, {159,203}, {153,204}, {147,201}, {144,194}
        };
        FFountainMesh Stone, Paving, PlantingBeds;
        Stone.AddStoneProfile(Center,BasinProfile);
        Stone.AddStoneProfile(Center,BowlProfile);
        constexpr double InlayHeight = OutdoorParkLayout::PlazaPavingHeight+.55;
        constexpr double SoilHeight = OutdoorParkLayout::PlazaPavingHeight+1.2;
        Paving.AddRing(Center+FVector(0,0,InlayHeight),677,688);
        Paving.AddRing(Center+FVector(0,0,InlayHeight),705,712);

        for (int32 Bed = 0; Bed < 8; ++Bed)
        {
            const double Middle = (Bed+.46)*UE_DOUBLE_TWO_PI/8;
            PlantingBeds.AddRing(Center+FVector(0,0,SoilHeight),641,677,Middle-.15,Middle+.15);
            for (int32 Plant = 0; Plant < 7; ++Plant)
            {
                const double Angle = Middle+(Plant-3)*.037+FMath::Sin(Bed*4.3+Plant*1.9)*.011;
                const double Radius = 657+5*FMath::Sin(Plant*3.1+Bed);
                Shrub(At(Radius,Angle,SoilHeight),23+(Plant*3+Bed*5)%15);
            }
        }

        auto* Masonry = NewObject<UProceduralMeshComponent>(this);
        Masonry->SetupAttachment(ParkRoot);
        Masonry->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if (UMaterialInterface* StoneSurface = ConcreteSurface ? ConcreteSurface.Get() : Surface.Get())
        {
            auto* Limestone = UMaterialInstanceDynamic::Create(StoneSurface,Masonry);
            Limestone->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.47f,.40f,.31f));
            Limestone->SetScalarParameterValue(TEXT("Roughness"),.78f);
            auto* Granite = UMaterialInstanceDynamic::Create(StoneSurface,Masonry);
            Granite->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.22f,.24f,.22f));
            Granite->SetScalarParameterValue(TEXT("Roughness"),.83f);
            auto* Soil = UMaterialInstanceDynamic::Create(StoneSurface,Masonry);
            Soil->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.13f,.088f,.053f));
            Soil->SetScalarParameterValue(TEXT("Roughness"),.94f);
            Stone.Apply(Masonry,0,Limestone);
            Paving.Apply(Masonry,1,Granite);
            PlantingBeds.Apply(Masonry,2,Soil);
        }
        Masonry->RegisterComponent();

        constexpr int32 Tiles = 96;
        for (int32 I = 0; I < Tiles; ++I)
        {
            const double Angle = (I+.5)*UE_DOUBLE_TWO_PI/Tiles;
            const FRotator Tangent(0,FMath::RadiansToDegrees(Angle)+90,0);
            const EColor Glaze = I%8 == 1 || I%8 == 6 ? EColor::Blue : EColor::Teal;
            RoundedBox(Glaze,At(619,Angle,63),{38.7,7,19},Tangent);
        }
        Pool.AddRing(Center + FVector(0,0,Level), .25, 594);
        Pool.AddRing(Center + FVector(0,0,199), .25, 151);
    }

    if (bFlightChairs)
    {
        constexpr double Rim = 1333;
        constexpr int32 Blocks = 56;
        for (int32 I = 0; I < Blocks; ++I)
        {
            const double Angle = (I + .5) * UE_DOUBLE_TWO_PI / Blocks;
            const FRotator Tangent(0,FMath::RadiansToDegrees(Angle)+90,0);
            RoundedBox(I % 5 == 0 ? EColor::Sand : EColor::Cream,At(Rim,Angle,Level+9),
                {Rim * UE_DOUBLE_TWO_PI/Blocks+.8,54,16},Tangent);
            RoundedBox(EColor::Concrete,At(1116,Angle,85),
                {1116 * UE_DOUBLE_TWO_PI/Blocks,29,14},Tangent);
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
        Jets.AddJet(Nozzle, Impact, bFlightChairs ? 104 + 37*Phase : 114 + 59*Phase,
            bFlightChairs ? 3.1 : 2.8 + .85*Phase, Phase);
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
    UMaterialInterface* StillWater = bFlightChairs ? nullptr : LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Materials/ParkWaterEffects/FountainPool"));
    if (StillWater)
    {
        Pool.Apply(Water,0,StillWater);
    }
    else if (WaterSurface)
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
