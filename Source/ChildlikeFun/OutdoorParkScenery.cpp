#include "OutdoorParkMode.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

void AOutdoorParkMode::BuildParkScenery()
{
    // Continuous foothills rise outside the level apron. Vertex colors keep the
    // ridgeline legible at a distance without separate terrain draw calls.
    TArray<FVector> Vertices, Normals;
    TArray<int32> Indices;
    TArray<FVector2D> UVs;
    constexpr int32 Samples = 128;
    constexpr int32 Rows = 23;
    const auto Elevation = [](double A, double T)
    {
        const double Ridge = 0.49 + 0.14 * FMath::Sin(A * 5 + 1.6) + 0.09 * FMath::Sin(A * 13);
        const double Shape = FMath::Exp(-25.0 * FMath::Square(T - Ridge));
        const double Peaks = 0.64 + 0.16 * FMath::Sin(A * 7) + 0.15 * FMath::Cos(A * 17)
            + 0.08 * FMath::Sin(A * 31 + T * 14);
        return 5400.0 * Shape * Peaks * FMath::Clamp(T * 8.0, 0.0, 1.0) - 80;
    };
    for (int32 Row = 0; Row <= Rows; ++Row)
    {
        const double T = double(Row) / Rows;
        const double Radius = FMath::Lerp(12900.0, 58800.0, T);
        for (int32 Sample = 0; Sample <= Samples; ++Sample)
        {
            const double A = UE_DOUBLE_TWO_PI * Sample / Samples;
            Vertices.Add({ FMath::Cos(A) * Radius, FMath::Sin(A) * Radius * 0.86, Elevation(A, T) });
            UVs.Add({A / UE_DOUBLE_TWO_PI, T});
            Normals.Add(FVector::ZeroVector);
            if (Row > 0 && Sample > 0)
            {
                const int32 D = Vertices.Num() - 1;
                const int32 C = D - 1;
                const int32 B = D - (Samples + 1);
                const int32 AA = B - 1;
                // Unreal's front face uses clockwise triplets.
                Indices.Append({AA, B, D, AA, D, C});
            }
        }
    }
    for (int32 I = 0; I < Indices.Num(); I += 3)
    {
        const int32 A = Indices[I], B = Indices[I + 1], C = Indices[I + 2];
        const FVector Normal = FVector::CrossProduct(Vertices[C] - Vertices[A], Vertices[B] - Vertices[A]);
        Normals[A] += Normal;
        Normals[B] += Normal;
        Normals[C] += Normal;
    }
    for (FVector& Normal : Normals)
    {
        Normal.Normalize();
    }
    auto* Ridges = NewObject<UProceduralMeshComponent>(this);
    Ridges->SetupAttachment(ParkRoot);
    Ridges->CreateMeshSection_LinearColor(0, Vertices, Indices, Normals, UVs, {}, {}, false);
    if (Surface)
    {
        auto* Ground = UMaterialInstanceDynamic::Create(Surface, Ridges);
        Ground->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.10f, 0.145f, 0.085f));
        Ridges->SetMaterial(0, Ground);
    }
    Ridges->SetCastShadow(false);
    Ridges->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ridges->RegisterComponent();

    FRandomStream Scenery(41981);
    // Stagger the wooded perimeter, with the south entry kept open.
    for (int32 I = 0; I < 132; ++I)
    {
        const double A = UE_DOUBLE_TWO_PI * I / 132.0 + Scenery.FRandRange(-0.022f, 0.022f);
        const double R = Scenery.FRandRange(1.015f, 1.28f);
        const FVector Base(12200 * R * FMath::Cos(A), 9500 * R * FMath::Sin(A), 0);
        if (Base.X < -10500 && FMath::Abs(Base.Y) < 2550)
        {
            continue;
        }
        Tree(Base, Scenery.FRandRange(1.05f, 1.94f), I % 14 == 0);
    }

    // A formal entry avenue runs between brick-edged lawns and the fountain.
    Box(EColor::Paving, {-5950, 0, 10}, {8100, 1750, 20});
    for (double Side : {-1.0, 1.0})
    {
        Box(EColor::Brick, {-6100, Side * 943, 18}, {7500, 145, 18});
        for (int32 Row = 0; Row < 7; ++Row)
        {
            const FVector C(-9960 + 1060 * Row, Side * 1530, 16);
            Disk(EColor::Cream, C + FVector(0,0,41), 319, 81);
            Disk(EColor::DarkLeaf, C + FVector(0,0,80), 299, 12);
            Tree(C + FVector(40,0,83), 1.19, Row % 3 == 0);
            for (int32 P = 0; P < 22; ++P)
            {
                const double A = 2.39996 * P;
                const double R = Scenery.FRandRange(130, 276);
                const FVector Flower = C + FVector(R * FMath::Cos(A), R * FMath::Sin(A), Scenery.FRandRange(92, 139));
                Form(EForm::Sphere, P % 3 ? EColor::Flower : EColor::Blossom, Flower, {42,43,35});
            }
            const FVector Bench = C + FVector(-120, -Side * 400, 0);
            for (double X : {-78.0, 78.0})
            {
                Box(EColor::Steel, Bench + FVector(X,0,30), {12,38,60});
            }
            for (int32 Slat = 0; Slat < 4; ++Slat)
            {
                Box(EColor::Wood, Bench + FVector(0,-22 + 14 * Slat,61), {196,11,7});
                Box(EColor::Wood, Bench + FVector(0,Side * 30,79 + Slat * 12), {196,7,9});
            }
            Beam(EColor::Teal, C + FVector(-400, -Side*300, 0), C + FVector(-400, -Side*300, 280), 18);
            Form(EForm::Sphere, EColor::IvoryLight, C + FVector(-400,-Side*300,304), {48,48,55});
        }
    }

    // Layered Art Deco fascia, ticket kiosks and entry lamps form the near edge
    // of the reference composition.
    for (int32 Bay = -4; Bay <= 4; ++Bay)
    {
        const double Y = Bay * 443;
        const double Rise = 126.0 * (1.0 - FMath::Abs(Bay) / 4.0);
        Box(EColor::Coral, {-10807, Y, 413 + Rise}, {54, 450, 73});
        Box(EColor::Gold, {-10839, Y, 444 + Rise}, {33, 450, 15});
        Box(EColor::Cream, {-10820, Y, 461 + Rise}, {63, 450, 26});
        if (Bay != 4)
        {
            const FVector Pier(-10715, Y + 225, 0);
            Box(EColor::Cream, Pier + FVector(0,0,200), {96,80,400});
            Box(EColor::Brick, Pier + FVector(0,0,37), {124,109,74});
            Form(EForm::Sphere, EColor::IvoryLight, Pier + FVector(-65,0,310), {38,38,47});
        }
    }
    for (double Side : {-1.0, 1.0})
    {
        const FVector Kiosk(-10700, Side * 1470, 0);
        for (int32 Panel = 0; Panel < 4; ++Panel)
        {
            const FVector Frame = Kiosk + FVector(-43, -135 + 90 * Panel, 197);
            Box(EColor::Gold, Frame, {23,82,114});
            Box(EColor::IvoryLight, Frame + FVector(-13,0,0), {4,70,100});
            Box(EColor::Wood, Frame + FVector(-17,0,0), {9,8,105});
        }
    }
    for (int32 I = 0; I < 44; ++I)
    {
        const double A = 2.39996 * I;
        const double R = Scenery.FRandRange(570, 720);
        const FVector C(R * FMath::Cos(A), R * FMath::Sin(A), Scenery.FRandRange(60, 88));
        Form(EForm::Sphere, I % 3 ? EColor::Moss : EColor::Flower, C, {76,83,62});
    }
}
