#include "ToyScene.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "ProceduralMeshComponent.h"
#include "WorkshopProgress.h"

namespace
{
constexpr int32 MaxBuildProps = 156;
constexpr double DominoPinHeight = 0.94;
constexpr double MarbleRadius = 2.48;
constexpr double MinLineLength = 5.0;
constexpr double MaxLineLength = 520.0;
constexpr double DoorLeft = 33.0;
constexpr double DoorRight = 153.0;
constexpr auto LayoutSlot = TEXT("ChildlikeWorkshopLayout");
}

FVector UChildlikeToyScene::BuildHalfExtent(EWorkshopPiece Piece)
{
    switch (Piece)
    {
    case EWorkshopPiece::Domino: return FVector(0.67, 2.03, 4.30);
    case EWorkshopPiece::Board: return FVector(31, 6.35, 1.03);
    case EWorkshopPiece::Marble: return FVector(MarbleRadius);
    case EWorkshopPiece::Stool: return FVector(15, 14, 14);
    case EWorkshopPiece::Bench: return FVector(35, 14.5, 17.5);
    case EWorkshopPiece::Cabinet: return FVector(25, 17, 23.5);
    default: return FVector::ZeroVector;
    }
}

void UChildlikeToyScene::BuildRooms()
{
    BuildWood = Finish(WorkshopWood, FColor(245, 231, 211), 0.88f);
    BuildMetal = Surface(FColor(217, 165, 88), 0.33f, 0.42f);
    BuildInlay = Surface(FColor(245, 225, 178), 0.35f);
    const TCHAR* LacquerNames[] = {TEXT("Coral"), TEXT("Blue"), TEXT("Teal"), TEXT("Plum"), TEXT("Amber"), TEXT("Ivory")};
    const FColor Lacquer[] = {FColor(196, 61, 51), FColor(46, 105, 146), FColor(33, 153, 135),
        FColor(140, 92, 150), FColor(235, 169, 65), FColor(238, 228, 207)};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Lacquer); ++Index)
    {
        BuildLacquer[Index] = LoadObject<UMaterialInterface>(nullptr,
            *FString::Printf(TEXT("/Game/Materials/WorkshopDomino%s.WorkshopDomino%s"), LacquerNames[Index], LacquerNames[Index]));
        if (!BuildLacquer[Index])
        {
            BuildLacquer[Index] = Surface(Lacquer[Index], 0.31f);
        }
    }
    BuildSphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    BuildGhostMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/BuildPreview.BuildPreview"));
    BuildGlassMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/WorkshopGlass.WorkshopGlass"));
    if (!BuildGlassMaterial)
    {
        BuildGlassMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/MarbleGlass.MarbleGlass"));
    }
    UMaterialInterface* WallFinish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/WorkshopPlaster.WorkshopPlaster"));
    UMaterialInterface* Plaster = Finish(WallFinish ? WallFinish : Paint.Get(), FColor(222, 211, 194), 0.97f);
    UMaterialInterface* FarWall = Finish(WallFinish ? WallFinish : Paint.Get(), FColor(151, 175, 164), 0.95f);
    UMaterialInterface* Ceiling = Surface(FColor(229, 223, 211), 0.96f);
    UMaterialInterface* FloorFinish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/WorkshopOak.WorkshopOak"));
    auto* RoomFloor = Finish(FloorFinish ? FloorFinish : WorkshopWood.Get(), FColor(233, 223, 210), 1.02f);
    RoomFloor->SetScalarParameterValue(TEXT("Tiling"), 2.0f);

    auto RoomBox = [&](FVector Center, FVector Size, UMaterialInterface* Material, bool bSolid)
    {
        UStaticMeshComponent* Part = Box(SceneRoot, Center, Size, Material, bSolid);
        BuildRoomShell.Add(Part);
        if (bSolid)
        {
            BuildRoomSolids.Add(Part);
        }
        return Part;
    };
    constexpr double WallMiddle = LegacyRoomCeilingHeight * 0.5;
    constexpr double DoorHeight = 195.0;
    RoomBox(FVector(BuilderDoorX, (-177.0 + DoorLeft) * 0.5, WallMiddle),
        FVector(12, DoorLeft + 177.0, LegacyRoomCeilingHeight), Plaster, true);
    RoomBox(FVector(BuilderDoorX, (177.0 + DoorRight) * 0.5, WallMiddle),
        FVector(12, 177.0 - DoorRight, LegacyRoomCeilingHeight), Plaster, true);
    RoomBox(FVector(BuilderDoorX, 93, (LegacyRoomCeilingHeight + DoorHeight) * 0.5),
        FVector(12, DoorRight - DoorLeft, LegacyRoomCeilingHeight - DoorHeight), Plaster, true);
    for (double Edge : {DoorLeft, DoorRight})
    {
        RoomBox(FVector(BuilderDoorX, Edge, 97.0), FVector(15.2, 3.5, 194.0), BuildWood, false);
    }
    RoomBox(FVector(BuilderDoorX, 93, 196.7), FVector(15.2, 123.5, 4.7), BuildWood, false);
    RoomBox(FVector(BuilderDoorX, 93, 0.12), FVector(27, 114, 0.20), BuildWood, false);
    RoomBox(FVector(392, 0, -1.8), FVector(316, 350, 3.5), RoomFloor, false);
    RoomBox(FVector(550, 0, WallMiddle), FVector(9, 356, LegacyRoomCeilingHeight), FarWall, true);
    RoomBox(FVector(393, -177, WallMiddle), FVector(320, 8, LegacyRoomCeilingHeight), Plaster, true);
    RoomBox(FVector(393, 177, WallMiddle), FVector(320, 8, LegacyRoomCeilingHeight), Plaster, true);
    RoomBox(FVector(391, 0, LegacyRoomCeilingHeight + 5.0), FVector(330, 362, 10), Ceiling, true)->SetCastShadow(false);
    RoomBox(FVector(544.9, 0, 3.25), FVector(2.5, 345, 6.5), BuildWood, false);
    for (double Side : {-1.0, 1.0})
    {
        RoomBox(FVector(390, Side * 172.6, 3.25), FVector(309, 2.5, 6.5), BuildWood, false);
    }
    BuildRoomCabinetStart = BuildRoomShell.Num();
    RoomBox(FVector(443, -92, 21), FVector(114, 34, 42), BuildWood, true);
    RoomBox(FVector(443, -92, 43), FVector(118, 38, 3), BuildWood, true);
    for (double X : {406.0, 443.0, 480.0})
    {
        RoomBox(FVector(X, -74.2, 22), FVector(35.2, 1.8, 35), BuildWood, false);
        RoomBox(FVector(X, -72.8, 33), FVector(10, 1.4, 1.4), BuildMetal, false);
    }

    BuildGhost = Box(SceneRoot, FVector::ZeroVector, FVector::OneVector,
        BuildGhostMaterial ? BuildGhostMaterial.Get() : ChainColors[2].Get());
    BuildLineGhost = Box(SceneRoot, FVector::ZeroVector, FVector::OneVector, BuildGhost->GetMaterial(0));
    BuildGhost->SetCastShadow(false);
    BuildLineGhost->SetCastShadow(false);
}

void UChildlikeToyScene::ShowBuildRooms(bool bShow, bool bWholeHouse)
{
    if (!BuildGhost)
    {
        if (!bShow)
        {
            return;
        }
        BuildRooms();
    }
    SetBuildRoomVisibility(bShow, bWholeHouse);
    PreviewBuildPiece(EWorkshopPiece::None, nullptr);
}

void UChildlikeToyScene::SetBuildRoomVisibility(bool bShow, bool bWholeHouse)
{
    bBuildWholeHouse = bShow && bWholeHouse;
    const bool bLegacyRoom = bShow && !bWholeHouse;
    SetHouseVisible(bBuildWholeHouse);
    if (WorkshopBackdrop && bLegacyRoom)
    {
        WorkshopBackdrop->SetHiddenInGame(true, true);
    }
    for (UStaticMeshComponent* SurfacePart : BuildRoomShell)
    {
        SurfacePart->SetHiddenInGame(!bLegacyRoom);
    }
    for (UStaticMeshComponent* SurfacePart : BuildRoomSolids)
    {
        SurfacePart->SetCollisionEnabled(bLegacyRoom ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    }
    for (UInstancedStaticMeshComponent* Meshes : BuildTileMeshes)
    {
        if (Meshes)
        {
            Meshes->SetHiddenInGame(!bShow);
        }
    }
    SetBuildPhysics(false);
    for (const FBuiltObject& Object : BuildObjects)
    {
        Object.Body->SetHiddenInGame(!bShow, true);
        Object.Body->SetCollisionEnabled(bShow ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    }
}

bool UChildlikeToyScene::TraceBuildRoom(FVector From, FVector Direction, FHitResult& Hit) const
{
    if (!GetWorld()->LineTraceSingleByChannel(Hit, From, From + Direction * 720.0, ECC_Visibility))
    {
        return false;
    }
    const FVector Point = Hit.ImpactPoint;
    return Point.Z <= 169.0 && (bBuildWholeHouse ? IsInBuildHouse(Point)
        : Point.X >= -135.0 && Point.X <= 545.0 && FMath::Abs(Point.Y) < 167.0);
}

FTransform UChildlikeToyScene::MakeBuildPose(EWorkshopPiece Piece, const FHitResult& Hit, double Yaw, double Slope) const
{
    const FVector Half = BuildHalfExtent(Piece);
    const FQuat Rotation = FRotator(Piece == EWorkshopPiece::Board ? -Slope : 0.0, Yaw, 0).Quaternion();
    FVector Center = Hit.ImpactPoint;
    if (Piece == EWorkshopPiece::Marble)
    {
        Center += Hit.ImpactNormal * (MarbleRadius + 0.14);
    }
    else
    {
        Center.Z += FMath::Abs(Rotation.GetForwardVector().Z) * Half.X + Rotation.GetUpVector().Z * Half.Z + 0.13;
        Center.Z += Piece == EWorkshopPiece::Domino ? DominoPinHeight : 0.0;
    }
    return FTransform(Rotation, Center);
}

bool UChildlikeToyScene::FitsBuildRoom(EWorkshopPiece Piece, const FTransform& Pose) const
{
    const FVector Half = BuildHalfExtent(Piece);
    const FCollisionShape ShapeTest = Piece == EWorkshopPiece::Marble
        ? FCollisionShape::MakeSphere(MarbleRadius - 0.09f) : FCollisionShape::MakeBox(Half - FVector(0.055));
    return !GetWorld()->OverlapBlockingTestByChannel(Pose.GetLocation(), Pose.GetRotation(), ECC_Visibility, ShapeTest);
}

void UChildlikeToyScene::PreviewBuildPiece(EWorkshopPiece Piece, const FTransform* Pose, const FVector* LineStart)
{
    if (!BuildGhost)
    {
        return;
    }
    BuildGhost->SetHiddenInGame(Pose == nullptr);
    BuildLineGhost->SetHiddenInGame(!Pose || !LineStart);
    if (!Pose)
    {
        return;
    }
    const FVector Extent = BuildHalfExtent(Piece);
    UStaticMesh* Mesh = Piece == EWorkshopPiece::Marble ? BuildSphereMesh.Get() : CubeMesh.Get();
    if (BuildGhost->GetStaticMesh() != Mesh)
    {
        BuildGhost->SetStaticMesh(Mesh);
    }
    BuildGhost->SetWorldTransform(FTransform(Pose->GetRotation(), Pose->GetLocation(), Extent * 0.0202));
    if (LineStart)
    {
        const FVector End = Pose->GetLocation() - FVector(0, 0, Extent.Z + DominoPinHeight - 0.58);
        const FVector Start = *LineStart + FVector(0, 0, 0.71);
        const FVector Delta = End - Start;
        BuildLineGhost->SetWorldTransform(FTransform(Delta.Rotation(), (Start + End) * 0.5,
            FVector(Delta.Size(), 2.2, 0.36) / 100.0));
    }
}

bool UChildlikeToyScene::AddBuildPiece(EWorkshopPiece Piece, const FTransform& Pose, int32 Color)
{
    const int32 Dominoes = CountBuildDominoes();
    if ((Piece == EWorkshopPiece::Domino ? Dominoes >= MaxBuildDominoes : BuildObjects.Num() - Dominoes >= MaxBuildProps)
        || !FitsBuildRoom(Piece, Pose))
    {
        return false;
    }
    SpawnBuildPiece(Piece, Pose, Color);
    BuildGroups.Add(1);
    return true;
}

int32 UChildlikeToyScene::CountBuildDominoes() const
{
    return BuildDominoCount;
}

bool UChildlikeToyScene::LoadBuildLayout(int32& Room)
{
    Room = LastBuildRoom;
    if (bBuildLayoutLoaded)
    {
        return bBuildLayoutReadable;
    }
    bBuildLayoutLoaded = true;
    if (!UGameplayStatics::DoesSaveGameExist(LayoutSlot, 0))
    {
        return true;
    }
    const auto* Layout = Cast<UWorkshopLayoutSave>(UGameplayStatics::LoadGameFromSlot(LayoutSlot, 0));
    if (!Layout || !BuildObjects.IsEmpty() || Layout->Pieces.Num() > MaxBuildDominoes + MaxBuildProps
        || Layout->PlacementGroups.Num() > Layout->Pieces.Num())
    {
        bBuildLayoutReadable = false;
        return false;
    }

    int32 Dominoes = 0;
    for (const FWorkshopSavedPiece& Saved : Layout->Pieces)
    {
        if (Saved.Kind >= uint8(EWorkshopPiece::None) || Saved.Color >= UE_ARRAY_COUNT(BuildLacquer)
            || !Saved.Pose.IsValid() || !Saved.Pose.GetScale3D().Equals(FVector::OneVector)
            || Saved.Pose.GetLocation().GetAbsMax() > 2200.0)
        {
            bBuildLayoutReadable = false;
            return false;
        }
        Dominoes += Saved.Kind == uint8(EWorkshopPiece::Domino);
    }
    int64 GroupedPieces = 0;
    for (const int32 Count : Layout->PlacementGroups)
    {
        if (Count <= 0 || Count > Layout->Pieces.Num())
        {
            bBuildLayoutReadable = false;
            return false;
        }
        GroupedPieces += Count;
    }
    if (GroupedPieces != Layout->Pieces.Num() || Dominoes > MaxBuildDominoes || Layout->Pieces.Num() - Dominoes > MaxBuildProps)
    {
        bBuildLayoutReadable = false;
        return false;
    }

    BuildObjects.Reserve(Layout->Pieces.Num());
    for (const FWorkshopSavedPiece& Saved : Layout->Pieces)
    {
        SpawnBuildPiece(static_cast<EWorkshopPiece>(Saved.Kind), Saved.Pose, Saved.Color);
    }
    BuildGroups = Layout->PlacementGroups;
    Room = LastBuildRoom = FMath::Clamp(Layout->LastRoom, 0, HouseViewCount - 1);
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE BUILD LAYOUT LOADED %d PIECES %d GROUPS ROOM %d"),
        BuildObjects.Num(), BuildGroups.Num(), Room);
    return true;
}

bool UChildlikeToyScene::SaveBuildLayout(int32 Room)
{
    LastBuildRoom = Room;
    if (!bBuildLayoutLoaded || !bBuildLayoutReadable || !bBuildWholeHouse || ShowcaseStage != EShowcaseStage::Closed)
    {
        return false;
    }
    auto* Layout = NewObject<UWorkshopLayoutSave>(this);
    Layout->LastRoom = Room;
    Layout->PlacementGroups = BuildGroups;
    Layout->Pieces.Reserve(BuildObjects.Num());
    for (const FBuiltObject& Object : BuildObjects)
    {
        Layout->Pieces.Add({Object.Rest, uint8(Object.Piece), Object.Color});
    }
    const bool bSaved = UGameplayStatics::SaveGameToSlot(Layout, LayoutSlot, 0);
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE BUILD LAYOUT SAVED %d PIECES %d"), BuildObjects.Num(), bSaved);
    return bSaved;
}

int32 UChildlikeToyScene::BuildDominoLine(FVector First, FVector Last, int32 Color)
{
    const FVector Delta = Last - First;
    const double Length = Delta.Size2D();
    if (Length < MinLineLength || Length > MaxLineLength || FMath::Abs(Delta.Z) > FMath::Max(4.0, Length * 0.18))
    {
        return 0;
    }
    if (!bBuildWholeHouse && (First.X < BuilderDoorX) != (Last.X < BuilderDoorX))
    {
        const double ArriveAtDoor = (BuilderDoorX - First.X) / Delta.X;
        const double Y = FMath::Lerp(First.Y, Last.Y, ArriveAtDoor);
        if (Y < DoorLeft + 3.5 || Y > DoorRight - 3.5)
        {
            return 0;
        }
    }
    const double Spacing = 3.82;
    const int32 Count = FMath::CeilToInt(Length / Spacing) + 1;
    if (Count + CountBuildDominoes() > MaxBuildDominoes)
    {
        return 0;
    }
    const double Yaw = Delta.Rotation().Yaw;
    TArray<FTransform> Poses;
    Poses.Reserve(Count);
    double LastHeight = First.Z;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const FVector Line = FMath::Lerp(First, Last, static_cast<double>(Index) / (Count - 1));
        FHitResult SurfaceHit;
        if (!GetWorld()->LineTraceSingleByChannel(SurfaceHit, Line + FVector(0, 0, 7.0),
                Line - FVector(0, 0, 9.0), ECC_Visibility) || SurfaceHit.ImpactNormal.Z < 0.71
            || FMath::Abs(SurfaceHit.ImpactPoint.Z - LastHeight) > 3.0
            || (bBuildWholeHouse && !IsInBuildHouse(SurfaceHit.ImpactPoint)))
        {
            return 0;
        }
        const FTransform Pose = MakeBuildPose(EWorkshopPiece::Domino, SurfaceHit, Yaw, 0.0);
        if (!FitsBuildRoom(EWorkshopPiece::Domino, Pose))
        {
            return 0;
        }
        LastHeight = SurfaceHit.ImpactPoint.Z;
        Poses.Add(Pose);
    }
    for (int32 Index = 0; Index < Poses.Num(); ++Index)
    {
        SpawnBuildPiece(EWorkshopPiece::Domino, Poses[Index], (Color + Index / 8) % UE_ARRAY_COUNT(ChainColors));
    }
    BuildGroups.Add(Count);
    return Count;
}

UBoxComponent* UChildlikeToyScene::MakeBuildDomino(FVector Location)
{
    UBoxComponent* Body = CollisionBox(Location, BuildHalfExtent(EWorkshopPiece::Domino));
    Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    SetContactMaterial(Body, 0.59f, 0.11f);
    Body->SetMassOverrideInKg(NAME_None, 0.024f);
    Body->SetAngularDamping(0.07f);
    return Body;
}

UInstancedStaticMeshComponent* UChildlikeToyScene::MakeDominoMeshGroup(USceneComponent* Parent, int32 Color)
{
    auto* Meshes = NewObject<UInstancedStaticMeshComponent>(GetOwner());
    Meshes->SetupAttachment(Parent);
    Meshes->SetStaticMesh(CubeMesh);
    Meshes->SetMaterial(0, BuildLacquer[Color]);
    Meshes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Meshes->SetCanEverAffectNavigation(false);
    Meshes->SetCastShadow(false);
    return Meshes;
}

void UChildlikeToyScene::SpawnBuildPiece(EWorkshopPiece Piece, const FTransform& Pose, int32 Color)
{
    const FVector Half = BuildHalfExtent(Piece);
    UPrimitiveComponent* Body = nullptr;
    UPhysicsConstraintComponent* Hinge = nullptr;
    int32 Instance = INDEX_NONE;
    if (Piece == EWorkshopPiece::Marble)
    {
        USphereComponent* Sphere = NewObject<USphereComponent>(GetOwner());
        Sphere->SetupAttachment(SceneRoot);
        Sphere->SetSphereRadius(MarbleRadius);
        Sphere->SetCollisionProfileName(TEXT("PhysicsActor"));
        Sphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
        Sphere->BodyInstance.bUseCCD = true;
        Sphere->RegisterComponent();
        Sphere->SetMassOverrideInKg(NAME_None, 0.112f);
        SetContactMaterial(Sphere, 0.245f, 0.36f);
        Shape(BuildSphereMesh, Sphere, FVector::ZeroVector, FVector(2.0 * MarbleRadius),
            BuildGlassMaterial ? BuildGlassMaterial.Get() : ChainColors[1].Get())->SetCastShadow(false);
        static const FVector2D Swirl[] = {{0.13, -1.78}, {0.45, -1.25}, {1.08, -0.69},
            {1.49, -0.16}, {1.4, 0.16}, {0.82, 0.76}, {0.39, 1.28}, {0.16, 1.78}};
        auto* Core = Lathe(Sphere, FVector::ZeroVector, Swirl, BuildInlay);
        Core->SetRelativeRotation(FRotator(12, 36, 50));
        Core->SetRelativeScale3D(FVector(1.1, 0.40, 1.12));
        Core->SetCastShadow(false);
        Body = Sphere;
    }
    else if (Piece == EWorkshopPiece::Domino)
    {
        Body = MakeBuildDomino(Pose.GetLocation());
        ++BuildDominoCount;
        Color %= UE_ARRAY_COUNT(BuildTileMeshes);
        if (!BuildTileMeshes[Color])
        {
            BuildTileMeshes[Color] = MakeDominoMeshGroup(SceneRoot, Color);
        }
        Instance = BuildTileMeshes[Color]->AddInstance(FTransform(Pose.GetRotation(), Pose.GetLocation(), Half * 0.02), true);
        if (!BuildTileMeshes[Color]->IsRegistered())
        {
            BuildTileMeshes[Color]->RegisterComponent();
        }
    }
    else
    {
        Body = CollisionBox(Pose.GetLocation(), Half);
        Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
        SetContactMaterial(Body, 0.59f, 0.11f);
        switch (Piece)
        {
        case EWorkshopPiece::Board:
            Box(Body, FVector::ZeroVector, Half * 2, BuildWood);
            for (double Side : {-1.0, 1.0})
            {
                Box(Body, FVector(0, Side * (Half.Y - 0.58), Half.Z + 0.022), FVector(60, 0.34, 0.044),
                    BuildMetal)->SetCastShadow(false);
            }
            break;
        case EWorkshopPiece::Cabinet:
            Box(Body, FVector::ZeroVector, Half * 2, BuildWood);
            for (double Offset : {-7.0, 6.6})
            {
                Box(Body, FVector(-Half.X - 0.23, 0, Offset), FVector(0.46, 31.0, 11.4), BuildWood);
                Box(Body, FVector(-Half.X - 1.52, 0, Offset + 2.6), FVector(2.15, 11.0, 1.05), BuildMetal);
            }
            break;
        default:
            Box(Body, FVector(0, 0, -1.8), FVector(2 * Half.X, 2 * Half.Y, 2 * Half.Z - 3.6), BuildWood);
            Box(Body, FVector(0, 0, Half.Z - 1.8), FVector(2.0 * Half.X, 2.0 * Half.Y, 3.6),
                Piece == EWorkshopPiece::Bench ? ChainColors[2].Get() : BuildMetal.Get());
            break;
        }
    }
    Body->SetWorldTransform(Pose, false, nullptr, ETeleportType::TeleportPhysics);
    BuildObjects.Add({Body, Hinge, Pose, Piece, false, Instance, uint8(Color), Pose});
}

void UChildlikeToyScene::SyncBuiltDominoes()
{
    const FVector Scale = BuildHalfExtent(EWorkshopPiece::Domino) * 0.02;
    for (FBuiltObject& Object : BuildObjects)
    {
        if (Object.Instance == INDEX_NONE)
        {
            continue;
        }
        const FTransform Pose = Object.Body->GetComponentTransform();
        if (!Pose.EqualsNoScale(Object.DrawnPose, 0.001))
        {
            BuildTileMeshes[Object.Color]->UpdateInstanceTransform(Object.Instance,
                FTransform(Pose.GetRotation(), Pose.GetLocation(), Scale), true, false, true);
            Object.DrawnPose = Pose;
        }
    }
}

bool UChildlikeToyScene::UndoBuild()
{
    if (BuildGroups.IsEmpty())
    {
        return false;
    }
    const int32 Count = BuildGroups.Pop(EAllowShrinking::No);
    for (int32 Remaining = Count; Remaining > 0; --Remaining)
    {
        FBuiltObject Object = BuildObjects.Pop(EAllowShrinking::No);
        BuildDominoCount -= int32(Object.Piece == EWorkshopPiece::Domino);
        if (Object.Hinge)
        {
            Object.Hinge->BreakConstraint();
            Object.Hinge->DestroyComponent();
        }
        if (Object.Instance != INDEX_NONE)
        {
            BuildTileMeshes[Object.Color]->RemoveInstance(Object.Instance);
        }
        TArray<USceneComponent*> Meshes;
        Object.Body->GetChildrenComponents(true, Meshes);
        for (USceneComponent* Mesh : Meshes)
        {
            Mesh->DestroyComponent();
        }
        Object.Body->DestroyComponent();
    }
    return true;
}

void UChildlikeToyScene::SetBuildPhysics(bool bEnabled)
{
    bBuildPhysicsEnabled = bEnabled;
    for (FBuiltObject& Object : BuildObjects)
    {
        const bool bDomino = Object.Piece == EWorkshopPiece::Domino;
        if (!bDomino && Object.Piece != EWorkshopPiece::Marble)
        {
            continue;
        }
        if (Object.Hinge)
        {
            Object.Hinge->BreakConstraint();
        }
        UPrimitiveComponent* Body = Object.Body;
        Body->SetSimulatePhysics(false);
        Body->AttachToComponent(SceneRoot, FAttachmentTransformRules::KeepWorldTransform);
        Body->SetWorldTransform(Object.Rest, false, nullptr, ETeleportType::TeleportPhysics);
        Object.bStarted = false;
        if (bEnabled && bDomino)
        {
            if (!Object.Hinge)
            {
                Object.Hinge = MakeTileHinge();
            }
            Body->SetSimulatePhysics(true);
            Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
            Body->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
            AttachTileHinge(*Object.Hinge, *Body, Object.Rest, BuildHalfExtent(Object.Piece).Z);
        }
    }
    SyncBuiltDominoes();
}

int32 UChildlikeToyScene::FindBuildTestPiece(const UPrimitiveComponent* Component) const
{
    return BuildObjects.IndexOfByPredicate([Component](const FBuiltObject& Object)
    {
        return Object.Body == Component && !Object.bStarted
            && (Object.Piece == EWorkshopPiece::Domino || Object.Piece == EWorkshopPiece::Marble);
    });
}

EWorkshopPiece UChildlikeToyScene::GetBuiltPieceType(int32 Index) const
{
    return BuildObjects.IsValidIndex(Index) ? BuildObjects[Index].Piece : EWorkshopPiece::None;
}

FTransform UChildlikeToyScene::GetBuiltPose(int32 Index) const
{
    return BuildObjects[Index].Body->GetComponentTransform();
}

bool UChildlikeToyScene::StartBuildRun(int32 Index)
{
    if (!BuildObjects.IsValidIndex(Index))
    {
        return false;
    }
    FBuiltObject& Object = BuildObjects[Index];
    if (Object.bStarted || (Object.Piece != EWorkshopPiece::Domino && Object.Piece != EWorkshopPiece::Marble))
    {
        return false;
    }
    Object.bStarted = true;
    if (Object.Piece == EWorkshopPiece::Marble)
    {
        Object.Body->SetSimulatePhysics(true);
        Object.Body->SetPhysicsLinearVelocity(Object.Rest.GetRotation().GetForwardVector() * 23.0);
        Object.Body->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
    }
    else if (Object.Body->IsSimulatingPhysics())
    {
        Object.Body->AddImpulseAtLocation(Object.Rest.GetRotation().GetForwardVector() * 1.75,
            Object.Body->GetComponentLocation() + FVector(0, 0, 2.6));
    }
    return true;
}

bool UChildlikeToyScene::HasBuildStarter() const
{
    return BuildObjects.ContainsByPredicate([](const FBuiltObject& Object)
    {
        return Object.Piece == EWorkshopPiece::Domino || Object.Piece == EWorkshopPiece::Marble;
    });
}

int32 UChildlikeToyScene::ReadBuildRun(bool& bMoving) const
{
    int32 Fallen = 0;
    bMoving = false;
    for (const FBuiltObject& Object : BuildObjects)
    {
        Fallen += Object.Piece == EWorkshopPiece::Domino && Object.Body->GetUpVector().Z < 0.90;
        bMoving = bMoving || (Object.Body->IsSimulatingPhysics()
            && (Object.Body->GetPhysicsLinearVelocity().SizeSquared() > FMath::Square(2.0)
                || Object.Body->GetPhysicsAngularVelocityInRadians().SizeSquared() > FMath::Square(0.27)));
    }
    return Fallen;
}
