#include "ToyScene.h"
#include "SceneryProp.h"

#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Font.h"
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
    Key->SetIntensity(bPicoLighting ? 1.55f : 1.85f);
    Key->SetCastShadows(true);
    Key->SetLightColor(FLinearColor(FColor(255, 245, 232)));
    Key->RegisterComponent();

    USkyLightComponent* Fill = CreatePart<USkyLightComponent>(GetOwner(), SceneRoot, FVector::ZeroVector);
    Fill->SourceType = SLS_SpecifiedCubemap;
    Fill->SetCubemap(SkyCubemap);
    Fill->SetIntensity(0.94f);
    Fill->SetCastShadows(false);
    Fill->RegisterComponent();
}

void UChildlikeToyScene::BuildTable()
{
    auto* Oak = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/WorkshopOak.WorkshopOak"));
    UMaterialInterface* TableWood = Finish(Oak ? Oak : WorkshopWood.Get(), FColor(205, 177, 150), 0.78f);
    BuildTabletop(TableWood);

    Box(SceneRoot, {TableX, 0, TableHeight - 5.4}, {TableDepth - 15, TableWidth - 14, 4.0}, TableWood);
    for (double Side : {-1.0, 1.0})
    {
        const double X = TableX + Side * (TableDepth * 0.5 - 7.4);
        const double Length = TableHeight - 3.0;
        for (double Edge : {-1.0, 1.0})
        {
            const double Y = Edge * (TableWidth * 0.5 - 7.0);
            Cylinder(SceneRoot, {X, Y, Length * 0.5}, 2.35f, Length, TableWood);
        }
    }
}

void UChildlikeToyScene::BuildWorkshopBackdrop()
{
    WorkshopBackdrop = Pivot(FVector::ZeroVector, SceneRoot);
    UMaterialInterface* Oak = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/WorkshopOak.WorkshopOak"));
    UMaterialInterface* Plaster = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/WorkshopPlaster.WorkshopPlaster"));
    UMaterialInterface* Linen = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkLinen.ParkLinen"));
    auto* Floor = Finish(Oak ? Oak : WoodGrain.Get(), FColor(206, 169, 132), 0.83f);
    Floor->SetScalarParameterValue(TEXT("Tiling"), 5);
    UMaterialInterface* Walls = Finish(Plaster ? Plaster : Paint.Get(), FColor(240, 219, 184), 0.94f);
    UMaterialInterface* Birch = Finish(Oak ? Oak : WoodGrain.Get(), FColor(217, 159, 97), 0.76f);
    UMaterialInterface* Gold = Surface(FColor(233, 173, 73), 0.85f);
    auto* Jade = Finish(Linen ? Linen : Paint.Get(), FColor(123, 153, 133), 0.89f);
    auto* Cushion = Finish(Linen ? Linen : Paint.Get(), FColor(234, 202, 155), 0.9f);
    auto* Rug = Finish(Linen ? Linen : Paint.Get(), FColor(183, 111, 87), 0.95f);
    Rug->SetScalarParameterValue(TEXT("Tiling"), 5);
    UMaterialInterface* Blue = Surface(FColor(102, 133, 156), 0.88f);
    UMaterialInterface* Red = Surface(FColor(179, 82, 61), 0.89f);
    UMaterialInterface* Cream = Surface(FColor(246, 223, 184), 0.88f);
    UMaterialInterface* Asphalt = Surface(FColor(68, 76, 82), 0.92f);
    auto Plate = [&](FVector Position, FVector Size, UMaterialInterface* Material, FRotator Rotation = FRotator::ZeroRotator)
    {
        return Shape(CubeMesh, WorkshopBackdrop, Position, Size, Material, Rotation);
    };
    auto* Rounded = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/RealScenery/ParkFittings/RoundedFitting/StaticMeshes/RoundedFitting.RoundedFitting"));
    const auto Fitting = [&](FVector Position, FVector Size, UMaterialInterface* Material)
    {
        return Shape(Rounded ? Rounded : CubeMesh.Get(),WorkshopBackdrop,Position,Size,Material);
    };
    auto* CabinetOak = Finish(Oak ? Oak : WorkshopWood.Get(),FColor(194,155,112),.63f);
    auto* DoorOak = Finish(Oak ? Oak : WorkshopWood.Get(),FColor(215,175,130),.66f);
    auto* Hardware = Surface(FColor(111,94,77),.42f,.65f);
    auto* Recess = Surface(FColor(66,51,43),.91f);
    const FRotator AlongX(90,0,0);
    Plate({82, 0, -2}, {650, 460, 3.5}, Floor);
    Plate({401, 0, 138}, {12, 460, 276}, Walls);
    Plate({-237, 0, 138}, {12, 460, 276}, Walls);
    Plate({82, 0, 278}, {650, 460, 6}, Walls)->SetCastShadow(false);
    for (double Side : {-1.0, 1.0})
    {
        Plate({82, Side * 224, 138}, {638, 12, 276}, Walls)->SetCastShadow(false);
        Plate({82, Side * 216, 8}, {632, 4, 16}, Birch);
        Plate({270, Side * 145, 134}, {21, 150, 268}, Walls);
        Plate({269, Side * 76, 82}, {25, 15, 164}, Birch);
        Plate({147, Side * 217, 169}, {128, 6, 113}, Birch);
        auto* Window = LoadObject<UMaterialInterface>(nullptr, Side < 0
            ? TEXT("/Game/RealScenery/CourtyardViews/M_Courtyard") : TEXT("/Game/RealScenery/CourtyardViews/M_Pergola"));
        Plate({147,Side*213.7,169},{118,1.6,103},Window ? Window : Blue);
        // A rod and end caps hold the gathered fabric clear of the glass.
        Cylinder(WorkshopBackdrop,{147,Side*198.4,230.8},1.12f,145.0f,Hardware,AlongX);
        for (double Edge : {-1.0,1.0})
        {
            Cylinder(WorkshopBackdrop,{147+Edge*73.0,Side*198.4,230.8},1.75f,2.4f,Hardware,AlongX);
        }
        // The room-facing surface uses a consistent triangle winding and cloth tangent basis.
        for (double Edge : {-1.0, 1.0})
        {
            TArray<FVector> Points, Normals;
            TArray<FVector2D> UV;
            TArray<FProcMeshTangent> Tangents;
            TArray<int32> Faces;
            for (int32 Row = 0; Row <= 5; ++Row)
            {
                const double V = Row / 5.0;
                for (int32 Col = 0; Col <= 32; ++Col)
                {
                    const double U = Col / 32.0;
                    const double Wave = U * UE_DOUBLE_TWO_PI * 4;
                    Points.Emplace(147 + Edge * (70 - U * (22 + 8 * V)), Side * (200 + (2.4 + V) * FMath::Cos(Wave)),
                        230 - V * (145 + 1.6 * FMath::Cos(Wave)));
                    const double WaveRate = UE_DOUBLE_TWO_PI*4;
                    const FVector Warp(-Edge*(22+8*V),-Side*(2.4+V)*WaveRate*FMath::Sin(Wave),
                        V*1.6*WaveRate*FMath::Sin(Wave));
                    const FVector Weft(-Edge*U*8,Side*FMath::Cos(Wave),-145-1.6*FMath::Cos(Wave));
                    const bool bFlip = Edge*Side < 0.0;
                    const FVector Normal = FVector::CrossProduct(Warp,Weft).GetSafeNormal();
                    Normals.Add(bFlip ? -Normal : Normal);
                    Tangents.Emplace(Warp.GetSafeNormal(),!bFlip);
                    UV.Emplace(U*.35,V*2);
                    if (Col && Row)
                    {
                        const int32 I = Row*33+Col;
                        if (bFlip)
                        {
                            Faces.Append({I-34,I-33,I,I-34,I,I-1});
                        }
                        else
                        {
                            Faces.Append({I-34,I-1,I,I-34,I,I-33});
                        }
                    }
                }
            }
            auto* Curtain = CreatePart<UProceduralMeshComponent>(GetOwner(), WorkshopBackdrop, FVector::ZeroVector);
            Curtain->CreateMeshSection_LinearColor(0,Points,Faces,Normals,UV,{},Tangents,false);
            Curtain->SetMaterial(0, Cushion);
            Curtain->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Curtain->RegisterComponent();
        }
        Plate({147, Side * 212, 169}, {3.4, 2.4, 104}, Birch);
        Plate({147, Side * 212, 163}, {118, 2.4, 3.4}, Birch);
        Plate({147, Side * 211, 112}, {136, 12, 5.0}, Birch);
    }
    Plate({269, 0, 257}, {24, 153, 34}, Walls);
    constexpr int32 ArchSteps = 36;
    TArray<FVector> ArchVertices;
    TArray<int32> ArchTriangles;
    TArray<FVector> ArchNormals;
    TArray<FVector2D> ArchUVs;
    const auto ArchPoint = [](double Angle, double Radius, double X)
    {
        return FVector(X, Radius * FMath::Cos(Angle), 164 + Radius * FMath::Sin(Angle));
    };
    const auto ArchFace = [&](FVector A, FVector B, FVector C, FVector D, FVector Normal, double U, double NextU)
    {
        const int32 Base = ArchVertices.Num();
        ArchVertices.Append({A, B, C, D});
        ArchNormals.Append({Normal, Normal, Normal, Normal});
        ArchUVs.Append({FVector2D(U, 0), FVector2D(U, 1), FVector2D(NextU, 1), FVector2D(NextU, 0)});
        const bool bReverse = (((B - A) ^ (C - A)) | Normal) > 0.0;
        if (bReverse)
        {
            ArchTriangles.Append({Base, Base + 2, Base + 1, Base, Base + 3, Base + 2});
        }
        else
        {
            ArchTriangles.Append({Base, Base + 1, Base + 2, Base, Base + 2, Base + 3});
        }
    };
    for (int32 Step = 0; Step < ArchSteps; ++Step)
    {
        const double U = double(Step) / ArchSteps;
        const double V = double(Step + 1) / ArchSteps;
        const double A = U * UE_DOUBLE_PI;
        const double B = V * UE_DOUBLE_PI;
        const double Mid = (A + B) * 0.5;
        const FVector Out(0, FMath::Cos(Mid), FMath::Sin(Mid));
        ArchFace(ArchPoint(A, 69, 256), ArchPoint(A, 83, 256),
            ArchPoint(B, 83, 256), ArchPoint(B, 69, 256), -FVector::ForwardVector, U, V);
        ArchFace(ArchPoint(A, 69, 256), ArchPoint(A, 69, 282),
            ArchPoint(B, 69, 282), ArchPoint(B, 69, 256), -Out, U, V);
        ArchFace(ArchPoint(A, 83, 256), ArchPoint(A, 83, 282),
            ArchPoint(B, 83, 282), ArchPoint(B, 83, 256), Out, U, V);
    }
    auto* Arch = CreatePart<UProceduralMeshComponent>(GetOwner(), WorkshopBackdrop, FVector::ZeroVector);
    Arch->CreateMeshSection_LinearColor(0, ArchVertices, ArchTriangles, ArchNormals, ArchUVs, {}, {}, false);
    Arch->SetMaterial(0, Birch);
    Arch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Arch->RegisterComponent();

    // Flat display pieces do not enter the toy physics or interactable target list.
    UMaterialInterface* MutedColors[] = {Red, Cream, Jade, Gold, Blue};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(MutedColors); ++Index)
    {
        const double Side = Index - 2.0;
        Plate({252, Side * 21, 226 + FMath::Abs(Side) * 3.4}, {2.6, 13, 19}, MutedColors[Index], FRotator(0, 0, Side * -12));
    }
    // A framed landscape hangs above the reading nook, opposite a pair of floating shelves.
    Plate({256, -147, 151}, {4, 92, 58}, Birch);
    Plate({253.6, -147, 151}, {1, 83, 49}, Cream);
    Plate({252.8, -147, 152}, {0.8, 73, 37}, Blue);
    Cylinder(WorkshopBackdrop, {252.2, -166, 159}, 5.5f, 0.8f, Gold, FRotator(90, 0, 0));
    Plate({252, -147, 142}, {1, 73, 10}, Jade);
    for (int32 Shelf = 0; Shelf < 2; ++Shelf)
    {
        const double Z = 117 + 42 * Shelf;
        Fitting({245,146,Z},{26,89,3.8},CabinetOak);
        for (double BracketY : {113.0,177.0})
        {
            Plate({254,BracketY,Z-6.2},{4.2,3.6,10},Hardware);
        }
        for (int32 Book = 0; Book < 5; ++Book)
        {
            const double Height = 15+((Book+Shelf)%3)*3;
            const double Thickness = 3.5+(Book%3)*.55;
            const FVector Spine(245,118+Book*5.2,Z+1.9+Height*.5);
            auto* Cover = MutedColors[(Book+Shelf)%UE_ARRAY_COUNT(MutedColors)];
            Fitting(Spine,{12.8,Thickness,Height},Cover);
            Plate(Spine+FVector(2.4,0,.3),{9.1,Thickness-.58,Height-1.1},Cream);
            Plate(Spine+FVector(-6.43,0,Height*.24),{.08,Thickness*.74,.34},Gold);
        }
        PlaceSceneryProp(WorkshopBackdrop,TEXT("/Game/RealScenery/Houseplant/potted_plant_02/StaticMeshes/potted_plant_02_pot"),
            {242,170,Z+1.9},Shelf == 0 ? 37 : -29,Shelf == 0 ? .17f : .14f);
        PlaceSceneryProp(WorkshopBackdrop,TEXT("/Game/RealScenery/Houseplant/potted_plant_02/StaticMeshes/potted_plant_02_leaves"),
            {242,170,Z+1.9},Shelf == 0 ? 37 : -29,Shelf == 0 ? .17f : .14f);
    }
    // Reading nook along the living-room window. Keep the central play area clear.
    PlaceSceneryProp(WorkshopBackdrop, TEXT("/Game/RealScenery/Sofa/sofa_03/StaticMeshes/sofa_03"), {147,-163,1}, 180, 0.69f);
    PlaceSceneryProp(WorkshopBackdrop, TEXT("/Game/RealScenery/Pendant/modern_ceiling_lamp_01/StaticMeshes/modern_ceiling_lamp_01"), {161,-101,195}, 0, 0.66f);
    auto* ReadingLight = CreatePart<UPointLightComponent>(GetOwner(), WorkshopBackdrop, FVector(161,-101,184));
    ReadingLight->SetMobility(EComponentMobility::Movable);
    ReadingLight->SetIntensityUnits(ELightUnits::Lumens);
    ReadingLight->SetIntensity(36.0f);
    ReadingLight->SetAttenuationRadius(270.0f);
    ReadingLight->SetSourceRadius(14.0f);
    ReadingLight->SetLightColor(FLinearColor(FColor(255,227,195)));
    ReadingLight->SetCastShadows(false);
    ReadingLight->RegisterComponent();
    // The leaves and pot share the origin from the original plant scan.
    PlaceSceneryProp(WorkshopBackdrop, TEXT("/Game/RealScenery/Houseplant/potted_plant_02/StaticMeshes/potted_plant_02_pot"), {230,192,0}, 35, 0.9f);
    PlaceSceneryProp(WorkshopBackdrop, TEXT("/Game/RealScenery/Houseplant/potted_plant_02/StaticMeshes/potted_plant_02_leaves"), {230,192,0}, 35, 0.9f);
    Cylinder(WorkshopBackdrop, {230,192,28}, 18.4f, 2.4f, Birch);
    Plate({122, -118, 0.7}, {162, 85, 1.2}, Rug);
    for (double End : {-1.0, 1.0})
    {
        // Bound rug edges and parallel stitched borders sit just above the pile.
        Plate({122 + End * 76, -118, 1.42}, {1.4, 81, 0.2}, Cushion);
        Plate({122, -118 + End * 38, 1.42}, {152, 1.4, 0.2}, Cushion);
    }
    for (int32 Book = 0; Book < 6; ++Book)
    {
        UMaterialInterface* Cover = MutedColors[Book % UE_ARRAY_COUNT(MutedColors)];
        const FVector Spine(378, -110 + Book * 4.5, 95);
        Plate(Spine, {15, 3.8, 21.0 + Book % 3 * 2}, Cover);
        Plate(Spine + FVector(-7.6, 0, 4), {0.5, 3.1, 1.2}, Cream);
    }
    Plate({380, -99, 82}, {26, 63, 5}, Birch);
    Cylinder(WorkshopBackdrop, {241, -180, 4}, 17, 7, Birch);
    Cylinder(WorkshopBackdrop, {241, -180, 74}, 2, 140, Birch);
    Cylinder(WorkshopBackdrop, {241, -180, 151}, 21, 28, Cream);
    Plate({169, 138, 0.7}, {139, 97, 1.2}, Blue);
    Fitting({151,147,51},{102,64,43},CabinetOak);
    Fitting({151,147,75},{114,73,5},DoorOak);
    for (double Side : {-1.0,1.0})
    {
        Fitting({101,147+Side*15.4,52},{2.7,29.5,35},Blue);
        Cylinder(WorkshopBackdrop,{98.4,147+Side*5.4,58},.85f,2.4f,Hardware,AlongX);
    }
    for (double X : {108.0,194.0})
    {
        for (double Y : {123.0,171.0})
        {
            Fitting({X,Y,15.1},{7,7,29},CabinetOak);
        }
    }
    Fitting({151,147,77.9},{103,62,1.4},Jade);
    constexpr int32 TrackSections = 32;
    for (int32 Section = 0; Section < TrackSections; ++Section)
    {
        const auto TrackPoint = [](int32 Index)
        {
            const double Angle = UE_DOUBLE_TWO_PI*Index/TrackSections;
            return FVector(151+42*FMath::Cos(Angle),147+22*FMath::Sin(Angle),79.1);
        };
        const FVector A = TrackPoint(Section);
        const FVector B = TrackPoint(Section+1);
        const FVector Tangent = B-A;
        const FVector Between = (A+B)*.5;
        const FVector Across = FVector::CrossProduct(FVector::UpVector,Tangent.GetSafeNormal());
        Plate(Between,{Tangent.Size()+1.9,10.0,.46},Asphalt,Tangent.Rotation())->SetCastShadow(false);
        for (double Side : {-1.0,1.0})
        {
            Plate(Between+Across*(Side*4.72)+FVector(0,0,.30),{Tangent.Size()+.65,.82,.17},
                Section%2 ? Red : Cream,Tangent.Rotation())->SetCastShadow(false);
        }
    }
    for (double Side : {-1.0, 1.0})
    {
        Plate({151, 147 + Side * 29, 80}, {98, 3.4, 3.0}, Cream);
        Plate({151 + Side * 51, 147, 80}, {3.4, 58, 3.0}, Red);
    }
    for (int32 Tile = 0; Tile < 8; ++Tile)
    {
        Plate({151+(Tile/4)*1.45,125.0+(Tile%4-1.5)*1.45,79.42},{1.45,1.45,.08},
            (Tile/4+Tile%4)%2 ? Asphalt : Cream)->SetCastShadow(false);
    }
    ParkDisplayCar = Pivot({193,147,81.5},WorkshopBackdrop);
    ParkDisplayCar->SetRelativeScale3D(FVector(.71));
    BuildCarBodyVisual(ParkDisplayCar,FColor(172,63,47));
    auto* ModelRubber = Surface(FColor(31,30,29),.88f);
    const FVector2D ModelTire[] = {{0,-.9},{2.1,-.9},{2.51,-.62},{2.52,.6},{2.15,.91},{0,.91}};
    for (double Side : {-1.0,1.0})
    {
        for (double X : {-6.2,6.2})
        {
            auto* Wheel = Lathe(ParkDisplayCar,{X,Side*5.55,-.58},ModelTire,ModelRubber);
            Wheel->SetRelativeRotation(FRotator(0,0,90));
            Cylinder(Wheel,{0,0,Side*.92},1.58f,.18f,Hardware);
            Cylinder(Wheel,{0,0,Side*1.04},.44f,.14f,Cream);
        }
    }
    Fitting({335,7,64},{118,141,5},DoorOak);
    Fitting({335,7,32},{106,133,57},CabinetOak);
    Plate({332,7,4.5},{95,123,9},Recess);
    for (double Y : {-35.5,7.0,49.5})
    {
        Fitting({281.5,Y,35},{3.1,41.4,47},DoorOak);
        Cylinder(WorkshopBackdrop,{278.5,Y-6.0,49},.88f,3.3f,Hardware,AlongX);
        Cylinder(WorkshopBackdrop,{278.5,Y+6.0,49},.88f,3.3f,Hardware,AlongX);
        Cylinder(WorkshopBackdrop,{276.9,Y,49},.76f,14.6f,Hardware,FRotator(0,0,90));
    }
    for (int32 Band = 0; Band < UE_ARRAY_COUNT(MutedColors); ++Band)
    {
        UInstancedStaticMeshComponent* Tiles = CreatePart<UInstancedStaticMeshComponent>(GetOwner(), WorkshopBackdrop, FVector::ZeroVector);
        Tiles->SetStaticMesh(CubeMesh);
        Tiles->SetMaterial(0, MutedColors[Band]);
        Tiles->SetCastShadow(false);
        Tiles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Tiles->RegisterComponent();
        for (int32 Tile = 0; Tile < 9; ++Tile)
        {
            const double Angle = Tile * 0.27;
            const double Radius = 17.0 + Band * 6.2;
            Tiles->AddInstance(FTransform(FRotator(0, FMath::RadiansToDegrees(Angle), 0),
                FVector(324 + Radius * FMath::Cos(Angle), Radius * FMath::Sin(Angle) - 20, 70.5), FVector(0.020, 0.045, 0.080)));
        }
    }
    BuildParkStars();
}

void UChildlikeToyScene::BuildParkStars()
{
    UMaterialInterface* Interface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/InterfaceSurface.InterfaceSurface"));
    ParkStarMaterial = Finish(Interface ? Interface : Paint.Get(), FColor(255, 188, 80), 0.72f);
    ParkStarFocusMaterial = Finish(Interface ? Interface : Paint.Get(), FColor(255, 237, 167), 0.72f);

    constexpr int32 Points = 10;
    TArray<FVector> Vertices{FVector::ZeroVector};
    TArray<int32> Triangles;
    for (int32 Point = 0; Point < Points; ++Point)
    {
        const double Angle = UE_DOUBLE_TWO_PI * Point / Points;
        const double Radius = Point % 2 == 0 ? 6.2 : 2.9;
        Vertices.Emplace(0, Radius * FMath::Sin(Angle), Radius * FMath::Cos(Angle));
        const int32 Next = (Point + 1) % Points + 1;
        Triangles.Append({0, Point + 1, Next, 0, Next, Point + 1});
    }
    TArray<FVector> Normals;
    Normals.Init(-FVector::ForwardVector, Vertices.Num());

    TArray<FVector> HaloVertices;
    TArray<int32> HaloTriangles;
    TArray<FVector> HaloNormals;
    constexpr int32 HaloSegments = 40;
    for (int32 Segment = 0; Segment < HaloSegments; ++Segment)
    {
        // Leave four gaps so the ring reads as a cue rather than another toy.
        if (Segment % 10 >= 8)
        {
            continue;
        }
        const double A = UE_DOUBLE_TWO_PI * Segment / HaloSegments;
        const double B = UE_DOUBLE_TWO_PI * (Segment + 1) / HaloSegments;
        const int32 Base = HaloVertices.Num();
        HaloVertices.Append({
            FVector(-0.3, 8.0 * FMath::Sin(A), 8.0 * FMath::Cos(A)),
            FVector(-0.3, 8.6 * FMath::Sin(A), 8.6 * FMath::Cos(A)),
            FVector(-0.3, 8.6 * FMath::Sin(B), 8.6 * FMath::Cos(B)),
            FVector(-0.3, 8.0 * FMath::Sin(B), 8.0 * FMath::Cos(B))});
        HaloTriangles.Append({Base, Base + 1, Base + 2, Base, Base + 2, Base + 3,
            Base + 2, Base + 1, Base, Base + 3, Base + 2, Base});
    }
    HaloNormals.Init(-FVector::ForwardVector, HaloVertices.Num());

    // Keep the displays outside the board silhouette and within seated viewing range.
    const FVector Locations[ParkStarCount] = {{148, -116, 101}, {151, 110, 119}, {220, 85, 202}};
    const FColor HaloColors[ParkStarCount] = {FColor(255, 148, 134), FColor(126, 231, 204), FColor(165, 194, 255)};
    for (int32 Index = 0; Index < ParkStarCount; ++Index)
    {
        auto* Star = CreatePart<UProceduralMeshComponent>(GetOwner(), WorkshopBackdrop, Locations[Index]);
        Star->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, {}, {}, {}, false);
        Star->CreateMeshSection_LinearColor(1, HaloVertices, HaloTriangles, HaloNormals, {}, {}, {}, false);
        Star->SetMaterial(0, ParkStarMaterial);
        Star->SetMaterial(1, Finish(Interface ? Interface : Paint.Get(), HaloColors[Index], 0.72f));
        Star->SetMeshSectionVisible(1, false);
        Star->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Star->SetCastShadow(false);
        Star->SetVisibility(false);
        Star->RegisterComponent();
        ParkStars.Add(Star);
    }
}

FVector UChildlikeToyScene::GetParkStarCenter(int32 Index) const
{
    return ParkStars.IsValidIndex(Index) ? ParkStars[Index]->GetComponentLocation() : FVector::ZeroVector;
}

int32 UChildlikeToyScene::FindParkStar(const FVector& Origin, const FVector& Direction, uint8 Collected, double MaxDepth) const
{
    int32 Best = INDEX_NONE;
    for (int32 Index = 0; Index < ParkStars.Num(); ++Index)
    {
        if ((Collected & (1u << Index)) != 0)
        {
            continue;
        }
        const FVector Offset = GetParkStarCenter(Index) - Origin;
        const double Depth = Offset | Direction;
        const double Radius = FMath::Clamp(Depth * 0.043, 8.0, 12.0);
        if (Depth > 0.0 && Depth < MaxDepth && (Offset - Direction * Depth).SizeSquared() <= FMath::Square(Radius))
        {
            MaxDepth = Depth;
            Best = Index;
        }
    }
    return Best;
}

void UChildlikeToyScene::UpdateParkDisplay(bool bShow, uint8 Collected, int32 Focused)
{
    const double Time = GetWorld()->GetTimeSeconds();
    if (bShow && ParkDisplayCar)
    {
        double Sin, Cos;
        FMath::SinCos(&Sin, &Cos, Time * 0.88);
        ParkDisplayCar->SetRelativeLocationAndRotation(FVector(151 + 42 * Cos, 147 + 22 * Sin, 81.5),
            FVector(-42 * Sin, 22 * Cos, 0).Rotation());
    }
    for (int32 Index = 0; Index < ParkStars.Num(); ++Index)
    {
        auto* Star = ParkStars[Index].Get();
        const bool bVisible = bShow && (Collected & (1u << Index)) == 0;
        if (Star->IsVisible() != bVisible)
        {
            Star->SetVisibility(bVisible);
        }
        if (bVisible)
        {
            const bool bFocused = Index == Focused;
            if (Star->IsMeshSectionVisible(1) != bFocused)
            {
                Star->SetMeshSectionVisible(1, bFocused);
            }
            UMaterialInterface* Material = bFocused ? ParkStarFocusMaterial.Get() : ParkStarMaterial.Get();
            if (Star->GetMaterial(0) != Material)
            {
                Star->SetMaterial(0, Material);
            }
            const double Wave = FMath::Sin(Time * 1.9 + Index * 2.1);
            Star->SetRelativeRotation(FRotator(0, 0, Wave * 11.0));
            Star->SetRelativeScale3D(FVector(bFocused ? 1.22 : 1.0 + Wave * 0.06));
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
    UMaterialInterface* Cherry = Surface(FColor(174, 43, 47), 0.27f, 0.49f);
    UMaterialInterface* Steel = Surface(FColor(186, 203, 208), 0.23f, 0.82f);
    UMaterialInterface* Pearl = Surface(FColor(246, 217, 157), 0.54f);
    UMaterialInterface* Inlay = Surface(FColor(64, 28, 36), 0.62f);
    UMaterialInterface* Thread = Surface(FColor(238, 221, 180), 0.75f);
    YoYoPosition = TabletopPlacement(0);
    YoYo = Pivot(YoYoPosition, SceneRoot);
    YoYo->SetRelativeScale3D(FVector(0.85));

    const FVector2D Half[] = {{0,-1.34},{1.35,-1.34},{2.64,-1.20},{3.58,-0.32},{4.55,0.47},
        {5.05,1.01},{5.06,1.46},{4.80,1.90},{4.20,2.14},{3.82,2.14},{3.55,1.86},{2.42,1.80},{0,1.80}};
    const FVector2D RimBevel[] = {{5.061,1.27},{5.062,1.45},{5.008,1.54}};
    const FVector2D RimInlay[] = {{4.72,1.99},{4.59,2.10},{4.14,2.18},{4.13,2.14}};
    const FVector2D MachinedRings[] = {{3.36,1.98},{3.24,2.15},{3.00,2.16},{2.90,2.25},
        {2.66,2.27},{2.53,2.38},{2.36,2.34}};
    for (double Side : {-1.0, 1.0})
    {
        USceneComponent* Shell = Pivot({0, Side * 2.55, 0}, YoYo);
        Shell->SetRelativeRotation(FRotator(0, 0, Side * 90));
        Lathe(Shell, FVector::ZeroVector, Half, Cherry);
        Lathe(Shell, FVector::ZeroVector, RimBevel, Steel);
        Lathe(Shell, FVector::ZeroVector, RimInlay, Inlay);
        Lathe(Shell, FVector::ZeroVector, MachinedRings, Steel);
        Cylinder(Shell, {0, 0, 2.12}, 2.43, 0.38, Steel);
        Cylinder(Shell, {0, 0, 2.33}, 1.30, 0.24, Inlay);
        Cylinder(Shell, {0, 0, 2.47}, 0.82, 0.09, Pearl);
        Cylinder(Shell, {0, 0, 2.525}, 0.35, 0.035, Steel);
        Box(Shell, {0, 0, 2.549}, {0.41,0.075,0.022}, Inlay);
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
    UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/InterfaceSurface.InterfaceSurface"));
    YoYoTrailMaterial = Finish(Glow ? Glow : Paint.Get(), FColor(104, 222, 214), 0.56f);
    for (TObjectPtr<UStaticMeshComponent>& Segment : YoYoTrail)
    {
        Segment = Cylinder(SceneRoot, YoYoPosition, 0.25f, 1.0f, YoYoTrailMaterial);
        Segment->SetHiddenInGame(true);
        Segment->SetCastShadow(false);
    }
}

void UChildlikeToyScene::BuildTop()
{
    UMaterialInterface* Grape = Surface(FColor(48, 82, 156), 0.32f, 0.36f);
    UMaterialInterface* Gold = Surface(FColor(234, 170, 62), 0.28f, 0.60f);
    UMaterialInterface* Grip = Surface(FColor(31, 40, 63), 0.72f);
    const FVector2D Profile[] = {{0,0},{0.16,0.02},{0.31,0.16},{0.55,0.67},{1.6,1.34},
        {3.45,2.10},{5.25,3.40},{6.05,4.38},{6.14,5.16},{5.72,5.74},{4.63,6.39},{2.75,6.85},
        {1.16,7.04},{0.91,7.31},{0.88,10.20},{1.10,10.36},{1.17,10.81},{0.86,11.10},{0,11.10}};
    const FVector Position = TabletopPlacement(1);
    TopRest = FTransform(FRotator(-87, -94, 0), Position + FVector(0, 0, 5.9));
    Top = Lathe(SceneRoot, Position, Profile, Grape, true);
    auto* ToolSteel = Surface(FColor(162,175,182),.21f,.77f);
    const FVector2D TipSleeve[] = {{0,.012},{.16,.03},{.315,.172},{.44,.43},{.53,.65}};
    Lathe(Top,FVector::ZeroVector,TipSleeve,ToolSteel);
    const FVector2D ShoulderRing[] = {{2.32,6.91},{2.27,6.99},{2.18,7.05},{2.06,7.03}};
    Lathe(Top, FVector::ZeroVector, ShoulderRing, Gold);
    Cylinder(Top, {0, 0, 5.03}, 6.16, 0.14, Gold);
    Cylinder(Top, {0, 0, 7.04}, 1.95, 0.22, Gold);
    Cylinder(Top, {0, 0, 10.8}, 1.19, 0.40, Gold);
    const FVector2D EdgeCap[] = {{6.154,4.78},{6.149,4.92},{6.143,5.10}};
    Lathe(Top,FVector::ZeroVector,EdgeCap,ToolSteel);
    for (int32 Ridge = 0; Ridge < 10; ++Ridge)
    {
        const FRotator Around(0, Ridge*36.0, 0);
        Box(Top, Around.Vector()*.90+FVector(0,0,8.82), {.16,.25,2.0}, Grip)->SetRelativeRotation(Around);
    }
    Top->SetRelativeTransform(TopRest);
    Top->SetMassOverrideInKg(NAME_None, 0.086f);
    Top->SetLinearDamping(0.04f);
    Top->SetAngularDamping(0.21f);
    SetContactMaterial(Top, 0.26f, 0.15f);
    Top->BodyInstance.bUseCCD = true;
}

FVector UChildlikeToyScene::GetTopTargetCenter()
{
    return {TableX-20.0,-12.0,TableHeight+.07};
}

void UChildlikeToyScene::BuildTopTarget()
{
    TopTarget = Pivot(GetTopTargetCenter(),SceneRoot);
    TopTargetIdle = Surface(FColor(197,152,101),.68f);
    TopTargetLit = Surface(FColor(102,224,170),.65f);
    for (double Radius : {TopTargetRadius,TopPrecisionRadius})
    {
        const FVector2D Ring[] = {{Radius,0},{Radius-.24,.025},{Radius-.62,.025},{Radius-.73,0}};
        Lathe(TopTarget,FVector::ZeroVector,Ring,TopTargetIdle)->SetCastShadow(false);
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(TopTargetDots); ++Index)
    {
        const FRotator Angle(0,Index*45.0,0);
        TopTargetDots[Index] = Cylinder(TopTarget, Angle.Vector()*(TopTargetRadius+1.4), .48f,.15f,TopTargetIdle);
        TopTargetDots[Index]->SetCastShadow(false);
    }
    ShowTopTarget(false,false,0.0f);
}

void UChildlikeToyScene::ShowTopTarget(bool bVisible, bool bPrecision, float Progress)
{
    if (!TopTarget)
    {
        return;
    }
    if (TopTarget->bHiddenInGame == bVisible)
    {
        TopTarget->SetHiddenInGame(!bVisible,true);
    }
    if (!bVisible)
    {
        return;
    }
    const int32 Lit = FMath::FloorToInt(Progress*UE_ARRAY_COUNT(TopTargetDots));
    const double DotRadius = (bPrecision ? TopPrecisionRadius : TopTargetRadius)+1.4;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(TopTargetDots); ++Index)
    {
        auto* Dot = TopTargetDots[Index].Get();
        const FVector Location = FRotator(0,Index*45.0,0).Vector()*DotRadius;
        if (!Dot->GetRelativeLocation().Equals(Location,.01))
        {
            Dot->SetRelativeLocation(Location);
        }
        UMaterialInterface* Finish = Index < Lit ? TopTargetLit.Get() : TopTargetIdle.Get();
        if (Dot->GetMaterial(0) != Finish)
        {
            Dot->SetMaterial(0,Finish);
        }
    }
}

void UChildlikeToyScene::BuildCar()
{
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

    BuildCarBodyVisual(CarBody,FColor(234,112,36));
    USceneComponent* Chassis = CarBody;
    auto* Rubber = Surface(FColor(30,30,32),.89f);
    auto* Hubs = Surface(FColor(173,184,188),.44f,.58f);
    auto* Bumper = Surface(FColor(38,41,43),.64f);
    const FVector2D Tire[] = {{0,-1.07},{2.24,-1.07},{2.52,-.73},{2.52,-.39},{2.46,-.32},
        {2.46,-.26},{2.52,-.21},{2.52,.21},{2.46,.26},{2.46,.32},{2.52,.39},
        {2.52,.73},{2.24,1.07},{0,1.07}};
    int32 Index = 0;
    for (double Side : {-1.0, 1.0})
    {
        for (double Offset : {6.2, -6.2})
        {
            const FVector Position(Offset, Side * 5.55, -0.58);
            UProceduralMeshComponent* Wheel = Lathe(Chassis, Position, Tire, Rubber, true);
            Wheel->SetRelativeRotation(FRotator(0, 0, 90));
            Wheel->SetMassOverrideInKg(NAME_None, 0.017f);
            Wheel->SetAngularDamping(0.35f);
            Wheel->BodyInstance.bUseCCD = true;
            SetContactMaterial(Wheel, 0.79f, 0.17f);
            Cylinder(Wheel, {0, 0, Side * 1.10}, 1.67f, 0.22f, Hubs);
            Cylinder(Wheel, {0, 0, Side * 1.23}, 1.32f, 0.10f, Bumper);
            for (int32 Spoke = 0; Spoke < 5; ++Spoke)
            {
                const FRotator SpokeRotation(0, 72.0 * Spoke, 0);
                auto* Rib = Box(Wheel, SpokeRotation.Vector() * 0.77 + FVector(0, 0, Side * 1.31),
                    {1.08, 0.21, 0.12}, Hubs);
                Rib->SetRelativeRotation(SpokeRotation);
            }
            Cylinder(Wheel, {0, 0, Side * 1.36}, 0.40f, 0.13f, Hubs);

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

void UChildlikeToyScene::BuildCarBodyVisual(USceneComponent* Chassis,FColor BodyColor)
{
    auto* Cream = Surface(FColor(244,224,183),.69f);
    auto* Paintwork = Surface(BodyColor,.24f,.30f);
    auto* Bumper = Surface(FColor(38,41,43),.64f);
    auto* Glass = Surface(FColor(37,68,84),.17f,.43f);
    auto* Tail = Surface(FColor(188,38,27),.22f);
    struct FCarSection { double X, HalfWidth, Lower, Crown; };
    const auto MakeShell = [&](TConstArrayView<FCarSection> Sections, UMaterialInterface* Material)
    {
        static const FVector2D Rim[] = {{-.67,0},{.67,0},{.89,.12},{1,.39},{.97,.68},{.83,.88},
            {.54,.98},{0,1},{-.54,.98},{-.83,.88},{-.97,.68},{-1,.39},{-.89,.12}};
        constexpr int32 Points = UE_ARRAY_COUNT(Rim);
        TArray<FVector> Vertices, Normals;
        TArray<FVector2D> UVs;
        TArray<int32> Triangles;
        for (int32 Ring = 0; Ring < Sections.Num(); ++Ring)
        {
            const FCarSection& Section = Sections[Ring];
            for (int32 Index = 0; Index < Points; ++Index)
            {
                Vertices.Emplace(Section.X, Rim[Index].X * Section.HalfWidth,
                    FMath::Lerp(Section.Lower, Section.Crown, Rim[Index].Y));
                UVs.Emplace(double(Ring) / (Sections.Num() - 1), double(Index) / Points);
            }
        }
        for (int32 Ring = 0; Ring < Sections.Num(); ++Ring)
        {
            for (int32 Index = 0; Index < Points; ++Index)
            {
                const int32 Next = (Index + 1) % Points;
                const int32 Previous = (Index + Points - 1) % Points;
                const FVector CrossSection = Vertices[Ring * Points + Next] - Vertices[Ring * Points + Previous];
                const FVector Lengthwise = Vertices[FMath::Min(Ring + 1, Sections.Num() - 1) * Points + Index]
                    - Vertices[FMath::Max(Ring - 1, 0) * Points + Index];
                Normals.Add(FVector::CrossProduct(CrossSection, Lengthwise).GetSafeNormal());
                if (Ring + 1 < Sections.Num())
                {
                    const int32 Along = Ring * Points + Index;
                    const int32 Across = Ring * Points + Next;
                    Triangles.Append({Along, Along + Points, Across, Across, Along + Points, Across + Points});
                }
            }
        }
        for (const int32 End : {0, Sections.Num() - 1})
        {
            const FCarSection& Section = Sections[End];
            const int32 Center = Vertices.Add(FVector(Section.X, 0, (Section.Lower + Section.Crown) * 0.5));
            const bool bFront = End > 0;
            Normals.Add(bFront ? FVector::ForwardVector : -FVector::ForwardVector);
            UVs.Emplace(0.5, 0.5);
            for (int32 Index = 0; Index < Points; ++Index)
            {
                const int32 A = End * Points + Index;
                const int32 B = End * Points + (Index + 1) % Points;
                Triangles.Append({Center, bFront ? B : A, bFront ? A : B});
            }
        }
        auto* Mesh = CreatePart<UProceduralMeshComponent>(GetOwner(), Chassis, FVector::ZeroVector);
        Mesh->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, {}, {}, false);
        Mesh->SetMaterial(0, Material);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->RegisterComponent();
    };
    const FCarSection BodyShape[] = {{-9.8,4.2,-1.0,1.45},{-9.15,4.98,-1.51,2.15},{-7.4,5.34,-1.68,2.45},
        {-5.7,5.38,-1.63,2.40},{-2.5,5.00,-1.52,2.32},{1.7,4.98,-1.52,2.35},
        {5.4,5.36,-1.56,2.35},{7.1,5.27,-1.51,2.13},{9.16,4.80,-1.24,1.69},{9.81,4.14,-.77,1.11}};
    const FCarSection Canopy[] = {{-6.0,3.82,2.14,2.42},{-4.65,4.0,2.11,3.61},{-3.47,3.93,2.10,4.69},
        {-2.35,3.77,2.11,4.89},{.1,3.72,2.12,4.79},{1.43,3.73,2.13,4.40},{3.66,4.0,2.04,2.51}};
    const FCarSection RoofPanel[] = {{-3.8,2.78,4.27,4.48},{-3.31,3.29,4.43,4.82},
        {-2.38,3.50,4.46,5.03},{.32,3.38,4.32,4.94},{1.53,3.07,4.02,4.48}};
    MakeShell(BodyShape, Paintwork);
    MakeShell(Canopy, Glass);
    MakeShell(RoofPanel, Paintwork);
    for (double Side : {-1.0, 1.0})
    {
        auto* Stripe = Box(Chassis, {5.14, Side * 0.88, 2.35}, {4.9, 0.83, 0.13}, Cream);
        Stripe->SetRelativeRotation(FRotator(-3.9, 0, 0));
        Box(Chassis, {-6.93, Side * 3.15, 3.02}, {0.70, 0.62, 1.5}, Bumper);
    }
    Box(Chassis, {-7.43, 0, 3.76}, {2.22, 10.52, 0.57}, Paintwork);
    Box(Chassis, {9.48, 0, -0.62}, {1.24, 9.75, 1.16}, Bumper);
    Box(Chassis, {-9.49, 0, -0.58}, {1.02, 9.50, 1.17}, Bumper);
    Box(Chassis, {9.84, 0, 0.24}, {0.24, 4.15, 0.86}, Bumper);
    Box(Chassis, {-10.04, 0, 0.49}, {0.18, 2.1, 0.58}, Cream);
    for (double Offset : {-.24,.02,.24})
    {
        Box(Chassis,{9.972,0,Offset},{.055,3.55,.075},Glass);
    }
    for (double Side : {-1.0,1.0})
    {
        Cylinder(Chassis, {9.54, Side * 3.55, 0.91}, 1.08f, 0.6f, Bumper, FRotator(90, 0, 0));
        Cylinder(Chassis, {9.87, Side * 3.55, 0.91}, 0.83f, 0.13f, Cream, FRotator(90, 0, 0));
        Box(Chassis, {-9.70, Side * 3.31, 0.79}, {0.40, 2.02, 0.75}, Tail);
        Box(Chassis, {-0.8, Side * 5.03, -0.08}, {6.3, 0.22, 0.46}, Cream);
        Box(Chassis, {-1.75, Side * 4.77, 2.26}, {1.25, 0.32, 0.18}, Bumper);
        Box(Chassis,{1.98,Side*3.85,2.77},{.41,1.17,.27},Bumper);
        Box(Chassis,{1.74,Side*4.44,2.86},{.88,.86,.39},Paintwork);
        Box(Chassis,{1.29,Side*4.44,2.86},{.07,.71,.28},Glass);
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
    UMaterialInterface* Body = Surface(FColor(38, 40, 45), 0.56f);
    CubeBody = CollisionBox(TabletopPlacement(3), FVector(3.67));
    CubeBody->SetRelativeRotation(FRotator(0, 27, 0));
    CubeBody->SetMassOverrideInKg(NAME_None, 0.105f);
    CubeBody->SetAngularDamping(0.33f);
    SetContactMaterial(CubeBody, 0.46f, 0.15f);
    CubeFrame = Pivot(FVector::ZeroVector, CubeBody);
    CubeFrame->SetRelativeScale3D(FVector(0.53));
    CubeHome = CubeBody->GetComponentTransform();
    auto* Rounded = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/RealScenery/ParkFittings/RoundedFitting/StaticMeshes/RoundedFitting.RoundedFitting"));
    UStaticMesh* TileMesh = Rounded ? Rounded : CubeMesh.Get();
    const FColor Colors[] = {FColor(239, 242, 233), FColor(239, 197, 34), FColor(35, 153, 103),
        FColor(31, 97, 192), FColor(244, 113, 37), FColor(196, 44, 47)};
    UMaterialInterface* Faces[6];
    for (int32 I = 0; I < 6; ++I)
    {
        Faces[I] = Surface(Colors[I], 0.38f);
    }
    UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/InterfaceSurface.InterfaceSurface"));
    CubeTurnLight = Finish(Glow ? Glow : Paint.Get(), FColor(255, 231, 160), 0.55f);
    for (TObjectPtr<UStaticMeshComponent>& Rim : CubeTurnRim)
    {
        Rim = Box(CubeFrame, FVector::ZeroVector, FVector::OneVector, CubeTurnLight);
        Rim->SetHiddenInGame(true);
        Rim->SetCastShadow(false);
    }
    auto* Guide = Finish(Glow ? Glow : Paint.Get(),FColor(249,232,178),.54f);
    for (auto& Part : CubePracticeArrow)
    {
        Part = Box(CubeFrame,FVector::ZeroVector,FVector::OneVector,Guide);
        Part->SetHiddenInGame(true);
        Part->SetCastShadow(false);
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
                Shape(TileMesh, Cubie, FVector::ZeroVector, FVector(4.54), Body);
                for (int32 Face = 0; Face < 6; ++Face)
                {
                    const int32 Axis = Face / 2;
                    const int32 Side = Face % 2 ? -1 : 1;
                    if (Cell[Axis] == Side)
                    {
                        FVector Offset(0), Size(4.13);
                        Offset[Axis] = 2.29 * Side;
                        Size[Axis] = 0.18;
                        Shape(TileMesh, Cubie, Offset, Size, Faces[Face]);
                    }
                }
            }
        }
    }
}
