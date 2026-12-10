#include "OutdoorParkMode.h"

#include "Camera/CameraActor.h"
#include "ProceduralMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
constexpr double SprayDuration = 1.45;
constexpr double DropDuration = 2.05;
constexpr double FoamDuration = 3.1;
constexpr int32 MistCount = 30;
constexpr int32 FoamCount = 22;
constexpr int32 DropCount = 124;
constexpr int32 SheetCount = 18;
constexpr int32 SprayCardCount = DropCount+SheetCount;
constexpr int32 WakeCount = 14;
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

    const auto MakeBatch = [&](UStaticMesh* Shape, UMaterialInterface* Material, int32 Count,
        TArray<FTransform>& Transforms)
    {
        auto* Batch = NewObject<UInstancedStaticMeshComponent>(this);
        Batch->SetupAttachment(ParkRoot);
        Batch->SetMobility(EComponentMobility::Movable);
        Batch->SetStaticMesh(Shape);
        Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Batch->SetCanEverAffectNavigation(false);
        Batch->SetCastShadow(false);
        Batch->SetVisibility(false);
        Batch->RegisterComponent();
        Batch->SetMaterial(0, Material);
        Transforms.Init(FTransform::Identity, Count);
        Batch->AddInstances(Transforms, false);
        return Batch;
    };
    FlumeMistMaterial = UMaterialInstanceDynamic::Create(Mist,this);
    FlumeFoamMaterial = UMaterialInstanceDynamic::Create(Foam,this);
    auto* WakeFinish = UMaterialInstanceDynamic::Create(Foam,this);
    WakeFinish->SetScalarParameterValue(TEXT("Opacity"),.47);
    FlumeMist = MakeBatch(Plane,FlumeMistMaterial,MistCount,FlumeMistTransforms);
    FlumeFoam = MakeBatch(Plane,FlumeFoamMaterial,FoamCount,FlumeFoamTransforms);
    FlumeWake = MakeBatch(Plane,WakeFinish,WakeCount,FlumeWakeTransforms);
    if (auto* Spray = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/ParkWaterEffects/M_FlumeSpray")))
    {
        FlumeDrops = NewObject<UProceduralMeshComponent>(this);
        FlumeDrops->SetupAttachment(ParkRoot);
        FlumeDrops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        FlumeDrops->SetCanEverAffectNavigation(false);
        FlumeDrops->SetCastShadow(false);
        FlumeDrops->TranslucencySortPriority = 1;
        FlumeDrops->SetVisibility(false);
        FlumeSprayVertices.Init(FVector::ZeroVector,SprayCardCount*4);
        FlumeSprayColors.Init(FLinearColor::Black,SprayCardCount*4);
        TArray<FVector2D> UVs;
        TArray<int32> Triangles;
        for (int32 Index = 0; Index < SprayCardCount; ++Index)
        {
            const int32 A = Index*4;
            UVs.Append({{0,0},{1,0},{1,1},{0,1}});
            Triangles.Append({A,A+1,A+2,A,A+2,A+3});
        }
        FlumeDrops->CreateMeshSection_LinearColor(0,FlumeSprayVertices,Triangles,{},UVs,FlumeSprayColors,{},false);
        FlumeDrops->SetMaterial(0,Spray);
        FlumeDrops->RegisterComponent();
    }

    FRandomStream Random(96103);
    for (int32 Index = 0; Index < MistCount+FoamCount; ++Index)
    {
        const double Side = Index%2 == 0 ? 1 : -1;
        const double Jet = Random.FRandRange(.18,1.0);
        FlumeParticles.Add({
            FVector(Random.FRandRange(-48,80),Side*Random.FRandRange(23,56),Random.FRandRange(5,19)),
            FVector(Random.FRandRange(-144,364),Side*Random.FRandRange(92,279)*(.85+.35*Jet),
                FMath::Lerp(160.,410.,Jet)),
            Random.FRandRange(36,118),Random.FRandRange(0,.32),Random.FRandRange(0,360)
        });
    }
    for (int32 Index = 0; Index < SprayCardCount; ++Index)
    {
        const double Side = Index%2 == 0 ? 1 : -1;
        const bool bSheet = Index >= DropCount;
        const double Jet = Random.FRandRange(.0,1.0);
        FlumeParticles.Add({
            FVector(Random.FRandRange(-30,95),Side*Random.FRandRange(28,60),Random.FRandRange(2,14)),
            FVector(Random.FRandRange(81,381),Side*FMath::Lerp(135.,bSheet ? 460. : 530.,Jet),
                FMath::Lerp(bSheet ? 345. : 235.,bSheet ? 575. : 690.,Jet)),
            bSheet ? Random.FRandRange(74,167) : FMath::Lerp(.63,3.3,FMath::Square(Jet)),
            Random.FRandRange(0,bSheet ? .14 : .36),Random.FRandRange(0,360)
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

    const FRotator Along = (FlumeSplash-FlumeStart).GetSafeNormal2D().Rotation();
    const FVector Waterline = FlumeSplash + Along.RotateVector(FVector(81,0,-39));
    const FVector Eye = ViewCamera->GetActorLocation()+FVector(0,0,bWasXR ? ControlEyeHeight : 0);
    if (FlumeDrops)
    {
        const bool bDrops = Seconds >= 0 && Seconds < DropDuration;
        FlumeDrops->SetVisibility(bDrops);
        if (bDrops)
        {
            for (int32 Index = 0; Index < SprayCardCount; ++Index)
            {
                const bool bSheet = Index >= DropCount;
                const FFlumeParticle& Particle = FlumeParticles[MistCount+FoamCount+Index];
                const double Time = Seconds-Particle.Start;
                const double Age = FMath::Max(0.,Time);
                FVector Offset = Particle.Origin+Particle.Velocity*Age;
                Offset.Z -= 490*Age*Age;
                const FVector Position = Waterline+Along.RotateVector(Offset);
                const FVector TowardEye = (Eye-Position).GetSafeNormal(UE_SMALL_NUMBER,FVector::UpVector);
                const FVector Velocity = Along.RotateVector(Particle.Velocity-FVector(0,0,980*Age));
                const FVector ScreenSpeed = FVector::VectorPlaneProject(Velocity,TowardEye);
                const FVector ScreenFlow = ScreenSpeed.GetSafeNormal(UE_SMALL_NUMBER,
                    FVector::CrossProduct(Along.Vector(),TowardEye).GetSafeNormal(UE_SMALL_NUMBER,FVector::RightVector));
                const FVector Across = FVector::CrossProduct(TowardEye,ScreenFlow);
                const double Size = Particle.Size;
                const double Near = FMath::SmoothStep(bSheet ? 62. : 20.,bSheet ? 169. : 68.,FVector::Distance(Eye,Position));
                const double Fade = FMath::SmoothStep(0.,bSheet ? .19 : .055,Time)
                    * FMath::SmoothStep(0.,bSheet ? 28. : 15.,Offset.Z)
                    * (1.-FMath::SmoothStep(bSheet ? .29 : 1.16,bSheet ? .82 : DropDuration,Age))*Near;
                const double Stretch = FMath::GetMappedRangeValueClamped(FVector2D(65,650),FVector2D(1.25,3.5),ScreenSpeed.Size());
                const FVector Long = ScreenFlow*Size*(bSheet ? .775 : Stretch*.5);
                const FVector Wide = Across*Size*(bSheet ? .415 : .5);
                const int32 A = Index*4;
                FlumeSprayVertices[A] = Position-Long-Wide;
                FlumeSprayVertices[A+1] = Position+Long-Wide;
                FlumeSprayVertices[A+2] = Position+Long+Wide;
                FlumeSprayVertices[A+3] = Position-Long+Wide;
                const FLinearColor Data(float(Fade),bSheet ? 1.f : 0.f,float(Particle.Spin/360.));
                for (int32 Corner = 0; Corner < 4; ++Corner)
                {
                    FlumeSprayColors[A+Corner] = Data;
                }
            }
            FlumeDrops->UpdateMeshSection_LinearColor(0,FlumeSprayVertices,{},{},FlumeSprayColors,{},false);
        }
    }
    if (bMist)
    {
        for (int32 Index = 0; Index < MistCount; ++Index)
        {
            const FFlumeParticle& Particle = FlumeParticles[Index];
            const double Time = Seconds - Particle.Start;
            const double Age = FMath::Max(0.0, Time);
            FVector Offset = Particle.Origin + Particle.Velocity * Age;
            Offset.Z -= 390 * FMath::Square(Age);
            const double Size = Time > 0 && Offset.Z > 0 ? (Particle.Size + Age * 95) / 100 : 0.001;
            const FVector Position = Waterline + Along.RotateVector(Offset);
            const FQuat Facing = FRotationMatrix::MakeFromZ(Eye - Position).ToQuat()
                * FQuat(FVector::UpVector, FMath::DegreesToRadians(Particle.Spin + Age * 37));
            FlumeMistTransforms[Index] = FTransform(Facing, Position, FVector(Size, Size * 1.3, 1));
        }
        const float Opacity = .32f * (1.f - FMath::SmoothStep(.38,SprayDuration,Seconds));
        FlumeMistMaterial->SetScalarParameterValue(TEXT("Opacity"), Opacity);
        FlumeMist->BatchUpdateInstancesTransforms(0, FlumeMistTransforms, false, true);
    }
    if (bFoam)
    {
        for (int32 Index = 0; Index < FoamCount; ++Index)
        {
            const FFlumeParticle& Particle = FlumeParticles[MistCount + Index];
            const double Downstream = FMath::Clamp(1.3 * Particle.Origin.X + Seconds * 88, -70.,384.);
            const double Scale = FMath::Min(Seconds * 5, 1.0) * (Particle.Size + Seconds*18) / 100;
            const double Across = Particle.Origin.Y * (1.15 + Seconds * 0.28 + Index * 0.065);
            const FVector Position = Waterline + Along.RotateVector(FVector(Downstream,Across,.55+Index*.07));
            FlumeFoamTransforms[Index] = FTransform(Along + FRotator(0,(Particle.Spin-180)*.14,0),
                Position, FVector(FMath::Max(0.005, Scale) * 1.75, FMath::Max(0.005, Scale) * 0.63, 1));
        }
        const float Opacity = 0.82f * (1.0f - FMath::SmoothStep(0.84, FoamDuration, Seconds));
        FlumeFoamMaterial->SetScalarParameterValue(TEXT("Opacity"), Opacity);
        FlumeFoam->BatchUpdateInstancesTransforms(0, FlumeFoamTransforms, false, true);
    }
}

void AOutdoorParkMode::PositionFlumeWake(double PhaseTime, bool bReturning)
{
    if (!FlumeWake)
    {
        return;
    }
    const double WakeStart = bReturning ? 0 : FlumeDepartureSeconds;
    const bool bOnWater = PhaseTime >= WakeStart;
    FlumeWake->SetVisibility(bOnWater);
    if (!bOnWater)
    {
        return;
    }

    const double Strength = bReturning
        ? 1.-FMath::SmoothStep(FlumeReturnSeconds*.65,FlumeReturnSeconds,PhaseTime) : 1.;
    for (int32 Index = 0; Index < WakeCount; ++Index)
    {
        const int32 Pair = Index / 2;
        const double Side = Index % 2 == 0 ? -1. : 1.;
        const double Delay = Pair == 0 ? 0. : .39 + (Pair-1)*.17;
        const double Time = PhaseTime - Delay;
        const double AlongTrack = bReturning
            ? 1.-FMath::Pow(1.-FMath::Clamp(Time/FlumeReturnSeconds,0.,1.),2.2)
            : FlumeCruiseProgress(Time);
        const FTransform Frame = bReturning
            ? SampleFlumeCourse(FlumeReturn,FlumeReturnDistances,AlongTrack)
            : SampleFlumeCourse(FlumeCruise,FlumeCruiseDistances,AlongTrack);
        const FRotator Heading = Frame.GetRotation().GetForwardVector().GetSafeNormal2D().Rotation();
        const double Width = Pair == 0 ? 54. : 46. + Pair*9.;
        FVector Position = Frame.GetLocation() + Heading.RotateVector(FVector(Pair == 0 ? 89. : 0.,Side*Width,0));
        // The lower pool has a flat waterline. The outbound canal follows the track profile.
        Position.Z = bReturning ? FlumeSplash.Z-38. : FMath::Max(FlumeSplash.Z-38.,Position.Z-22.6);
        Position.Z += Pair*.025;
        const double Scale = FMath::Max(.002,Strength*FMath::SmoothStep(WakeStart,WakeStart+(bReturning ? .20 : FlumeAccelerationSeconds),Time));
        FlumeWakeTransforms[Index] = FTransform(Heading+FRotator(0,Side*(Pair == 0 ? 23. : -15.),0),
            Position,FVector(Scale*(Pair == 0 ? .84 : 1.14),Scale*(.26+Pair*.05),1));
    }
    FlumeWake->BatchUpdateInstancesTransforms(0,FlumeWakeTransforms,false,true);
}
