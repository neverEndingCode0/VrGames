#include "ToyScene.h"

#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "ProceduralMeshComponent.h"

namespace
{
template <class T>
T* CreatePart(AActor* Owner, USceneComponent* Parent, const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator)
{
    const bool bPreview = Owner->IsEditorOnly();
    const EObjectFlags Flags = bPreview ? RF_Transient | RF_DuplicateTransient : RF_NoFlags;
    T* Part = NewObject<T>(Owner, NAME_None, Flags);
    Part->bIsEditorOnly = bPreview;
    Part->SetupAttachment(Parent);
    Part->SetRelativeLocationAndRotation(Location, Rotation);
    return Part;
}
}

UMaterialInterface* UChildlikeToyScene::Surface(FColor Tint, float Roughness, float Metallic, bool Wood)
{
    return Finish(Wood ? WoodGrain.Get() : Paint.Get(), Tint, Roughness, Metallic);
}

UMaterialInstanceDynamic* UChildlikeToyScene::Finish(UMaterialInterface* Base, FColor Tint, float Roughness, float Metallic)
{
    UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, this);
    Material->SetVectorParameterValue(TEXT("Tint"), FLinearColor(Tint));
    Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(Tint));
    Material->SetScalarParameterValue(TEXT("Roughness"), Roughness);
    Material->SetScalarParameterValue(TEXT("Metallic"), Metallic);
    return Material;
}

USceneComponent* UChildlikeToyScene::Pivot(FVector Location, USceneComponent* Parent)
{
    USceneComponent* Part = CreatePart<USceneComponent>(GetOwner(), Parent, Location);
    Part->RegisterComponent();
    return Part;
}

UBoxComponent* UChildlikeToyScene::CollisionBox(FVector Location, FVector Extent, bool bStatic)
{
    UBoxComponent* Body = CreatePart<UBoxComponent>(GetOwner(), SceneRoot, Location);
    Body->InitBoxExtent(Extent);
    Body->SetHiddenInGame(true);
    Body->SetMobility(bStatic ? EComponentMobility::Static : EComponentMobility::Movable);
    Body->SetCollisionProfileName(bStatic ? TEXT("BlockAll") : TEXT("PhysicsActor"));
    Body->BodyInstance.bUseCCD = !bStatic;
    Body->RegisterComponent();
    return Body;
}

void UChildlikeToyScene::SetContactMaterial(UPrimitiveComponent* Body, float Friction, float Restitution)
{
    UPhysicalMaterial* Contact = NewObject<UPhysicalMaterial>(this);
    Contact->Friction = Friction;
    Contact->StaticFriction = Friction;
    Contact->Restitution = Restitution;
    Body->SetPhysMaterialOverride(Contact);
}

UStaticMeshComponent* UChildlikeToyScene::Shape(UStaticMesh* Mesh, USceneComponent* Parent, FVector Location,
    FVector Size, UMaterialInterface* Material, FRotator Rotation)
{
    UStaticMeshComponent* Part = CreatePart<UStaticMeshComponent>(GetOwner(), Parent, Location, Rotation);
    Part->SetStaticMesh(Mesh);
    Part->SetMaterial(0, Material);
    Part->SetRelativeScale3D(Size / 100.0);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->RegisterComponent();
    return Part;
}

UStaticMeshComponent* UChildlikeToyScene::Box(USceneComponent* Parent, FVector Location, FVector Size,
    UMaterialInterface* Material, bool Solid)
{
    UStaticMeshComponent* Part = Shape(CubeMesh, Parent, Location, Size, Material);
    if (Solid)
    {
        Part->SetCollisionProfileName(TEXT("BlockAll"));
    }
    return Part;
}

UStaticMeshComponent* UChildlikeToyScene::Cylinder(USceneComponent* Parent, FVector Location, float Radius,
    float Height, UMaterialInterface* Material, FRotator Rotation)
{
    return Shape(CylinderMesh, Parent, Location, FVector(2 * Radius, 2 * Radius, Height), Material, Rotation);
}

UProceduralMeshComponent* UChildlikeToyScene::Lathe(USceneComponent* Parent, FVector Location,
    TConstArrayView<FVector2D> Profile, UMaterialInterface* Material, bool Simulated)
{
    constexpr int32 Segments = 48;
    constexpr int32 Stride = Segments + 1;
    TArray<FVector> Vertices, Normals;
    TArray<FVector2D> UVs;
    TArray<int32> Triangles;
    TArray<FProcMeshTangent> Tangents;
    for (int32 Ring = 0; Ring < Profile.Num(); ++Ring)
    {
        const FVector2D Point = Profile[Ring];
        const FVector2D Slope = (Profile[FMath::Min(Ring + 1, Profile.Num() - 1)]
            - Profile[FMath::Max(Ring - 1, 0)]).GetSafeNormal();
        for (int32 Slice = 0; Slice <= Segments; ++Slice)
        {
            const double U = double(Slice) / Segments;
            const double Angle = UE_DOUBLE_TWO_PI * U;
            double Sin, Cos;
            FMath::SinCos(&Sin, &Cos, Angle);
            Vertices.Emplace(Point.X * Cos, Point.X * Sin, Point.Y);
            Normals.Emplace(Slope.Y * Cos, Slope.Y * Sin, -Slope.X);
            Tangents.Emplace(FVector(-Sin, Cos, 0.0), false);
            UVs.Emplace(U, double(Ring) / (Profile.Num() - 1));
            if (Ring + 1 < Profile.Num() && Slice < Segments)
            {
                const int32 I = Ring * Stride + Slice;
                Triangles.Append({ I, I + Stride, I + 1, I + 1, I + Stride, I + Stride + 1 });
            }
        }
    }

    UProceduralMeshComponent* Part = CreatePart<UProceduralMeshComponent>(GetOwner(), Parent, Location);
    Part->bUseComplexAsSimpleCollision = false;
    Part->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, {}, Tangents, false);
    Part->SetMaterial(0, Material);
    const bool bWithPhysics = Simulated && !GetOwner()->IsEditorOnly();
    Part->SetCollisionProfileName(bWithPhysics ? TEXT("PhysicsActor") : TEXT("NoCollision"));
    if (bWithPhysics)
    {
        TArray<FVector> Hull;
        for (int32 Ring = 0; Ring < Profile.Num(); ++Ring)
        {
            for (int32 Slice = 0; Slice < Segments; Slice += 4)
            {
                Hull.Add(Vertices[Ring * Stride + Slice]);
            }
        }
        Part->AddCollisionConvexMesh(Hull);
    }
    Part->RegisterComponent();
    return Part;
}

void UChildlikeToyScene::BuildLighting(bool bPicoLighting)
{
    UDirectionalLightComponent* Key = CreatePart<UDirectionalLightComponent>(GetOwner(), SceneRoot,
        FVector::ZeroVector, FRotator(-51, 33, 0));
    Key->SetIntensity(bPicoLighting ? 1.6f : 2.15f);
    Key->SetCastShadows(true);
    Key->SetLightColor(FLinearColor(FColor(255, 245, 232)));
    Key->RegisterComponent();

    USkyLightComponent* Fill = CreatePart<USkyLightComponent>(GetOwner(), SceneRoot, FVector::ZeroVector);
    Fill->SourceType = SLS_SpecifiedCubemap;
    Fill->SetCubemap(SkyCubemap);
    Fill->SetIntensity(0.68f);
    Fill->SetCastShadows(false);
    Fill->RegisterComponent();
}

void UChildlikeToyScene::BuildTable()
{
    UMaterialInterface* Walnut = Finish(WorkshopWood, FColor(242, 230, 217), 0.82f);
    BuildTabletop(Walnut);

    Box(SceneRoot, {TableX, 0, TableHeight - 5.4}, {TableDepth - 15, TableWidth - 14, 4.0}, Walnut);
    for (double Side : {-1.0, 1.0})
    {
        const double X = TableX + Side * (TableDepth * 0.5 - 7.4);
        const double Length = TableHeight - 3.0;
        for (double Edge : {-1.0, 1.0})
        {
            const double Y = Edge * (TableWidth * 0.5 - 7.0);
            Cylinder(SceneRoot, {X, Y, Length * 0.5}, 2.35f, Length, Walnut);
        }
    }
}

void UChildlikeToyScene::BuildTabletop(UMaterialInterface* Wood)
{
    constexpr double Thickness = 3.1;
    constexpr double CornerRadius = 3.8;
    constexpr double Bevel = 0.7;
    constexpr int32 CornerSteps = 6;
    constexpr int32 LoopSize = 4 * (CornerSteps + 1);
    const double Inset[] = {Bevel, 0.0, 0.0, Bevel};
    const double Height[] = {-Thickness, -Thickness + Bevel, -Bevel, 0.0};
    const double NormalZ[] = {-0.72, -0.12, 0.12, 0.72};
    TArray<FVector> Vertices, Normals, Hull;
    TArray<FVector2D> UVs;
    TArray<int32> Triangles;

    auto AddVertex = [&Vertices, &Normals, &UVs](FVector Point, FVector Normal)
    {
        Vertices.Add(Point);
        Normals.Add(Normal.GetSafeNormal());
        UVs.Emplace(Point.Y / 150.0 + 0.5, Point.X / 150.0 + 0.5);
    };

    for (int32 Ring = 0; Ring < UE_ARRAY_COUNT(Height); ++Ring)
    {
        for (int32 Corner = 0; Corner < 4; ++Corner)
        {
            const FVector2D Center(
                (Corner == 0 || Corner == 3 ? 1 : -1) * (TableDepth * 0.5 - CornerRadius),
                (Corner < 2 ? 1 : -1) * (TableWidth * 0.5 - CornerRadius));
            for (int32 Step = 0; Step <= CornerSteps; ++Step)
            {
                const double Angle = UE_HALF_PI * (Corner + double(Step) / CornerSteps);
                const FVector2D Normal(FMath::Cos(Angle), FMath::Sin(Angle));
                const FVector2D Point = Center + Normal * (CornerRadius - Inset[Ring]);
                AddVertex(FVector(Point.X, Point.Y, Height[Ring]), FVector(Normal.X, Normal.Y, NormalZ[Ring]));
            }
        }
        if (Ring > 0)
        {
            const int32 Previous = (Ring - 1) * LoopSize;
            for (int32 I = 0; I < LoopSize; ++I)
            {
                const int32 Near = Previous + I;
                const int32 Next = Previous + (I + 1) % LoopSize;
                Triangles.Append({Near, Near + LoopSize, Next, Next, Near + LoopSize, Next + LoopSize});
            }
        }
    }

    for (bool bTop : {false, true})
    {
        const int32 Ring = bTop ? (UE_ARRAY_COUNT(Height) - 1) * LoopSize : 0;
        const FVector Normal = bTop ? FVector::UpVector : FVector::DownVector;
        const int32 Center = Vertices.Num();
        AddVertex(FVector(0, 0, Vertices[Ring].Z), Normal);
        for (int32 I = 0; I < LoopSize; ++I)
        {
            const FVector Point = Vertices[Ring + I];
            AddVertex(Point, Normal);
            if (I % 2 == 0)
            {
                Hull.Add(Point);
            }
            const int32 Edge = Center + 1 + I;
            const int32 Next = Center + 1 + (I + 1) % LoopSize;
            Triangles.Append({Center, bTop ? Next : Edge, bTop ? Edge : Next});
        }
    }

    UProceduralMeshComponent* Tabletop = CreatePart<UProceduralMeshComponent>(GetOwner(), SceneRoot, {TableX, 0, TableHeight});
    Tabletop->bUseComplexAsSimpleCollision = false;
    Tabletop->SetMaterial(0, Wood);
    TArray<FProcMeshTangent> Tangents;
    Tangents.Reserve(Normals.Num());
    for (const FVector& Normal : Normals)
    {
        const FVector Tangent = FVector::VectorPlaneProject(FVector::RightVector, Normal).GetSafeNormal();
        Tangents.Emplace(Tangent.IsNearlyZero() ? FVector::ForwardVector : Tangent, true);
    }
    Tabletop->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, {}, Tangents, false);
    Tabletop->SetCollisionProfileName(TEXT("BlockAll"));
    Tabletop->AddCollisionConvexMesh(Hull);
    Tabletop->RegisterComponent();
    SetContactMaterial(Tabletop, 0.42f, 0.10f);
}

FVector UChildlikeToyScene::TabletopPlacement(int32 Index)
{
    static const FVector Offsets[] = {{-9, -31, 4.25}, {6, -17, 0}, {-6, 11, 3.1}, {8, 32, 3.67}};
    return FVector(TableX, 0, TableHeight) + Offsets[Index];
}

void UChildlikeToyScene::BuildYoYo()
{
    UMaterialInterface* Cherry = Surface(FColor(197, 50, 38), 0.27f, 0.14f);
    UMaterialInterface* Steel = Surface(FColor(186, 203, 208), 0.23f, 0.82f);
    UMaterialInterface* Pearl = Surface(FColor(246, 217, 157), 0.54f);
    UMaterialInterface* Thread = Surface(FColor(238, 221, 180), 0.75f);
    YoYoPosition = TabletopPlacement(0);
    YoYo = Pivot(YoYoPosition, SceneRoot);
    YoYo->SetRelativeScale3D(FVector(0.85));

    const FVector2D Half[] = {{0,-1.34},{1.35,-1.34},{2.64,-1.20},{3.58,-0.32},{4.55,0.47},
        {5.05,1.01},{5.06,1.46},{4.80,1.90},{4.20,2.14},{3.82,2.14},{3.55,1.86},{2.42,1.80},{0,1.80}};
    for (double Side : {-1.0, 1.0})
    {
        USceneComponent* Shell = Pivot({0, Side * 2.55, 0}, YoYo);
        Shell->SetRelativeRotation(FRotator(0, 0, Side * 90));
        Lathe(Shell, FVector::ZeroVector, Half, Cherry);
        Cylinder(Shell, {0, 0, 2.12}, 2.43, 0.38, Steel);
        Cylinder(Shell, {0, 0, 2.33}, 1.30, 0.24, Pearl);
        Cylinder(Shell, {0, 3.23, 1.94}, 0.38, 0.26, Pearl);
    }
    Cylinder(YoYo, FVector::ZeroVector, 0.72, 5.8, Steel, FRotator(0, 0, 90));
    const FVector2D Loop[] = {{0.83, 0}, {0.85, -0.06}, {0.92, -0.09}, {0.99, -0.06}, {1.02, 0},
        {0.99, 0.06}, {0.92, 0.09}, {0.85, 0.06}, {0.83, 0}};
    YoYoLoop = Lathe(SceneRoot, YoYoPosition, Loop, Thread);
    YoYoLoop->SetHiddenInGame(true);
    YoYoLoop->SetCastShadow(false);
    for (TObjectPtr<UStaticMeshComponent>& Segment : Cord)
    {
        Segment = Cylinder(SceneRoot, YoYoPosition, 0.065f, 1, Thread);
        Segment->SetHiddenInGame(true);
        Segment->SetCastShadow(false);
    }
}

void UChildlikeToyScene::BuildTop()
{
    UMaterialInterface* Grape = Surface(FColor(72, 108, 172), 0.31f, 0.21f);
    UMaterialInterface* Gold = Surface(FColor(234, 170, 62), 0.28f, 0.60f);
    const FVector2D Profile[] = {{0,0},{0.16,0.02},{0.31,0.16},{0.55,0.67},{1.6,1.34},
        {3.45,2.10},{5.25,3.40},{6.05,4.38},{6.14,5.16},{5.72,5.74},{4.63,6.39},{2.75,6.85},
        {1.16,7.04},{0.91,7.31},{0.88,10.20},{1.10,10.36},{1.17,10.81},{0.86,11.10},{0,11.10}};
    const FVector Position = TabletopPlacement(1);
    TopRest = FTransform(FRotator(-87, -94, 0), Position + FVector(0, 0, 5.9));
    Top = Lathe(SceneRoot, Position, Profile, Grape, true);
    Cylinder(Top, {0, 0, 5.03}, 6.16, 0.14, Gold);
    Cylinder(Top, {0, 0, 7.04}, 1.95, 0.22, Gold);
    Cylinder(Top, {0, 0, 10.8}, 1.19, 0.40, Gold);
    Cylinder(Top, {0, 0, 0.3}, 0.39, 0.38, Gold);
    Top->SetRelativeTransform(TopRest);
    Top->SetMassOverrideInKg(NAME_None, 0.086f);
    Top->SetLinearDamping(0.04f);
    Top->SetAngularDamping(0.21f);
    SetContactMaterial(Top, 0.26f, 0.15f);
    Top->BodyInstance.bUseCCD = true;
}

void UChildlikeToyScene::BuildCar()
{
    UMaterialInterface* Cream = Surface(FColor(244, 224, 183), 0.69f);
    UMaterialInterface* Paintwork = Surface(FColor(234, 116, 39), 0.29f, 0.21f);
    UMaterialInterface* Bumper = Surface(FColor(38, 41, 43), 0.64f);
    UMaterialInterface* Rubber = Surface(FColor(30, 30, 32), 0.89f);
    UMaterialInterface* Hubs = Surface(FColor(173, 184, 188), 0.44f, 0.58f);
    UMaterialInterface* Glass = Surface(FColor(53, 91, 112), 0.21f, 0.35f);
    UMaterialInterface* Tail = Surface(FColor(188, 38, 27), 0.22f);
    CarStart = TabletopPlacement(2);
    CarBody = CollisionBox(CarStart, {9.55, 5.1, 2.1});
    CarBody->SetMassOverrideInKg(NAME_None, 0.19f);
    CarBody->SetLinearDamping(0.10f);
    CarBody->SetAngularDamping(0.10f);
    SetContactMaterial(CarBody, 0.31f, 0.15f);
    CarRoof = CreatePart<UBoxComponent>(GetOwner(), CarBody, FVector(-1.0, 0, 3.48));
    CarRoof->InitBoxExtent({4.8, 4.25, 1.50});
    CarRoof->SetCollisionProfileName(TEXT("PhysicsActor"));
    CarRoof->SetCollisionResponseToAllChannels(ECR_Ignore);
    CarRoof->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
    CarRoof->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    CarRoof->RegisterComponent();

    USceneComponent* Chassis = CarBody;
    Box(Chassis, FVector::ZeroVector, {19, 10.4, 4.2}, Paintwork);
    Box(Chassis, {-1.0, 0, 3.1}, {9.6, 8.5, 2.4}, Glass);
    Box(Chassis, {-1.4, 0, 4.5}, {7.2, 8.25, 0.95}, Paintwork);
    Box(Chassis, {4.65, 0, 2.3}, {7.2, 3.0, 0.38}, Cream);
    Box(Chassis, {-8.1, 0, 3.9}, {2.6, 12.0, 0.6}, Bumper);
    Box(Chassis, {9.5, 0, -0.8}, {1.25, 11.4, 1.95}, Bumper);
    Box(Chassis, {-9.5, 0, -0.65}, {1.0, 11.2, 1.4}, Bumper);
    const FVector2D Tire[] = {{0,-1.07},{2.24,-1.07},{2.52,-0.73},{2.52,0.73},{2.24,1.07},{0,1.07}};
    int32 Index = 0;
    for (double Side : {-1.0, 1.0})
    {
        Box(Chassis, {9.56, Side * 3.53, 0.88}, {0.28, 2.6, 1.45}, Cream);
        Box(Chassis, {-9.56, Side * 3.45, 0.85}, {0.26, 2.5, 1.2}, Tail);
        Box(Chassis, {-0.8, Side * 5.23, -0.23}, {7.0, 0.48, 0.65}, Cream);
        for (double Offset : {6.2, -6.2})
        {
            const FVector Position(Offset, Side * 5.55, -0.58);
            UProceduralMeshComponent* Wheel = Lathe(Chassis, Position, Tire, Rubber, true);
            Wheel->SetRelativeRotation(FRotator(0, 0, 90));
            Wheel->SetMassOverrideInKg(NAME_None, 0.017f);
            Wheel->SetAngularDamping(0.35f);
            Wheel->BodyInstance.bUseCCD = true;
            SetContactMaterial(Wheel, 0.79f, 0.17f);
            Cylinder(Wheel, {0, 0, Side * 1.09}, 1.52f, 0.23f, Hubs);
            Box(Wheel, {0, 0, Side * 1.24}, {2.7, 0.28, 0.14}, Bumper);
            Box(Wheel, {0, 0, Side * 1.24}, {0.28, 2.7, 0.14}, Bumper);

            UPhysicsConstraintComponent* Axle = CreatePart<UPhysicsConstraintComponent>(GetOwner(), Chassis,
                Position, FRotator(0, 90, 0));
            Axle->SetLinearXLimit(LCM_Locked, 0);
            Axle->SetLinearYLimit(LCM_Locked, 0);
            Axle->SetLinearZLimit(LCM_Locked, 0);
            Axle->SetAngularSwing1Limit(ACM_Locked, 0);
            Axle->SetAngularSwing2Limit(ACM_Locked, 0);
            Axle->SetAngularTwistLimit(ACM_Free, 0);
            Axle->SetDisableCollision(true);
            Axle->RegisterComponent();
            Wheels[Index] = Wheel;
            Axles[Index] = Axle;
            WheelMounts[Index++] = Wheel->GetRelativeTransform();
        }
    }
}

FVector UChildlikeToyScene::GetCarGateLocation(int32 Index)
{
    return FVector(CarLaneX, Index == 0 ? -6.0 : 15.0, TableHeight + 0.08);
}

double UChildlikeToyScene::GetCarGateHalfWidth(int32 Index)
{
    return Index == 0 ? 8.0 : 6.0;
}

void UChildlikeToyScene::BuildCarGates()
{
    UpcomingGateMaterial = Surface(FColor(246, 198, 106), 0.86f);
    PassedGateMaterial = Surface(FColor(95, 213, 165), 0.86f);
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(CarGateStripes); ++Index)
    {
        CarGateStripes[Index] = Box(SceneRoot, GetCarGateLocation(Index),
            FVector(2.0 * GetCarGateHalfWidth(Index), 1.15, 0.14), UpcomingGateMaterial);
        CarGateStripes[Index]->SetCastShadow(false);
    }
    ShowCarGates(INDEX_NONE);
}

void UChildlikeToyScene::ShowCarGates(int32 Passed)
{
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(CarGateStripes); ++Index)
    {
        CarGateStripes[Index]->SetHiddenInGame(Passed == INDEX_NONE);
        CarGateStripes[Index]->SetMaterial(0, Index < Passed ? PassedGateMaterial : UpcomingGateMaterial);
    }
}

void UChildlikeToyScene::BuildCube()
{
    UMaterialInterface* Body = Surface(FColor(38, 39, 42), 0.66f);
    CubeBody = CollisionBox(TabletopPlacement(3), FVector(3.67));
    CubeBody->SetRelativeRotation(FRotator(0, 27, 0));
    CubeBody->SetMassOverrideInKg(NAME_None, 0.105f);
    CubeBody->SetAngularDamping(0.33f);
    SetContactMaterial(CubeBody, 0.46f, 0.15f);
    CubeFrame = Pivot(FVector::ZeroVector, CubeBody);
    CubeFrame->SetRelativeScale3D(FVector(0.53));
    CubeHome = CubeBody->GetComponentTransform();
    const FColor Colors[] = {FColor(239, 242, 233), FColor(239, 197, 34), FColor(35, 153, 103),
        FColor(31, 97, 192), FColor(244, 113, 37), FColor(196, 44, 47)};
    UMaterialInterface* Faces[6];
    for (int32 I = 0; I < 6; ++I)
    {
        Faces[I] = Surface(Colors[I], 0.38f);
    }

    for (int32 X = -1; X <= 1; ++X)
    {
        for (int32 Y = -1; Y <= 1; ++Y)
        {
            for (int32 Z = -1; Z <= 1; ++Z)
            {
                const FIntVector Cell(X, Y, Z);
                if (Cell == FIntVector::ZeroValue)
                {
                    continue;
                }
                USceneComponent* Cubie = Pivot(FVector(Cell) * 4.65, CubeFrame);
                Cubies.Add({Cubie, Cell, Cell, FQuat::Identity});
                Box(Cubie, FVector::ZeroVector, FVector(4.54), Body);
                for (int32 Face = 0; Face < 6; ++Face)
                {
                    const int32 Axis = Face / 2;
                    const int32 Side = Face % 2 ? -1 : 1;
                    if (Cell[Axis] == Side)
                    {
                        FVector Offset(0), Size(4.13);
                        Offset[Axis] = 2.29 * Side;
                        Size[Axis] = 0.18;
                        Box(Cubie, Offset, Size, Faces[Face]);
                    }
                }
            }
        }
    }
}
