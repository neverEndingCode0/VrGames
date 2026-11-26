#include "ToyScene.h"

#include "Algo/AnyOf.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "ProceduralMeshComponent.h"

namespace
{
const FVector TileSize(1.25, 3.95, 8.6);
constexpr double BridgeClearance = 0.09;
constexpr double HingeHeight = 1.18;

void SetTilePose(UBoxComponent& Body, USceneComponent& Root, const FTransform& Pose)
{
    Body.SetSimulatePhysics(false);
    Body.AttachToComponent(&Root, FAttachmentTransformRules::KeepWorldTransform);
    Body.SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Body.SetWorldTransform(Pose, false, nullptr, ETeleportType::TeleportPhysics);
    Body.SetSimulatePhysics(true);
    Body.SetPhysicsLinearVelocity(FVector::ZeroVector);
    Body.SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
}

FVector SpareOnTable(double Height)
{
    return FVector(131, -13, Height + TileSize.Z * 0.5 + BridgeClearance);
}
}

void UChildlikeToyScene::BuildChain()
{
    const FColor Colors[] = {FColor(224, 81, 69), FColor(49, 150, 204), FColor(64, 184, 124),
        FColor(173, 103, 205), FColor(250, 196, 55), FColor(241, 133, 65)};
    for (int32 Color = 0; Color < UE_ARRAY_COUNT(Colors); ++Color)
    {
        ChainColors[Color] = Surface(Colors[Color], 0.44f, 0.0f, true);
    }
    UMaterialInterface* Inlay = Surface(FColor(243, 223, 181), 0.67f);
    UMaterialInterface* Brass = Surface(FColor(222, 165, 74), 0.34f, 0.58f);
    BridgeMarkerMaterial = Surface(FColor(218, 170, 86), 0.77f);
    BridgeHighlightMaterial = Surface(FColor(147, 244, 190), 0.73f);
    for (int32 Index = 0; Index < ChainTileCount; ++Index)
    {
        UBoxComponent* Tile = CollisionBox(FVector::ZeroVector, TileSize * 0.5);
        Tile->SetMassOverrideInKg(NAME_None, 0.023f);
        Tile->SetLinearDamping(0.12f);
        Tile->SetAngularDamping(0.08f);
        SetContactMaterial(Tile, 0.88f, 0.04f);
        Tile->SetNotifyRigidBodyCollision(true);
        Tile->OnComponentHit.AddDynamic(this, &UChildlikeToyScene::OnChainTileHit);
        ChainTiles[Index] = Tile;

        ChainHinges[Index] = MakeTileHinge();
        ChainPins[Index] = Cylinder(SceneRoot, FVector::ZeroVector, 0.41f, 4.85f, Brass);

        ChainFaces[Index] = Box(Tile, FVector::ZeroVector, TileSize, ChainColors[0]);
        Box(Tile, FVector(0, 0, 1.7), FVector(TileSize.X + 0.025, TileSize.Y + 0.025, 0.22), Inlay);
    }
    for (auto& Marker : BridgeMarkers)
    {
        Marker = Box(SceneRoot, FVector::ZeroVector, FVector(2.2, 4.25, 0.13), BridgeMarkerMaterial);
        Marker->SetCastShadow(false);
    }

    ChainBell = CollisionBox(FVector::ZeroVector, FVector(3.3, 3.3, 2.1));
    const FVector2D Dome[] = {{4.40, 0.02}, {4.46, 0.33}, {4.28, 0.62}, {3.95, 0.72},
        {3.73, 1.73}, {3.02, 2.54}, {2.12, 3.04}, {1.1, 3.30}, {0.0, 3.34}};
    Lathe(ChainBell, FVector(0, 0, -2.17), Dome, Brass);
    Cylinder(ChainBell, FVector(0, 0, 1.62), 0.72f, 0.92f, Brass);
    HideChain();
}

void UChildlikeToyScene::PinChainTile(int32 Index, const FTransform& Pose)
{
    UPhysicsConstraintComponent* Hinge = ChainHinges[Index];
    Hinge->BreakConstraint();
    SetTilePose(*ChainTiles[Index], *SceneRoot, Pose);
    AttachTileHinge(*Hinge, *ChainTiles[Index], Pose, TileSize.Z * 0.5);
    const FVector Axis = Pose.GetRotation().GetRightVector();
    const FVector PivotPoint = Pose.GetLocation() - FVector(0, 0, TileSize.Z * 0.5);
    ChainPins[Index]->SetWorldLocationAndRotation(PivotPoint, FRotationMatrix::MakeFromZ(Axis).ToQuat());
    ChainPins[Index]->SetHiddenInGame(false);
}

UPhysicsConstraintComponent* UChildlikeToyScene::MakeTileHinge()
{
    UPhysicsConstraintComponent* Hinge = NewObject<UPhysicsConstraintComponent>(GetOwner());
    Hinge->SetupAttachment(SceneRoot);
    Hinge->SetLinearXLimit(LCM_Locked, 0);
    Hinge->SetLinearYLimit(LCM_Locked, 0);
    Hinge->SetLinearZLimit(LCM_Locked, 0);
    Hinge->SetAngularSwing1Limit(ACM_Locked, 0);
    Hinge->SetAngularSwing2Limit(ACM_Locked, 0);
    Hinge->SetAngularTwistLimit(ACM_Free, 0);
    Hinge->RegisterComponent();
    return Hinge;
}

void UChildlikeToyScene::AttachTileHinge(UPhysicsConstraintComponent& Hinge, UPrimitiveComponent& Tile,
                                         const FTransform& Pose, double HalfHeight)
{
    const FVector Axis = Pose.GetRotation().GetRightVector();
    const FVector PivotPoint = Pose.GetLocation() - FVector(0, 0, HalfHeight);
    Hinge.SetWorldLocationAndRotation(PivotPoint, FRotationMatrix::MakeFromX(Axis).ToQuat());
    Hinge.SetConstrainedComponents(&Tile, NAME_None, nullptr, NAME_None);
    Tile.PutRigidBodyToSleep();
}

void UChildlikeToyScene::SetUpChain(int32 Layout)
{
    constexpr double Heading[ChainTileCount] = {81, 78, 75, 70, 63, 58, 55, 56, 63, 71, 79, 88, 97,
        106, 113, 116, 114, 109, 102, 96, 91, 87};
    const bool bSecond = Layout == 1;
    BridgeTile = bSecond ? 15 : 7;
    ChainContacts = 0;
    bBellRang = false;
    StageCarForTrial(bSecond, 60.0);

    FVector Here(CarLaneX + 1.6, bSecond ? 43.0 : -43.0, TableHeight + TileSize.Z * 0.5 + HingeHeight);
    for (int32 Index = 0; Index < ChainTileCount; ++Index)
    {
        const FRotator Rotation(0, bSecond ? -Heading[Index] : Heading[Index], 0);
        TilePoses[Index] = FTransform(Rotation, Here);
        // The two neighbors cannot touch through the empty slot.
        const bool bBridgeSpacing = Index == BridgeTile - 1 || Index == BridgeTile;
        const double Spacing = bBridgeSpacing ? 5.05 : Index >= ChainTileCount - 4 ? 2.86 : 3.44;
        Here += Rotation.Vector() * Spacing;
        ChainTiles[Index]->SetHiddenInGame(false, true);
        const int32 Color = Index == BridgeTile ? 4 : Index < 2 ? 0 : Index < 8 ? 1 : Index < 14 ? 2 : Index < 19 ? 3 : 5;
        ChainFaces[Index]->SetMaterial(0, ChainColors[Color]);
        if (Index != BridgeTile)
        {
            PinChainTile(Index, TilePoses[Index]);
        }
    }

    const FTransform Correct = TilePoses[BridgeTile];
    const FVector Side = Correct.GetRotation().GetRightVector();
    for (int32 Slot = 0; Slot < ChainSlotCount; ++Slot)
    {
        SlotPoses[Slot] = Correct;
        SlotPoses[Slot].AddToTranslation(Side * (Slot - int32(!bSecond)) * 7.1);
    }
    const FTransform& Last = TilePoses[ChainTileCount - 1];
    FVector Bell = Last.GetLocation() + Last.GetRotation().GetForwardVector() * 7.45;
    Bell.Z = TableHeight + 2.2;
    ChainBell->SetWorldLocation(Bell, false, nullptr, ETeleportType::TeleportPhysics);
    ChainBell->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    ChainBell->SetHiddenInGame(false, true);
    SetBridgeDown(INDEX_NONE);
}

void UChildlikeToyScene::HideChain()
{
    for (int32 Index = 0; Index < ChainTileCount; ++Index)
    {
        UBoxComponent* Tile = ChainTiles[Index];
        ChainHinges[Index]->BreakConstraint();
        ChainPins[Index]->SetHiddenInGame(true);
        Tile->SetSimulatePhysics(false);
        Tile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Tile->SetHiddenInGame(true, true);
    }
    for (UStaticMeshComponent* Marker : BridgeMarkers)
    {
        Marker->SetHiddenInGame(true);
    }
    ChainBell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ChainBell->SetHiddenInGame(true, true);
}

FTransform UChildlikeToyScene::GetBridgeSlot(int32 Slot) const
{
    return SlotPoses[Slot];
}

FVector UChildlikeToyScene::GetBridgeLocation() const
{
    return ChainTiles[BridgeTile]->GetComponentLocation();
}

void UChildlikeToyScene::HighlightBridgeSlot(int32 Slot)
{
    for (int32 Index = 0; Index < ChainSlotCount; ++Index)
    {
        UMaterialInterface* Material = Index == Slot ? BridgeHighlightMaterial.Get() : BridgeMarkerMaterial.Get();
        if (BridgeMarkers[Index]->GetMaterial(0) != Material)
        {
            BridgeMarkers[Index]->SetMaterial(0, Material);
        }
    }
}

void UChildlikeToyScene::GrabBridge(const FTransform& Grip)
{
    UBoxComponent* Tile = ChainTiles[BridgeTile];
    ChainHinges[BridgeTile]->BreakConstraint();
    ChainPins[BridgeTile]->SetHiddenInGame(true);
    Tile->SetSimulatePhysics(false);
    Tile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Tile->AttachToComponent(SceneRoot, FAttachmentTransformRules::KeepWorldTransform);
    BridgeToGrip = Tile->GetComponentTransform().GetRelativeTransform(Grip);
    for (UStaticMeshComponent* Marker : BridgeMarkers)
    {
        Marker->SetHiddenInGame(false);
    }
}

void UChildlikeToyScene::MoveBridge(const FTransform& Grip)
{
    ChainTiles[BridgeTile]->SetWorldTransform(BridgeToGrip * Grip, false, nullptr, ETeleportType::TeleportPhysics);
}

FTransform UChildlikeToyScene::GetGripForBridgeSlot(int32 Slot) const
{
    return BridgeToGrip.Inverse() * GetBridgeSlot(Slot);
}

void UChildlikeToyScene::SetBridgeDown(int32 Slot)
{
    if (Slot == INDEX_NONE)
    {
        ChainHinges[BridgeTile]->BreakConstraint();
        ChainPins[BridgeTile]->SetHiddenInGame(true);
        SetTilePose(*ChainTiles[BridgeTile], *SceneRoot, FTransform(FRotator(0, -12, 0), SpareOnTable(TableHeight)));
    }
    else
    {
        PinChainTile(BridgeTile, GetBridgeSlot(Slot));
    }
    for (int32 Index = 0; Index < ChainSlotCount; ++Index)
    {
        FVector Marker = SlotPoses[Index].GetLocation();
        Marker.Z = TableHeight + 0.09;
        BridgeMarkers[Index]->SetWorldLocationAndRotation(Marker, SlotPoses[Index].GetRotation());
        BridgeMarkers[Index]->SetHiddenInGame(Slot != INDEX_NONE);
    }
}

int32 UChildlikeToyScene::GetChainProgress() const
{
    int32 Count = 0;
    while (Count < ChainTileCount && (ChainContacts & (1u << Count)) != 0)
    {
        ++Count;
    }
    return Count;
}

FVector UChildlikeToyScene::GetBellLocation() const
{
    return ChainBell->GetComponentLocation();
}

void UChildlikeToyScene::OnChainTileHit(UPrimitiveComponent* Tile, AActor* OtherActor, UPrimitiveComponent* Other,
                                       FVector NormalImpulse, const FHitResult& Hit)
{
    if (NormalImpulse.SizeSquared() < 0.012 || !Other)
    {
        return;
    }
    if (Tile == ChainTiles[0] && (Other == CarBody || Other == CarRoof
        || Algo::AnyOf(Wheels, [Other](const auto& Wheel) { return Other == Wheel; })))
    {
        ChainContacts |= 1u;
    }
    if (Tile == ChainTiles[ChainTileCount - 1] && Other == ChainBell && Tile->GetUpVector().Z < 0.82)
    {
        bBellRang = true;
    }
    // Track contact through the whole row even if a struck tile slides upright again.
    for (int32 Index = 1; Index < ChainTileCount; ++Index)
    {
        if ((Tile == ChainTiles[Index] && Other == ChainTiles[Index - 1])
            || (Other == ChainTiles[Index] && Tile == ChainTiles[Index - 1]))
        {
            ChainContacts |= 1u << Index;
            break;
        }
    }
}

void UChildlikeToyScene::LogChainState() const
{
    for (int32 Index = 0; Index < ChainTileCount; ++Index)
    {
        const UBoxComponent& Tile = *ChainTiles[Index];
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE CHAIN TILE %d AT %s UP %.2f"), Index,
            *Tile.GetComponentLocation().ToCompactString(), Tile.GetUpVector().Z);
    }
}
