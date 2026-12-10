#include "ToyScene.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Font.h"
#include "Materials/MaterialInterface.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "ProceduralMeshComponent.h"

namespace
{
const FVector LaunchButton(78.0, 121.0, 44.0);
constexpr int32 EchoTiles = 1500;
constexpr double EchoTrackY = 140.0;
constexpr double TileCenterHeight = 5.37;
constexpr int32 ActiveTilesAhead = 36;
constexpr int32 ActiveTilesBehind = 16;

FTransform EchoTilePose(int32 Index)
{
    constexpr double TrackStart = 205.1;
    constexpr double Left = 265.0;
    constexpr double Right = 514.0;
    constexpr double Radius = 7.85;
    constexpr double Approach = Left - TrackStart;
    constexpr double Straight = Right - Left;
    constexpr double Segment = Straight + UE_PI * Radius;
    const double Distance = Index * 3.52;
    if (Distance < Approach)
    {
        return FTransform(FRotator::ZeroRotator, FVector(TrackStart + Distance, EchoTrackY, TileCenterHeight));
    }
    const double InRoom = Distance - Approach;
    const int32 Row = FMath::FloorToInt(InRoom / Segment);
    const double Along = InRoom - Row * Segment;
    const double RowY = EchoTrackY - 2.0 * Radius * Row;
    const bool bForward = Row % 2 == 0;
    const double RowStart = bForward ? Left : Right;
    const double RowEnd = bForward ? Right : Left;
    const double Direction = bForward ? 1.0 : -1.0;
    if (Along <= Straight)
    {
        return FTransform(FRotator(0, bForward ? 0.0 : 180.0, 0),
            FVector(RowStart + Direction * Along, RowY, TileCenterHeight));
    }
    const double Angle = (Along - Straight) / Radius;
    const double Yaw = bForward ? -FMath::RadiansToDegrees(Angle) : FMath::RadiansToDegrees(Angle) - 180.0;
    return FTransform(FRotator(0, Yaw, 0),
        FVector(RowEnd + Direction * Radius * FMath::Sin(Angle),
            RowY - Radius * (1.0 - FMath::Cos(Angle)), TileCenterHeight));
}
}

const TCHAR* UChildlikeToyScene::GetShowcaseName(EShowcaseLayout Layout)
{
    switch (Layout)
    {
    case EShowcaseLayout::Waves: return TEXT("万牌潮汐");
    case EShowcaseLayout::Stars: return TEXT("星轨宅邸");
    case EShowcaseLayout::Festival: return TEXT("万彩跃迁");
    default: return TEXT("回声工坊");
    }
}

FVector UChildlikeToyScene::GetShowcaseButtonLocation() const
{
    return LaunchButton;
}

FVector UChildlikeToyScene::GetShowcaseBellLocation() const
{
    if (ShowcaseTracks.IsEmpty())
    {
        return FVector::ZeroVector;
    }
    const int32 Index = ShowcaseTracks.IsValidIndex(ShowcaseLastBell) ? ShowcaseLastBell : 0;
    return ShowcaseTracks[Index].Bell->GetComponentLocation();
}

void UChildlikeToyScene::OpenShowcase(EShowcaseLayout Layout)
{
    if (ShowcaseStage != EShowcaseStage::Closed)
    {
        return;
    }

    ShowBuildRooms(false);
    Swap(BuildObjects, ParkedBuildObjects);
    Swap(BuildGroups, ParkedBuildGroups);
    Swap(BuildDominoCount, ParkedBuildDominoCount);

    ShowcaseLayout = Layout;
    bManualRelays = false;
    if (Layout == EShowcaseLayout::Echo)
    {
        ShowBuildRooms(true);
        for (UInstancedStaticMeshComponent* Meshes : BuildTileMeshes)
        {
            if (Meshes)
            {
                Meshes->SetHiddenInGame(true);
            }
        }
        for (int32 Index = BuildRoomCabinetStart; Index < BuildRoomShell.Num(); ++Index)
        {
            BuildRoomShell[Index]->SetHiddenInGame(true);
            BuildRoomShell[Index]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }
    }
    else if (!BuildGhost)
    {
        BuildRooms();
        SetBuildRoomVisibility(false);
        PreviewBuildPiece(EWorkshopPiece::None, nullptr);
    }

    ShowcaseRoot = Pivot(FVector::ZeroVector, SceneRoot);
    ShowcaseEnamel = Surface(FColor(32, 90, 86), 0.32f);
    ShowcaseGold = Surface(FColor(239, 181, 99), 0.26f, 0.45f);
    ShowcaseTiles.Reserve(Layout == EShowcaseLayout::Echo ? EchoTiles
        : Layout == EShowcaseLayout::Festival ? FestivalDominoCount : HouseDominoCount);
    if (Layout == EShowcaseLayout::Echo)
    {
        BuildEchoShowcase();
    }
    else
    {
        BuildHouseShowcase();
    }

    UMaterialInterface* Dark = Surface(FColor(54, 62, 60), 0.38f, 0.32f);
    UMaterialInterface* Porcelain = Surface(FColor(241, 232, 211), 0.28f);
    const FRotator AlongTrack(90, 0, 0);
    Cylinder(ShowcaseRoot, LaunchButton + FVector(2, 0, -42.75), 7.8f, 2.5f, BuildWood);
    Cylinder(ShowcaseRoot, LaunchButton + FVector(2, 0, -21.5), 1.25f, 41.0f, Dark);
    Cylinder(ShowcaseRoot, LaunchButton + FVector(2.2, 0, 0), 5.8f, 3.5f, ShowcaseEnamel, AlongTrack);
    Cylinder(ShowcaseRoot, LaunchButton + FVector(0.1, 0, 0), 4.92f, 0.94f, ShowcaseGold, AlongTrack);
    ShowcaseButton = Cylinder(ShowcaseRoot, LaunchButton - FVector(0.83, 0, 0), 4.0f, 1.18f, Porcelain, AlongTrack);
    MakeShowcasePlaque(LaunchButton + FVector(1.9, 0, -10), FVector2D(20, 6.9), FRotator(0, 180, 0), TEXT("启动"));
    BuildShowcaseTileMeshes();
    ResetShowcase();
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SHOWCASE OPEN %d TILES LAYOUT %d TRACKS %d"), GetShowcaseTileCount(),
        int32(Layout), ShowcaseTracks.Num());
}

void UChildlikeToyScene::BuildEchoShowcase()
{
    TArray<FTransform> Poses;
    TArray<uint8> Colors;
    for (int32 Index = 0; Index < EchoTiles; ++Index)
    {
        const FTransform Pose = EchoTilePose(Index);
        const FVector Point = Pose.GetLocation();
        const double Wave = Point.X - 213.0 - 47.0 * FMath::Cos(UE_PI * (EchoTrackY - Point.Y) / 155.0);
        const uint8 Palette[] = {5, 2, 1, 2, 4, 0};
        Poses.Add(Pose);
        Colors.Add(Index < 17 ? 4 : Palette[FMath::Max(0, FMath::FloorToInt(Wave / 43.0)) % UE_ARRAY_COUNT(Palette)]);
    }
    AddShowcaseTrack(Poses, Colors, 1, EShowcaseTrigger::Ball);
    MakeShowcasePlaque(FVector(225, 93, 186), FVector2D(73, 13), FRotator(0, 180, 0), GetShowcaseName(ShowcaseLayout));
    MakeShowcasePlaque(FVector(539, -112, 114), FVector2D(68, 15), FRotator(0, 180, 0), TEXT("终点铃"));
    for (double Height : {49.0, 82.5})
    {
        Box(ShowcaseRoot, FVector(531.0, -100, Height), FVector(24.7, 71.0, 2.35), BuildWood);
        for (int32 Index = 0; Index < 3; ++Index)
        {
            const float Tall = 11.1f + 3.1f * Index;
            const FVector Base(532.0, -124 + 15.0 * Index, Height + 1.2);
            Cylinder(ShowcaseRoot, Base + FVector(0, 0, Tall * 0.5), 2.8f + 0.44f * Index, Tall,
                Index % 2 == 0 ? ShowcaseGold.Get() : ShowcaseEnamel.Get());
        }
    }
}

void UChildlikeToyScene::AddShowcaseTrack(TConstArrayView<FTransform> Poses, TConstArrayView<uint8> Colors,
    int32 Room, EShowcaseTrigger Trigger, int32 RelayTile, int32 RelaySource)
{
    FShowcaseTrack& Track = ShowcaseTracks.AddDefaulted_GetRef();
    Track.First = ShowcaseTiles.Num();
    Track.Count = Poses.Num();
    Track.Room = Room;
    Track.Trigger = Trigger;
    Track.RelayTile = RelayTile;
    Track.RelaySource = RelaySource;
    for (int32 Index = 0; Index < Poses.Num(); ++Index)
    {
        ShowcaseTiles.Add({Poses[Index], Poses[Index], INDEX_NONE, Colors[Index]});
    }
    if (Track.First == 0)
    {
        ShowcaseDoorTile = Poses.IndexOfByPredicate([](const FTransform& Pose)
        {
            return Pose.GetLocation().X > BuilderDoorX + 14.0;
        });
    }
    BuildShowcaseStarter(Track, Track.First == 0);
    BuildShowcaseBell(Track);
}

void UChildlikeToyScene::MakeShowcasePlaque(FVector Center, FVector2D Size, FRotator Facing, const TCHAR* Caption,
                                           USceneComponent* Parent, UMaterialInterface* Enamel, UMaterialInterface* Gold)
{
    USceneComponent* PivotPoint = Pivot(Center, Parent ? Parent : ShowcaseRoot.Get());
    PivotPoint->SetRelativeRotation(Facing);
    Box(PivotPoint, FVector::ZeroVector, FVector(2.0, Size.X, Size.Y), BuildWood);
    Box(PivotPoint, FVector(1.04, 0, 0), FVector(0.11, Size.X - 1.0, Size.Y - 1.0), Enamel ? Enamel : ShowcaseEnamel.Get());
    Box(PivotPoint, FVector(1.14, 0, Size.Y * 0.5 - 1.45), FVector(0.07, Size.X - 3.1, 0.28), Gold ? Gold : ShowcaseGold.Get());
    auto* Text = NewObject<UTextRenderComponent>(GetOwner());
    Text->SetupAttachment(PivotPoint);
    Text->SetRelativeLocation(FVector(1.2, 0, 0));
    Text->SetHorizontalAlignment(EHTA_Center);
    Text->SetVerticalAlignment(EVRTA_TextCenter);
    Text->SetWorldSize(Size.Y * 0.51);
    Text->SetTextRenderColor(FColor(251, 233, 193));
    Text->SetCastShadow(false);
    if (UFont* Font = LoadObject<UFont>(nullptr, TEXT("/Game/Fonts/WorkshopChinese.WorkshopChinese")))
    {
        Text->SetFont(Font);
    }
    Text->SetText(FText::FromString(Caption));
    Text->RegisterComponent();
}

void UChildlikeToyScene::BuildShowcaseStarter(FShowcaseTrack& Track, bool bLongRamp)
{
    const FTransform Pose = ShowcaseTiles[Track.First].Rest;
    const FTransform Base(Pose.GetRotation(), Pose.GetLocation() - FVector(0, 0, TileCenterHeight));
    if (Track.Trigger == EShowcaseTrigger::Ball)
    {
        auto Ramp = [&](double X, double Z, double Slope)
        {
            const FTransform RampPose(FRotator(Slope, Pose.Rotator().Yaw, 0), Base.TransformPosition(FVector(X, 0, Z)));
            SpawnBuildPiece(EWorkshopPiece::Board, RampPose, 0);
            USceneComponent* Board = BuildObjects.Last().Body;
            for (double Side : {-1.0, 1.0})
            {
                Box(Board, FVector(0, Side * 6.20, 1.99), FVector(61.92, 0.76, 1.92), BuildWood, true);
                Box(Board, FVector(0, Side * 6.20, 2.96), FVector(61.8, 0.40, 0.11), ShowcaseGold)->SetCastShadow(false);
            }
            for (double Offset : {-21.5, 17.5})
            {
                const FVector Foot = RampPose.TransformPosition(FVector(Offset, 0, -1.13));
                Box(ShowcaseRoot, FVector(Foot.X, Foot.Y, Foot.Z * 0.5), FVector(9.5, 9.5, Foot.Z), BuildWood);
            }
            return RampPose;
        };
        const FTransform Upper = bLongRamp ? Ramp(-95.1, 29.6, -20.0) : Ramp(-36.5, 9.70, -16.0);
        if (bLongRamp)
        {
            Ramp(-35.76, 9.45, -16.0);
        }
        Track.Starter = BuildObjects.Num();
        SpawnBuildPiece(EWorkshopPiece::Marble,
            FTransform(Upper.GetRotation(), Upper.TransformPosition(FVector(-25.5, 0, 3.57))), 0);
        return;
    }

    const bool bPendulum = Track.Trigger == EShowcaseTrigger::Pendulum;
    const FVector LocalCenter = bPendulum ? FVector(-19, 0, 13.2) : FVector(-13, 0, 2.42);
    const FTransform Rest(Pose.GetRotation(), Base.TransformPosition(LocalCenter));
    UBoxComponent* Body = CollisionBox(Rest.GetLocation(), bPendulum ? FVector(2.8) : FVector(3.3, 2.2, 2.4));
    Body->SetWorldTransform(Rest);
    Body->SetMassOverrideInKg(NAME_None, bPendulum ? 0.155f : 0.105f);
    SetContactMaterial(Body, 0.22f, 0.13f);
    Track.Starter = BuildObjects.Num();
    BuildObjects.Add({Body, nullptr, Rest, EWorkshopPiece::None, false, INDEX_NONE, 0, Rest});
    if (bPendulum)
    {
        Track.Anchor = Base.TransformPosition(FVector(-3.65, 0, 21.3));
        Track.Pendulum = MakeTileHinge();
        const FVector Link = Base.InverseTransformPosition(Track.Anchor) - LocalCenter;
        Shape(BuildSphereMesh, Body, FVector::ZeroVector, FVector(5.6), ShowcaseGold);
        Cylinder(Body, Link * 0.5, 0.32f, Link.Size(), ShowcaseGold, FRotationMatrix::MakeFromZ(Link).Rotator());
        for (double Side : {-1.0, 1.0})
        {
            const FVector Leg = Base.TransformPosition(FVector(-3.65, 8 * Side, 11));
            Box(ShowcaseRoot, Leg, FVector(1.8, 1.8, 22), BuildWood);
            Cylinder(ShowcaseRoot, Leg - FVector(0, 0, 10.3), 4.6f, 1.4f, ShowcaseEnamel);
        }
        Cylinder(ShowcaseRoot, Track.Anchor, 0.93f, 17.5f, ShowcaseGold,
            FRotationMatrix::MakeFromZ(Pose.GetRotation().GetRightVector()).Rotator());
    }
    else
    {
        Box(Body, FVector::ZeroVector, FVector(6.6, 4.4, 4.8), ShowcaseEnamel);
        Box(Body, FVector(2.95, 0, 0), FVector(0.85, 4.6, 3.9), ShowcaseGold);
        for (double Side : {-1.0, 1.0})
        {
            auto* Guide = Box(ShowcaseRoot, Base.TransformPosition(FVector(-16, 4.45 * Side, 0.35)),
                FVector(26, 0.86, 0.7), BuildWood);
            Guide->SetRelativeRotation(Pose.Rotator());
        }
    }
}

void UChildlikeToyScene::BuildShowcaseBell(FShowcaseTrack& Track)
{
    const FTransform Last = ShowcaseTiles[Track.First + Track.Count - 1].Rest;
    const FVector Base = Last.GetLocation() - FVector(0, 0, TileCenterHeight);
    const FVector Heading = Last.GetRotation().GetForwardVector();
    const FVector Mount = Base + Heading * 14.8;
    Cylinder(ShowcaseRoot, Mount + FVector(0, 0, 0.76), 8.3f, 1.48f, BuildWood);
    Cylinder(ShowcaseRoot, Mount + FVector(0, 0, 2.28), 6.65f, 1.57f, ShowcaseEnamel);
    Track.Dome = Pivot(Mount + FVector(0, 0, 3.17), ShowcaseRoot);
    const FVector2D Profile[] = {{0.0, 0.0}, {6.07, 0.0}, {6.36, 0.16}, {6.35, 0.38},
        {5.93, 0.62}, {5.65, 1.46}, {4.90, 2.66}, {3.73, 3.77}, {2.17, 4.56}, {0.84, 4.92}, {0.0, 4.96}};
    Lathe(Track.Dome, FVector::ZeroVector, Profile, ShowcaseGold);
    Cylinder(Track.Dome, FVector(0, 0, 5.19), 1.27f, 0.82f, ShowcaseEnamel);
    Cylinder(Track.Dome, FVector(0, 0, 5.83), 1.10f, 0.54f, ShowcaseGold);
    Track.Bell = CollisionBox(Base + Heading * 7.05 + FVector(0, 0, 2.15), FVector(0.98, 2.07, 1.35));
    Track.Bell->AttachToComponent(ShowcaseRoot, FAttachmentTransformRules::KeepWorldTransform);
    Track.Bell->SetWorldRotation(Last.Rotator());
    Box(Track.Bell, FVector::ZeroVector, FVector(1.95, 4.13, 2.69), ShowcaseGold);
    Box(ShowcaseRoot, Mount - Heading * 4.95 + FVector(0, 0, 2.40), FVector(5.9, 1.4, 0.7), ShowcaseEnamel)
        ->SetRelativeRotation(Last.Rotator());
}

void UChildlikeToyScene::BuildShowcaseTileMeshes()
{
    const FVector Scale = BuildHalfExtent(EWorkshopPiece::Domino) * 0.02;
    for (FShowcaseTrack& Track : ShowcaseTracks)
    {
        TArray<FTransform> Poses[UE_ARRAY_COUNT(Track.TileMeshes)];
        for (int32 Index = Track.First; Index < Track.First + Track.Count; ++Index)
        {
            FShowcaseTile& Tile = ShowcaseTiles[Index];
            Tile.Instance = Poses[Tile.Color].Num();
            Poses[Tile.Color].Emplace(Tile.Rest.GetRotation(), Tile.Rest.GetLocation(), Scale);
        }
        for (int32 Color = 0; Color < UE_ARRAY_COUNT(Track.TileMeshes); ++Color)
        {
            if (!Poses[Color].IsEmpty())
            {
                UInstancedStaticMeshComponent* Meshes = MakeDominoMeshGroup(ShowcaseRoot, Color);
                Meshes->AddInstances(Poses[Color], false, false, false);
                Meshes->RegisterComponent();
                Track.TileMeshes[Color] = Meshes;
            }
        }
    }
}

void UChildlikeToyScene::ActivateShowcaseTiles(FShowcaseTrack& Track)
{
    const int32 Needed = FMath::Min(Track.Count, Track.Fallen + ActiveTilesAhead);
    for (; Track.ActiveEnd < Needed; ++Track.ActiveEnd)
    {
        FShowcaseTile& Tile = ShowcaseTiles[Track.First + Track.ActiveEnd];
        if (IdleShowcaseBodies.IsEmpty())
        {
            Tile.Body = MakeBuildDomino(Tile.Rest.GetLocation());
            Tile.Hinge = MakeTileHinge();
        }
        else
        {
            const FShowcaseBody Slot = IdleShowcaseBodies.Pop(EAllowShrinking::No);
            Tile.Body = Slot.Body;
            Tile.Hinge = Slot.Hinge;
        }
        Tile.Body->SetWorldTransform(Tile.Rest, false, nullptr, ETeleportType::TeleportPhysics);
        Tile.Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        const bool bLast = Track.ActiveEnd == Track.Count - 1;
        Tile.Body->SetNotifyRigidBodyCollision(bLast);
        if (bLast)
        {
            Tile.Body->OnComponentHit.AddDynamic(this, &UChildlikeToyScene::OnShowcaseBellHit);
        }
        Tile.Body->SetSimulatePhysics(true);
        Tile.Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Tile.Body->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
        AttachTileHinge(*Tile.Hinge, *Tile.Body, Tile.Rest, BuildHalfExtent(EWorkshopPiece::Domino).Z);
    }
}

void UChildlikeToyScene::ReleaseShowcaseTile(int32 Index)
{
    FShowcaseTile& Tile = ShowcaseTiles[Index];
    Tile.Hinge->BreakConstraint();
    Tile.Body->OnComponentHit.RemoveDynamic(this, &UChildlikeToyScene::OnShowcaseBellHit);
    Tile.Body->SetSimulatePhysics(false);
    Tile.Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Tile.Body->AttachToComponent(SceneRoot, FAttachmentTransformRules::KeepWorldTransform);
    IdleShowcaseBodies.Add({Tile.Body, Tile.Hinge});
    Tile.Body = nullptr;
    Tile.Hinge = nullptr;
}

void UChildlikeToyScene::SyncShowcaseTiles(const FShowcaseTrack& Track)
{
    const FVector Scale = BuildHalfExtent(EWorkshopPiece::Domino) * 0.02;
    for (int32 Index = Track.ActiveBegin; Index < Track.ActiveEnd; ++Index)
    {
        FShowcaseTile& Tile = ShowcaseTiles[Track.First + Index];
        const FTransform Pose = Tile.Body->GetComponentTransform();
        if (!Pose.EqualsNoScale(Tile.DrawnPose, 0.001))
        {
            Track.TileMeshes[Tile.Color]->UpdateInstanceTransform(Tile.Instance,
                FTransform(Pose.GetRotation(), Pose.GetLocation(), Scale), false, false, true);
            Tile.DrawnPose = Pose;
        }
    }
}

void UChildlikeToyScene::RestoreShowcaseTiles()
{
    const FVector Scale = BuildHalfExtent(EWorkshopPiece::Domino) * 0.02;
    for (FShowcaseTrack& Track : ShowcaseTracks)
    {
        for (; Track.ActiveBegin < Track.ActiveEnd; ++Track.ActiveBegin)
        {
            ReleaseShowcaseTile(Track.First + Track.ActiveBegin);
        }
        Track.Fallen = Track.ActiveBegin = Track.ActiveEnd = 0;
        Track.LastProgress = Track.BellTime = 0.0f;
        Track.LastAutoNudgedTile = INDEX_NONE;
        Track.AutoNudgeAttempts = 0;
        Track.bRunning = Track.bRung = Track.bArmed = Track.bStalled = false;
        Track.Dome->SetRelativeRotation(FRotator::ZeroRotator);
        if (Track.RelayArm)
        {
            Track.RelayArm->SetRelativeRotation(FRotator::ZeroRotator);
        }
        if (Track.Pendulum)
        {
            Track.Pendulum->BreakConstraint();
        }
        FBuiltObject& Starter = BuildObjects[Track.Starter];
        Starter.Body->SetSimulatePhysics(false);
        Starter.Body->AttachToComponent(SceneRoot, FAttachmentTransformRules::KeepWorldTransform);
        Starter.Body->SetWorldTransform(Starter.Rest, false, nullptr, ETeleportType::TeleportPhysics);
        Starter.bStarted = false;
        for (int32 Index = Track.First; Index < Track.First + Track.Count; ++Index)
        {
            FShowcaseTile& Tile = ShowcaseTiles[Index];
            Tile.bHasFallen = false;
            if (!Tile.DrawnPose.EqualsNoScale(Tile.Rest, 0.001))
            {
                Track.TileMeshes[Tile.Color]->UpdateInstanceTransform(Tile.Instance,
                    FTransform(Tile.Rest.GetRotation(), Tile.Rest.GetLocation(), Scale), false, false, true);
                Tile.DrawnPose = Tile.Rest;
            }
        }
    }
}

void UChildlikeToyScene::CloseShowcase()
{
    if (ShowcaseStage == EShowcaseStage::Closed)
    {
        return;
    }
    ShowcaseStage = EShowcaseStage::Closed;
    for (FShowcaseTrack& Track : ShowcaseTracks)
    {
        for (; Track.ActiveBegin < Track.ActiveEnd; ++Track.ActiveBegin)
        {
            ReleaseShowcaseTile(Track.First + Track.ActiveBegin);
        }
        if (Track.Pendulum)
        {
            Track.Pendulum->DestroyComponent();
        }
    }
    for (const FShowcaseBody& Slot : IdleShowcaseBodies)
    {
        Slot.Hinge->DestroyComponent();
        Slot.Body->DestroyComponent();
    }
    IdleShowcaseBodies.Reset();
    ShowcaseTracks.Reset();
    ShowcaseTiles.Reset();
    ShowcaseFallen = 0;

    ShowBuildRooms(false);
    BuildGroups.Add(BuildObjects.Num());
    UndoBuild();
    TArray<USceneComponent*> SetPieces;
    ShowcaseRoot->GetChildrenComponents(true, SetPieces);
    for (int32 Index = SetPieces.Num() - 1; Index >= 0; --Index)
    {
        SetPieces[Index]->DestroyComponent();
    }
    ShowcaseRoot->DestroyComponent();
    ShowcaseRoot = nullptr;
    ShowcaseButton = nullptr;
    ShowcaseEnamel = nullptr;
    ShowcaseGold = nullptr;
    Swap(BuildObjects, ParkedBuildObjects);
    Swap(BuildGroups, ParkedBuildGroups);
    Swap(BuildDominoCount, ParkedBuildDominoCount);
}

void UChildlikeToyScene::ResetShowcase()
{
    RestoreShowcaseTiles();
    ShowcaseStage = EShowcaseStage::Ready;
    ShowcaseTime = 0.0f;
    ShowcaseFallen = 0;
    ShowcaseLastBell = INDEX_NONE;
    ShowcaseButton->SetRelativeLocation(LaunchButton - FVector(0.83, 0, 0));
}

void UChildlikeToyScene::StartShowcaseTrack(FShowcaseTrack& Track)
{
    Track.bArmed = false;
    Track.bRunning = true;
    Track.bStalled = false;
    Track.LastProgress = ShowcaseTime;
    ActivateShowcaseTiles(Track);
    if (Track.Trigger == EShowcaseTrigger::Ball)
    {
        StartBuildRun(Track.Starter);
    }
    else
    {
        FBuiltObject& Starter = BuildObjects[Track.Starter];
        Starter.Body->SetSimulatePhysics(true);
        Starter.Body->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
        if (Track.Pendulum)
        {
            Starter.Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
            Track.Pendulum->SetWorldLocationAndRotation(Track.Anchor,
                FRotationMatrix::MakeFromX(Starter.Rest.GetRotation().GetRightVector()).ToQuat());
            Track.Pendulum->SetConstrainedComponents(Starter.Body, NAME_None, nullptr, NAME_None);
            Starter.Body->WakeRigidBody();
        }
        else
        {
            Starter.Body->SetPhysicsLinearVelocity(Starter.Rest.GetRotation().GetForwardVector() * 155.0);
        }
    }
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SHOWCASE LAUNCH ROOM %d TRIGGER %d"), Track.Room, int32(Track.Trigger));
}

bool UChildlikeToyScene::LaunchShowcase()
{
    if (ShowcaseStage != EShowcaseStage::Ready)
    {
        return false;
    }
    ShowcaseStage = EShowcaseStage::Rolling;
    ShowcaseButton->SetRelativeLocation(LaunchButton - FVector(0.31, 0, 0));
    StartShowcaseTrack(ShowcaseTracks[0]);
    if (ShowcaseTracks[0].Trigger == EShowcaseTrigger::Ball)
    {
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SHOWCASE MARBLE RELEASED"));
    }
    return true;
}

void UChildlikeToyScene::ToggleShowcaseRelays()
{
    if (ShowcaseStage == EShowcaseStage::Ready && ShowcaseTracks.Num() > 1)
    {
        bManualRelays = !bManualRelays;
    }
}

int32 UChildlikeToyScene::GetShowcaseArmedRoom() const
{
    for (const FShowcaseTrack& Track : ShowcaseTracks)
    {
        if (Track.bArmed)
        {
            return Track.Room;
        }
    }
    return INDEX_NONE;
}

bool UChildlikeToyScene::ReleaseShowcaseRelay(int32 Room)
{
    if (ShowcaseStage != EShowcaseStage::AcrossDoor && ShowcaseStage != EShowcaseStage::Stalled)
    {
        return false;
    }
    for (FShowcaseTrack& Track : ShowcaseTracks)
    {
        if (Track.bArmed && Track.Room == Room)
        {
            StartShowcaseTrack(Track);
            return true;
        }
    }
    return false;
}

bool UChildlikeToyScene::GetShowcaseStall(int32& Room, int32& Tile) const
{
    const FShowcaseTrack* Track = ShowcaseTracks.FindByPredicate([](const FShowcaseTrack& Line) { return Line.bStalled; });
    if (!Track)
    {
        return false;
    }
    Room = Track->Room;
    Tile = FMath::Min(Track->Fallen + 1, Track->Count);
    return true;
}

bool UChildlikeToyScene::ContinueShowcase()
{
    FShowcaseTrack* Track = ShowcaseTracks.FindByPredicate([](const FShowcaseTrack& Line) { return Line.bStalled; });
    return Track && NudgeShowcaseTrack(*Track, Track->Fallen > 0);
}

bool UChildlikeToyScene::NudgeShowcaseTrack(FShowcaseTrack& Track, bool bClearFallen)
{
    const int32 Front = FMath::Min(Track.Fallen, Track.Count - 1);
    FShowcaseTile& Tile = ShowcaseTiles[Track.First + Front];
    if (!Tile.Body)
    {
        return false;
    }
    if (bClearFallen)
    {
        // Leave the settled shapes visible while clearing their sleeping collision bodies.
        SyncShowcaseTiles(Track);
        for (; Track.ActiveBegin < Front; ++Track.ActiveBegin)
        {
            ReleaseShowcaseTile(Track.First + Track.ActiveBegin);
        }
    }
    if (bClearFallen || Track.Fallen == Track.Count)
    {
        Tile.Hinge->BreakConstraint();
        Tile.Body->SetWorldTransform(Tile.Rest, false, nullptr, ETeleportType::TeleportPhysics);
        Tile.Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Tile.Body->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
        AttachTileHinge(*Tile.Hinge, *Tile.Body, Tile.Rest, BuildHalfExtent(EWorkshopPiece::Domino).Z);
        Tile.bHasFallen = false;
        if (Track.Fallen == Track.Count)
        {
            --Track.Fallen;
            --ShowcaseFallen;
        }
    }

    Track.bStalled = false;
    Track.LastProgress = ShowcaseTime;
    Tile.Body->WakeAllRigidBodies();
    // Start the push around the hinge even when a fallen neighbor pins the lower edge.
    const FVector HingeAxis = Tile.Rest.GetRotation().GetRightVector();
    Tile.Body->AddAngularImpulseInRadians(HingeAxis * (bClearFallen ? 4.5 : 3.0), NAME_None, true);
    Tile.Body->AddImpulseAtLocation(Tile.Rest.GetRotation().GetForwardVector() * 2.15,
        Tile.Body->GetComponentLocation() + FVector(0, 0, 3.0));
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SHOWCASE CONTINUED ROOM %d TILE %d"), Track.Room, Front + 1);
    return true;
}

void UChildlikeToyScene::UpdateShowcase(float Dt)
{
    if (ShowcaseStage != EShowcaseStage::Rolling && ShowcaseStage != EShowcaseStage::Tumbling
        && ShowcaseStage != EShowcaseStage::AcrossDoor && ShowcaseStage != EShowcaseStage::Rung && ShowcaseStage != EShowcaseStage::Stalled)
    {
        return;
    }
    if (ShowcaseStage != EShowcaseStage::Rung)
    {
        ShowcaseTime += Dt;
    }
    const int32 PreviousTotal = ShowcaseFallen;
    const bool bHouse = ShowcaseTracks.Num() > 1;
    bool bFinished = true;
    bool bStalled = false;
    for (FShowcaseTrack& Track : ShowcaseTracks)
    {
        if (!Track.bRunning && !Track.bArmed && Track.RelayTile != INDEX_NONE
            && ShowcaseTracks[Track.RelaySource].Fallen > Track.RelayTile)
        {
            Track.bArmed = true;
            if (Track.RelayArm)
            {
                Track.RelayArm->SetRelativeRotation(FRotator(0, 0, 24.0));
            }
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SHOWCASE RELAY ARMED ROOM %d"), Track.Room);
            if (!bManualRelays)
            {
                StartShowcaseTrack(Track);
            }
        }
        if (Track.bRunning)
        {
            const int32 Previous = Track.Fallen;
            // A tile can tip and rebound while an earlier tile still blocks the counted front.
            for (int32 Index = Track.Fallen; Index < Track.ActiveEnd; ++Index)
            {
                FShowcaseTile& Tile = ShowcaseTiles[Track.First + Index];
                Tile.bHasFallen |= Tile.Body->GetUpVector().Z < 0.90;
            }
            while (Track.Fallen < Track.ActiveEnd && ShowcaseTiles[Track.First + Track.Fallen].bHasFallen)
            {
                ++Track.Fallen;
            }
            ShowcaseFallen += Track.Fallen - Previous;
            if (Track.Fallen > Previous)
            {
                Track.LastProgress = ShowcaseTime;
                Track.bStalled = false;
            }
            const bool bFinishedTrack = Track.bRung && Track.Fallen == Track.Count;
            const int32 Front = FMath::Min(Track.Fallen, Track.Count - 1);
            if (Track.LastAutoNudgedTile != Front)
            {
                Track.LastAutoNudgedTile = Front;
                Track.AutoNudgeAttempts = 0;
            }
            if (!bFinishedTrack && !Track.bStalled && Track.Fallen > 0 && Track.AutoNudgeAttempts < 2
                && ShowcaseTime - Track.LastProgress >= 2.0f && NudgeShowcaseTrack(Track, Track.AutoNudgeAttempts > 0))
            {
                ++Track.AutoNudgeAttempts;
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SHOWCASE AUTO NUDGE ROOM %d TILE %d"), Track.Room, Front + 1);
            }
            if (!bFinishedTrack && !Track.bStalled && ShowcaseTime - Track.LastProgress >= 7.0f)
            {
                Track.bStalled = true;
                UE_LOG(LogTemp, Warning, TEXT("CHILDLIKE SHOWCASE STALLED ROOM %d TILE %d/%d STARTER %s"), Track.Room,
                    Track.Fallen, Track.Count, *BuildObjects[Track.Starter].Body->GetComponentLocation().ToCompactString());
            }
            SyncShowcaseTiles(Track);
            for (; Track.ActiveBegin < Track.Fallen - ActiveTilesBehind; ++Track.ActiveBegin)
            {
                ReleaseShowcaseTile(Track.First + Track.ActiveBegin);
            }
            ActivateShowcaseTiles(Track);
        }
        if (Track.bRung && Track.BellTime < 1.0f)
        {
            Track.BellTime += Dt;
            const float Angle = 8.5f * FMath::Sin(32.0f * Track.BellTime) * FMath::Exp(-6.4f * Track.BellTime);
            Track.Dome->SetRelativeRotation(FRotator(Angle, 0, 0));
        }
        Track.bStalled &= !Track.bRung || Track.Fallen < Track.Count;
        bStalled |= Track.bStalled;
        bFinished &= Track.bRung && Track.Fallen == Track.Count;
    }
    if (ShowcaseFallen / 100 != PreviousTotal / 100)
    {
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SHOWCASE PROGRESS %d/%d AT %.2f s"), ShowcaseFallen,
            GetShowcaseTileCount(), ShowcaseTime);
    }
    if (ShowcaseStage == EShowcaseStage::Rolling && ShowcaseFallen > 0)
    {
        ShowcaseStage = EShowcaseStage::Tumbling;
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SHOWCASE FIRST TILE TIPPED"));
    }
    if (ShowcaseStage == EShowcaseStage::Tumbling && ShowcaseTracks[0].Fallen > ShowcaseDoorTile)
    {
        ShowcaseStage = EShowcaseStage::AcrossDoor;
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SHOWCASE TILES CROSSED DOOR"));
    }
    if (bFinished && ShowcaseStage != EShowcaseStage::Rung)
    {
        ShowcaseStage = EShowcaseStage::Rung;
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SHOWCASE BELL STRUCK BY TILE %d AT %.2f s%s"), ShowcaseFallen,
            ShowcaseTime, bHouse ? TEXT(" IN THE WHOLE HOUSE") : TEXT(""));
    }
    else if (bStalled)
    {
        ShowcaseStage = EShowcaseStage::Stalled;
    }
    else if (ShowcaseStage == EShowcaseStage::Stalled)
    {
        const int32 Fallen = ShowcaseTracks[0].Fallen;
        ShowcaseStage = Fallen > ShowcaseDoorTile ? EShowcaseStage::AcrossDoor
            : Fallen > 0 ? EShowcaseStage::Tumbling : EShowcaseStage::Rolling;
    }
}

void UChildlikeToyScene::OnShowcaseBellHit(UPrimitiveComponent* Tile, AActor* OtherActor, UPrimitiveComponent* Other,
                                         FVector NormalImpulse, const FHitResult& Hit)
{
    for (int32 Index = 0; Index < ShowcaseTracks.Num(); ++Index)
    {
        FShowcaseTrack& Track = ShowcaseTracks[Index];
        if (Track.bRunning && !Track.bRung && Other == Track.Bell
            && Tile == ShowcaseTiles[Track.First + Track.Count - 1].Body)
        {
            Track.bRung = true;
            ShowcaseLastBell = Index;
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SHOWCASE ROOM BELL %d AT %.2f s"), Track.Room, ShowcaseTime);
            return;
        }
    }
}
