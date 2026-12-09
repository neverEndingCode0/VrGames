#include "OutdoorParkMode.h"

#include "Camera/CameraActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
constexpr double SprayDuration = 1.45;
constexpr double FoamDuration = 3.1;
constexpr int32 MistCount = 52;
constexpr int32 FoamCount = 24;
}

void AOutdoorParkMode::BuildFlumeSpray()
{
    auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane"));
    auto* Mist = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkWaterEffects/FlumeMist"));
    auto* Foam = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkWaterEffects/FlumeFoam"));
    if (!Plane || !Mist || !Foam)
    {
        return;
    }

    const auto MakeBatch = [&](UMaterialInterface* Base, TObjectPtr<UMaterialInstanceDynamic>& Instance,
        int32 Count, TArray<FTransform>& Transforms)
    {
        auto* Batch = NewObject<UInstancedStaticMeshComponent>(this);
        Batch->SetupAttachment(ParkRoot);
        Batch->SetMobility(EComponentMobility::Movable);
        Batch->SetStaticMesh(Plane);
        Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Batch->SetCastShadow(false);
        Batch->SetVisibility(false);
        Batch->RegisterComponent();
        Instance = UMaterialInstanceDynamic::Create(Base, Batch);
        Batch->SetMaterial(0, Instance);
        Transforms.Init(FTransform::Identity, Count);
        Batch->AddInstances(Transforms, false);
        return Batch;
    };
    FlumeMist = MakeBatch(Mist, FlumeMistMaterial, MistCount, FlumeMistTransforms);
    FlumeFoam = MakeBatch(Foam, FlumeFoamMaterial, FoamCount, FlumeFoamTransforms);

    FRandomStream Random(96103);
    for (int32 Index = 0; Index < MistCount + FoamCount; ++Index)
    {
        const double Side = Index % 2 == 0 ? 1 : -1;
        FlumeParticles.Add({
            FVector(Random.FRandRange(-87, 38), Side * Random.FRandRange(32, 61), Random.FRandRange(4, 23)),
            FVector(Random.FRandRange(-260, 16), Side * Random.FRandRange(110, 348), Random.FRandRange(160, 480)),
            Random.FRandRange(36, 134), Random.FRandRange(0, 0.28), Random.FRandRange(0, 360)
        });
    }
}

void AOutdoorParkMode::PositionFlumeSpray(double Seconds)
{
    if (!FlumeMist || !FlumeFoam)
    {
        return;
    }
    const bool bMist = Seconds >= 0 && Seconds < SprayDuration;
    const bool bFoam = Seconds >= 0 && Seconds < FoamDuration;
    FlumeMist->SetVisibility(bMist);
    FlumeFoam->SetVisibility(bFoam);

    const FVector Waterline = FlumeSplash + FVector(-154, 0, -37);
    if (bMist)
    {
        const FVector Eye = ViewCamera->GetActorLocation();
        for (int32 Index = 0; Index < MistCount; ++Index)
        {
            const FFlumeParticle& Particle = FlumeParticles[Index];
            const double Time = Seconds - Particle.Start;
            const double Age = FMath::Max(0.0, Time);
            FVector Offset = Particle.Origin + Particle.Velocity * Age;
            Offset.Z -= 390 * FMath::Square(Age);
            const double Size = Time > 0 && Offset.Z > 0 ? (Particle.Size + Age * 95) / 100 : 0.001;
            const FVector Position = Waterline + Offset;
            const FQuat Facing = FRotationMatrix::MakeFromZ(Eye - Position).ToQuat()
                * FQuat(FVector::UpVector, FMath::DegreesToRadians(Particle.Spin + Age * 37));
            FlumeMistTransforms[Index] = FTransform(Facing, Position, FVector(Size, Size * 1.3, 1));
        }
        const float Opacity = 0.58f * (1.0f - FMath::SmoothStep(0.58, SprayDuration, Seconds));
        FlumeMistMaterial->SetScalarParameterValue(TEXT("Opacity"), Opacity);
        FlumeMist->BatchUpdateInstancesTransforms(0, FlumeMistTransforms, false, true);
    }
    if (bFoam)
    {
        for (int32 Index = 0; Index < FoamCount; ++Index)
        {
            const FFlumeParticle& Particle = FlumeParticles[MistCount + Index];
            const double Along = FMath::Clamp(-1.3 * Particle.Origin.X - Seconds * 76, -423.0, 100.0);
            const double Scale = FMath::Min(Seconds * 5, 1.0) * (Particle.Size + Seconds*18) / 100;
            const double Across = Particle.Origin.Y * (1.15 + Seconds * 0.28 + Index * 0.065);
            const FVector Position = Waterline + FVector(Along, Across, 0.45 + Index * 0.07);
            FlumeFoamTransforms[Index] = FTransform(FRotator(0, Particle.Spin * 0.14, 0),
                Position, FVector(FMath::Max(0.005, Scale) * 1.75, FMath::Max(0.005, Scale) * 0.63, 1));
        }
        const float Opacity = 0.82f * (1.0f - FMath::SmoothStep(0.84, FoamDuration, Seconds));
        FlumeFoamMaterial->SetScalarParameterValue(TEXT("Opacity"), Opacity);
        FlumeFoam->BatchUpdateInstancesTransforms(0, FlumeFoamTransforms, false, true);
    }
}
