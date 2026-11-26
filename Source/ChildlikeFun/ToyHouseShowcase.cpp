#include "ToyScene.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
constexpr int32 HallTiles = 500;
constexpr int32 RoomTiles = (UChildlikeToyScene::HouseDominoCount - HallTiles) / 4;
constexpr int32 RaisedTiles = 375;
constexpr int32 FestivalRoomTiles = (UChildlikeToyScene::FestivalDominoCount - HallTiles) / 4 - RaisedTiles;
constexpr double TileSpacing = 3.52;
constexpr double RoomTileSpacing = 3.32;
constexpr double TileCenterZ = 5.37;
constexpr double HallY = 140.0;
constexpr double HallLeft = 70.0;
constexpr double HallRight = 210.0;
constexpr double HouseEnd = 2058.0;
constexpr double LobbyLeft = -184.0;
constexpr double LobbyBack = -176.0;
constexpr double RoomDepth = 708.0;
constexpr double RampX = -32.0;
constexpr double RampTop = 551.0;
constexpr double RampFoot = 255.0;
constexpr double CeilingHeight = 274.0;
constexpr double OpeningHeight = 202.0;
constexpr double CameraWallMargin = 50.0;
constexpr double DoorHalf = 49.0;
constexpr double MainStart = 205.1;

struct FHouseRoom
{
    const TCHAR* Name;
    double Left;
    double Right;
    double DoorX;
    double Side;
    double Lateral;
    FColor Color;
    FVector2D View;
};

const FHouseRoom Rooms[] = {
    {TEXT("画廊"), 252, 876, 334, -1,  1, FColor(209, 194, 176), FVector2D(320, -159)},
    {TEXT("餐厅"), 252, 876, 791,  1, -1, FColor(207, 177, 145), FVector2D(320, 438)},
    {TEXT("书房"), 900, 1524, 986, -1,  1, FColor(148, 170, 173), FVector2D(972, -160)},
    {TEXT("花房"), 900, 1524, 1440, 1, -1, FColor(162, 186, 156), FVector2D(972, 442)},
};

double RoomBoundary(const FHouseRoom& Room)
{
    return Room.Side < 0 ? HallLeft : HallRight;
}

FVector RoomPoint(const FHouseRoom& Room, FVector2D Local, double Height)
{
    return FVector(Room.DoorX + Local.X * Room.Lateral, RoomBoundary(Room) + Local.Y * Room.Side, Height);
}

double FurnitureHeight(int32 RoomIndex)
{
    return RoomIndex == 2 ? 49.0 : 71.0;
}

TArray<FVector2D> ZigzagWaypoints(bool bFestival)
{
    TArray<FVector2D> Path;
    constexpr double Pitch = 18.0;
    const int32 Rows = bFestival ? 29 : 25;
    Path.Emplace(0, 67);
    for (int32 Row = 0; Row < Rows; ++Row)
    {
        const double Edge = Row % 2 == 0 ? (bFestival ? 509.0 : 472.0) + 26 * FMath::Sin(Row * 0.32)
            : 64 + 17 * FMath::Sin(Row * 0.41);
        Path.Emplace(Row * Pitch, Edge);
        Path.Emplace((Row + 1) * Pitch, Edge);
    }
    Path.Emplace(Rows * Pitch, 83);
    return Path;
}

TArray<FVector2D> SpiralWaypoints(bool bFestival)
{
    TArray<FVector2D> Path = {{0, 67}};
    constexpr double Pitch = 18.5;
    for (int32 Turn = 0; Turn < (bFestival ? 15 : 12); ++Turn)
    {
        const double Inset = Turn * Pitch;
        const double Right = (bFestival ? 524 : 483) - Inset;
        const double Back = (bFestival ? 534 : 484) - Inset;
        const double Front = 67 + Inset;
        if (Right - Inset < 42 || Back - Front < 42)
        {
            break;
        }
        Path.Emplace(Inset, Back);
        Path.Emplace(Right, Back);
        Path.Emplace(Right, Front);
        Path.Emplace(Inset + Pitch, Front);
    }
    return Path;
}

TArray<FVector2D> RaisedWaypoints()
{
    TArray<FVector2D> Path = {{148.0, 577.0}};
    for (int32 Lane = 0; Lane < 10; ++Lane)
    {
        const double X = 148.0 - Lane * 18.0;
        const double End = Lane % 2 == 0 ? 658.0 : 577.0;
        Path.Emplace(X, End);
        Path.Emplace(X - 18.0, End);
    }
    Path.Emplace(RampX, 224.0);
    return Path;
}

TArray<FVector2D> RoundCorners(TConstArrayView<FVector2D> Corners)
{
    TArray<FVector2D> Path = {Corners[0]};
    constexpr double Radius = 8.85;
    for (int32 Index = 1; Index + 1 < Corners.Num(); ++Index)
    {
        const FVector2D Incoming = (Corners[Index] - Corners[Index - 1]).GetSafeNormal();
        const FVector2D Outgoing = (Corners[Index + 1] - Corners[Index]).GetSafeNormal();
        const FVector2D Begin = Corners[Index] - Incoming * Radius;
        const FVector2D Center = Begin + Outgoing * Radius;
        for (int32 Step = 0; Step <= 12; ++Step)
        {
            const double Angle = UE_HALF_PI * Step / 12.0;
            Path.Add(Center - Radius * Outgoing * FMath::Cos(Angle) + Radius * Incoming * FMath::Sin(Angle));
        }
    }
    Path.Add(Corners.Last());
    return Path;
}

void TraceRoomTrack(const FHouseRoom& Room, TConstArrayView<FVector2D> Corners, int32 Count, bool bSpiral,
    bool bFestival, double PlatformHeight, TArray<FTransform>& Poses, TArray<uint8>& Colors)
{
    const TArray<FVector2D> Route = RoundCorners(Corners);
    TArray<double> Length = {0.0};
    for (int32 Index = 1; Index < Route.Num(); ++Index)
    {
        Length.Add(Length.Last() + FVector2D::Distance(Route[Index - 1], Route[Index]));
    }
    const double Spacing = PlatformHeight > 0.0 ? Length.Last() / (Count - 1) : RoomTileSpacing;
    check(Spacing > 3.0 && (Count - 1) * Spacing <= Length.Last() + 0.001);
    int32 Cursor = 0;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const double Distance = Index * Spacing;
        while (Cursor + 2 < Length.Num() && Length[Cursor + 1] < Distance)
        {
            ++Cursor;
        }
        const double Mix = (Distance - Length[Cursor]) / (Length[Cursor + 1] - Length[Cursor]);
        const FVector2D Local = FMath::Lerp(Route[Cursor], Route[Cursor + 1], Mix);
        const double Height = PlatformHeight * FMath::Clamp((Local.Y - RampFoot) / (RampTop - RampFoot), 0.0, 1.0);
        const FVector Position = RoomPoint(Room, Local, TileCenterZ + Height);
        const FVector Heading = RoomPoint(Room, Route[Cursor + 1] - Route[Cursor], 0) - RoomPoint(Room, FVector2D::ZeroVector, 0);
        Poses.Emplace(Heading.Rotation(), Position);

        if (bFestival)
        {
            const FVector2D Offset = Local - FVector2D(249, 302);
            const double Pattern = bSpiral ? Offset.Size() + 49.0 * FMath::Cos(6.0 * FMath::Atan2(Offset.Y, Offset.X))
                : Local.Y + 82.0 * FMath::Sin(Local.X / 46.0) + 34.0 * FMath::Sin(Local.X / 19.0);
            const uint8 Palette[] = {4, 3, 1, 2, 0, 5, 3, 4};
            const int32 Band = PlatformHeight > 0.0 ? Index / 14 : FMath::FloorToInt(Pattern / 25.0);
            Colors.Add(Palette[FMath::Abs(Band) % UE_ARRAY_COUNT(Palette)]);
        }
        else if (bSpiral)
        {
            const FVector2D Offset = Local - FVector2D(220, 270);
            const double Angle = FMath::Atan2(Offset.Y, Offset.X);
            const double Petal = 102.0 + 38.0 * FMath::Cos(Angle * 5.0);
            const double Radius = Offset.Size();
            Colors.Add(Radius < Petal ? Radius < Petal - 10.0 ? 4 : 5 : (Index / 52) % 2 == 0 ? 1 : 3);
        }
        else
        {
            const double Wave = Local.Y + 67.0 * FMath::Sin(Local.X / 68.0);
            const uint8 Palette[] = {2, 1, 2, 5, 4, 0, 4, 5};
            Colors.Add(Palette[FMath::Max(0, FMath::FloorToInt(Wave / 42.0)) % UE_ARRAY_COUNT(Palette)]);
        }
    }
}
}

int32 UChildlikeToyScene::GetShowcaseRoomCount() const
{
    return ShowcaseLayout == EShowcaseLayout::Echo ? 2 : HouseViewCount;
}

const TCHAR* UChildlikeToyScene::GetShowcaseRoomName(int32 Room) const
{
    return ShowcaseLayout == EShowcaseLayout::Echo && Room == 1 ? TEXT("工具间") : GetHouseRoomName(Room);
}

const TCHAR* UChildlikeToyScene::GetHouseRoomName(int32 Room)
{
    if (Room == 0) return TEXT("客厅");
    if (Room == 1) return TEXT("长廊");
    if (Room >= 2 && Room < 6) return Rooms[Room - 2].Name;
    return TEXT("终点厅");
}

FVector2D UChildlikeToyScene::GetShowcaseView(int32 Room) const
{
    return ShowcaseLayout == EShowcaseLayout::Echo && Room == 1 ? FVector2D(295, -110) : GetHouseView(Room);
}

FVector2D UChildlikeToyScene::GetHouseView(int32 Room)
{
    if (Room == 0) return FVector2D(-56, 113);
    if (Room == 1) return FVector2D(295, HallY);
    if (Room >= 2 && Room < 6) return Rooms[Room - 2].View;
    return FVector2D(1785, HallY);
}

FBox UChildlikeToyScene::GetRoomViewBounds(int32 Room) const
{
    constexpr double WallInset = 4.5;
    const bool bHouse = bBuildWholeHouse || (ShowcaseStage != EShowcaseStage::Closed && ShowcaseLayout != EShowcaseLayout::Echo);
    if (!bHouse)
    {
        return Room == 1 && ShowcaseStage != EShowcaseStage::Closed
            ? FBox(FVector(BuilderDoorX + 6.0, -173, 0), FVector(545, 173, LegacyRoomCeilingHeight))
            : FBox(ForceInit);
    }

    if (Room == 0)
    {
        return FBox(FVector(LobbyLeft + WallInset, LobbyBack + WallInset, 0),
            FVector(BuilderDoorX - WallInset, HallRight - WallInset, CeilingHeight));
    }
    if (Room >= 2 && Room < 6)
    {
        const FHouseRoom& Plan = Rooms[Room - 2];
        const double Near = RoomBoundary(Plan);
        const double Far = Near + Plan.Side * RoomDepth;
        return FBox(FVector(Plan.Left + WallInset, FMath::Min(Near, Far) + WallInset, 0),
            FVector(Plan.Right - WallInset, FMath::Max(Near, Far) - WallInset, CeilingHeight));
    }
    return FBox(FVector(BuilderDoorX + WallInset, HallLeft + WallInset, 0),
        FVector(HouseEnd - WallInset, HallRight - WallInset, CeilingHeight));
}

bool UChildlikeToyScene::IsInBuildHouse(FVector Point)
{
    if (Point.X <= BuilderDoorX)
    {
        return Point.X >= LobbyLeft + 5 && Point.Y >= LobbyBack + 5 && Point.Y <= HallRight - 5;
    }
    if (Point.X >= HouseEnd - 5)
    {
        return false;
    }
    if (Point.Y >= HallLeft && Point.Y <= HallRight)
    {
        return true;
    }
    for (const FHouseRoom& Room : Rooms)
    {
        const double Depth = (Point.Y - RoomBoundary(Room)) * Room.Side;
        if (Point.X >= Room.Left && Point.X <= Room.Right && Depth >= 0.0 && Depth <= RoomDepth - 4)
        {
            return true;
        }
    }
    return false;
}

FBox UChildlikeToyScene::GetShowcaseTravelBounds(int32 Room) const
{
    if (ShowcaseLayout != EShowcaseLayout::Echo && Room == 1)
    {
        // The main line enters the hall through the open doorway. Keep one continuous
        // camera lane below the lintel so the entry never looks like a solid wall.
        return FBox(FVector(LobbyLeft + 4.5, HallLeft + 4.5, 0.0),
            FVector(HouseEnd - 4.5, HallRight - 4.5, OpeningHeight));
    }
    return GetRoomViewBounds(Room);
}

int32 UChildlikeToyScene::FindShowcaseCameraTrack(int32 PreferredTrack, bool bPreferLatest) const
{
    if (ShowcaseTracks.IsEmpty())
    {
        return INDEX_NONE;
    }
    if (ShowcaseStage == EShowcaseStage::Ready || ShowcaseStage == EShowcaseStage::Rolling)
    {
        return 0;
    }
    if (ShowcaseStage == EShowcaseStage::Rung && ShowcaseTracks.IsValidIndex(ShowcaseLastBell))
    {
        return ShowcaseLastBell;
    }
    if (ShowcaseStage == EShowcaseStage::Stalled)
    {
        const int32 Stopped = ShowcaseTracks.IndexOfByPredicate([](const FShowcaseTrack& Track)
        {
            return Track.bStalled;
        });
        if (Stopped != INDEX_NONE)
        {
            return Stopped;
        }
    }
    const auto IsRunning = [this](int32 Index)
    {
        const FShowcaseTrack& Track = ShowcaseTracks[Index];
        return Track.bRunning && !Track.bRung && !Track.bStalled;
    };
    if (PreferredTrack > 0 && ShowcaseTracks.IsValidIndex(PreferredTrack) && IsRunning(PreferredTrack))
    {
        return PreferredTrack;
    }
    if (!bPreferLatest && ShowcaseLayout == EShowcaseLayout::Festival)
    {
        for (int32 Index = 1; Index < ShowcaseTracks.Num(); ++Index)
        {
            if (ShowcaseTracks[Index].RelaySource == 0 && IsRunning(Index))
            {
                return Index;
            }
        }
    }
    for (int32 Offset = 1; Offset < ShowcaseTracks.Num(); ++Offset)
    {
        const int32 Index = bPreferLatest ? ShowcaseTracks.Num() - Offset : Offset;
        if (IsRunning(Index))
        {
            return Index;
        }
    }
    if (IsRunning(0))
    {
        return 0;
    }
    const int32 Waiting = ShowcaseTracks.IndexOfByPredicate([](const FShowcaseTrack& Track) { return Track.bArmed; });
    return Waiting != INDEX_NONE ? Waiting : 0;
}

int32 UChildlikeToyScene::GetShowcaseFocusRoom() const
{
    const int32 Track = FindShowcaseCameraTrack(INDEX_NONE, true);
    return Track == INDEX_NONE || ShowcaseStage == EShowcaseStage::Ready || ShowcaseStage == EShowcaseStage::Rolling
        ? 0 : ShowcaseTracks[Track].Room;
}

FShowcaseFollowTarget UChildlikeToyScene::GetShowcaseFollowTarget(int32 PreviousTrack) const
{
    FShowcaseFollowTarget Target;
    Target.Track = FindShowcaseCameraTrack(PreviousTrack, false);
    if (Target.Track == INDEX_NONE)
    {
        return Target;
    }
    const FShowcaseTrack& Track = ShowcaseTracks[Target.Track];
    Target.Room = Track.Room;
    int32 Front = FMath::Clamp(Track.Fallen - 1, 0, Track.Count - 1);
    const UBoxComponent* Falling = nullptr;
    // Pick the leading visibly tipping physics body. The count can lag this body
    // by a few frames while the tile passes the angle used for the score.
    for (int32 Index = FMath::Min(Track.Fallen + 1, Track.ActiveEnd - 1);
        Index >= FMath::Max(Track.ActiveBegin, Front - 2); --Index)
    {
        const UBoxComponent* Body = ShowcaseTiles[Track.First + Index].Body;
        if (Body && Body->GetUpVector().Z < 0.995)
        {
            Falling = Body;
            Front = Index;
            break;
        }
    }
    const FTransform& Rest = ShowcaseTiles[Track.First + Front].Rest;
    Target.Focus = Falling ? Falling->GetComponentLocation()
        : Track.Fallen == 0 ? BuildObjects[Track.Starter].Body->GetComponentLocation() : Rest.GetLocation();
    const int32 Behind = FMath::Max(0, Front - 5);
    const int32 Ahead = FMath::Min(Track.Count - 1, Front + 6);
    Target.Direction = (ShowcaseTiles[Track.First + Ahead].Rest.GetLocation()
        - ShowcaseTiles[Track.First + Behind].Rest.GetLocation()).GetSafeNormal2D();
    if (Target.Direction.IsNearlyZero())
    {
        Target.Direction = Rest.GetRotation().GetForwardVector().GetSafeNormal2D();
    }
    if (ShowcaseLayout == EShowcaseLayout::Echo && Target.Focus.X < BuilderDoorX)
    {
        Target.Room = 0;
    }
    return Target;
}

FVector UChildlikeToyScene::GetShowcaseFollowEye(const FShowcaseFollowTarget& Target, const FVector& PreviousEye) const
{
    const FBox Room = GetShowcaseTravelBounds(Target.Room);
    const FVector Desired = Target.Focus - Target.Direction * 158.0 + FVector(0, 0, 119.0);
    if (!Room.IsValid)
    {
        return FVector(FMath::Max(Desired.X, -128.0), Desired.Y, FMath::Max(Desired.Z, 126.0));
    }

    const FVector Inset(CameraWallMargin * 0.6, CameraWallMargin * 0.6, 0.0);
    const FBox Safe(Room.Min + Inset, Room.Max - Inset);
    const double Height = FMath::Clamp(Desired.Z, 126.0, Room.Max.Z - 28.0);
    FVector Best = Safe.GetClosestPointTo(Desired);
    double BestCost = TNumericLimits<double>::Max();
    const bool bHasPreviousEye = Safe.IsInsideOrOn(PreviousEye);
    for (double Angle : {0.0, 45.0, -45.0, 90.0, -90.0, 135.0, -135.0, 180.0})
    {
        const FVector Offset = (-Target.Direction * 158.0).RotateAngleAxis(Angle, FVector::UpVector);
        FVector Eye = Safe.GetClosestPointTo(Target.Focus + Offset);
        Eye.Z = Height;
        const double TooClose = FMath::Max(0.0, 87.0 - FVector::Dist2D(Eye, Target.Focus));
        const double Cost = FVector::DistSquared2D(Eye, Desired) + FMath::Square(TooClose) * 10.0
            + (bHasPreviousEye ? 0.85 * FVector::DistSquared2D(Eye, PreviousEye) : 0.0);
        if (Cost < BestCost)
        {
            Best = Eye;
            BestCost = Cost;
        }
    }
    return Best;
}

FTransform UChildlikeToyScene::GetShowcaseOverviewPose(int32 Room) const
{
    if (ShowcaseLayout == EShowcaseLayout::Echo)
    {
        return Room == 0
            ? FTransform(FRotator::ZeroRotator, FVector(-75, 140, 155))
            : FTransform(FRotator(0, 46, 0), FVector(296, -114, 218));
    }
    if (Room >= 2 && Room < 6)
    {
        const FHouseRoom& Plan = Rooms[Room - 2];
        const FVector Position(Plan.Left + 65.0, RoomBoundary(Plan) + Plan.Side * (RoomDepth - 65.0), 226.0);
        const FVector Center((Plan.Left + Plan.Right) * 0.5, RoomBoundary(Plan) + Plan.Side * 243.0, 0.0);
        return FTransform((Center - Position).Rotation(), Position);
    }
    const FVector2D View = Room == 0 ? FVector2D(-75, 140) : GetHouseView(Room);
    return FTransform(FRotator::ZeroRotator, FVector(View.X, View.Y, Room == 0 ? 162.0 : 209.0));
}

void UChildlikeToyScene::SetHouseVisible(bool bShow)
{
    if (WorkshopBackdrop)
    {
        WorkshopBackdrop->SetHiddenInGame(bShow, true);
    }
    if (!BuildHouseRoot)
    {
        if (!bShow)
        {
            return;
        }
        BuildHouseRoot = Pivot(FVector::ZeroVector, SceneRoot);
        BuildHouseArchitecture();
    }
    BuildHouseRoot->SetHiddenInGame(!bShow, true);
    for (UStaticMeshComponent* Component : BuildHouseSolids)
    {
        Component->SetCollisionEnabled(bShow ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    }
}

void UChildlikeToyScene::BuildHouseArchitecture()
{
    UMaterialInterface* FloorBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/WorkshopOak.WorkshopOak"));
    UMaterialInterface* WallBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/WorkshopPlaster.WorkshopPlaster"));
    auto* Floor = Finish(FloorBase ? FloorBase : WorkshopWood.Get(), FColor(225, 208, 183), 1.0f);
    Floor->SetScalarParameterValue(TEXT("Tiling"), 3.8f);
    UMaterialInterface* HallWall = Finish(WallBase ? WallBase : Paint.Get(), FColor(210, 204, 186), 0.90f);
    UMaterialInterface* Ceiling = Surface(FColor(229, 223, 211), 0.96f);
    UMaterialInterface* Porcelain = Surface(FColor(232, 223, 198), 0.39f);
    UMaterialInterface* Lantern = Surface(FColor(246, 203, 133), 0.30f);
    UMaterialInterface* LobbyRunner = Surface(FColor(84, 103, 99), 0.91f);
    UMaterialInterface* Enamel = Surface(FColor(32, 90, 86), 0.32f);
    UMaterialInterface* Gold = Surface(FColor(239, 181, 99), 0.26f, 0.45f);
    UMaterialInterface* BedLinen = Surface(FColor(115, 155, 148), 0.94f);
    auto Part = [&](FVector Point, FVector Size, UMaterialInterface* Material, bool bSolid = false)
    {
        UStaticMeshComponent* Component = Box(BuildHouseRoot, Point, Size, Material, bSolid);
        if (bSolid)
        {
            BuildHouseSolids.Add(Component);
        }
        return Component;
    };
    auto Wall = [&](FVector P, FVector Size, UMaterialInterface* Material)
    {
        Part(P, Size, Material, true);
        if (Size.X > Size.Y)
        {
            Part(FVector(P.X, P.Y, 3.15), FVector(Size.X, Size.Y + 0.42, 6.3), BuildWood);
        }
        else
        {
            Part(FVector(P.X, P.Y, 3.15), FVector(Size.X + 0.42, Size.Y, 6.3), BuildWood);
        }
    };
    const auto Roof = [&](double X, double Y, double Width, double Depth)
    {
        Part(FVector(X, Y, CeilingHeight + 5.0), FVector(Width, Depth, 10.0), Ceiling, true)->SetCastShadow(false);
    };
    const auto Lintel = [&](FVector2D Center, FVector2D Size, UMaterialInterface* Material)
    {
        Part(FVector(Center.X, Center.Y, (OpeningHeight + CeilingHeight) * 0.5),
            FVector(Size.X, Size.Y, CeilingHeight - OpeningHeight), Material, true);
    };

    const double LobbyCenter = (LobbyLeft + BuilderDoorX) * 0.5;
    const double LobbyY = (LobbyBack + HallRight) * 0.5;
    const double LobbyWidth = BuilderDoorX - LobbyLeft;
    const double LobbyDepth = HallRight - LobbyBack;
    Part(FVector(LobbyCenter, LobbyY, -2.08), FVector(LobbyWidth, LobbyDepth, 4.20), Floor, true);
    Roof(LobbyCenter, LobbyY, LobbyWidth + 7.0, LobbyDepth + 7.0);
    Wall(FVector(LobbyLeft, LobbyY, CeilingHeight * 0.5), FVector(8, LobbyDepth + 8.0, CeilingHeight), HallWall);
    for (const double Y : {LobbyBack, HallRight})
    {
        Wall(FVector(LobbyCenter, Y, CeilingHeight * 0.5), FVector(LobbyWidth, 8, CeilingHeight), HallWall);
    }
    Wall(FVector(BuilderDoorX, (LobbyBack + HallLeft) * 0.5, CeilingHeight * 0.5),
        FVector(8, HallLeft - LobbyBack, CeilingHeight), HallWall);

    Part(FVector((BuilderDoorX + HouseEnd) * 0.5, HallY, -2.50),
        FVector(HouseEnd - BuilderDoorX, HallRight - HallLeft, 4.96), Floor, true);
    Roof((BuilderDoorX + HouseEnd) * 0.5, HallY, HouseEnd - BuilderDoorX + 7.0, HallRight - HallLeft + 7.0);
    Part(FVector((BuilderDoorX + HouseEnd) * 0.5, HallY, 0.01),
        FVector(HouseEnd - BuilderDoorX - 4, 36, 0.04), LobbyRunner)->SetCastShadow(false);
    Lintel(FVector2D(BuilderDoorX, HallY), FVector2D(11, HallRight - HallLeft), HallWall);
    for (double Y : {HallLeft, HallRight})
    {
        Part(FVector(BuilderDoorX, Y, OpeningHeight * 0.5), FVector(12.0, 7.5, OpeningHeight), BuildWood, true);
        Wall(FVector((1524.0 + HouseEnd) * 0.5, Y, CeilingHeight * 0.5), FVector(HouseEnd - 1524.0, 7, CeilingHeight), HallWall);
        Wall(FVector(888, Y, CeilingHeight * 0.5), FVector(24, 7, CeilingHeight), HallWall);
        Wall(FVector(242, Y, CeilingHeight * 0.5), FVector(20, 7, CeilingHeight), HallWall);
    }
    Wall(FVector(HouseEnd, HallY, CeilingHeight * 0.5), FVector(8, 147, CeilingHeight), HallWall);
    MakeShowcasePlaque(FVector(HouseEnd - 5.2, HallY, 115), FVector2D(102, 17), FRotator(0, 180, 0), TEXT("终点厅"), BuildHouseRoot, Enamel, Gold);

    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Rooms); ++Index)
    {
        const FHouseRoom& Room = Rooms[Index];
        const double WallY = RoomBoundary(Room);
        const double FarY = WallY + Room.Side * RoomDepth;
        const double MiddleY = (WallY + FarY) * 0.5;
        const double MiddleX = (Room.Left + Room.Right) * 0.5;
        const double Width = Room.Right - Room.Left;
        UMaterialInterface* WallFinish = Finish(WallBase ? WallBase : Paint.Get(), Room.Color, 0.92f);
        Part(FVector(MiddleX, MiddleY, -2.15), FVector(Width, RoomDepth, 4.22), Floor, true);
        Roof(MiddleX, MiddleY, Width + 7.0, RoomDepth + 7.0);
        Wall(FVector(MiddleX, FarY, CeilingHeight * 0.5), FVector(Width, 7, CeilingHeight), WallFinish);
        for (double X : {Room.Left, Room.Right})
        {
            Wall(FVector(X, MiddleY, CeilingHeight * 0.5), FVector(6, RoomDepth, CeilingHeight), WallFinish);
        }
        const double NearX = Room.DoorX - DoorHalf;
        const double FarX = Room.DoorX + DoorHalf;
        Wall(FVector((Room.Left + NearX) * 0.5, WallY, CeilingHeight * 0.5), FVector(NearX - Room.Left, 7, CeilingHeight), WallFinish);
        Wall(FVector((FarX + Room.Right) * 0.5, WallY, CeilingHeight * 0.5), FVector(Room.Right - FarX, 7, CeilingHeight), WallFinish);
        Lintel(FVector2D(Room.DoorX, WallY), FVector2D(2.0 * DoorHalf, 7.0), WallFinish);
        for (double X : {NearX, FarX})
        {
            Part(FVector(X, WallY, OpeningHeight * 0.5), FVector(3, 9, OpeningHeight), BuildWood);
        }
        MakeShowcasePlaque(FVector(Room.DoorX, WallY - Room.Side * 5.08, OpeningHeight + 11.0), FVector2D(75.0, 12.7),
            FRotator(0, Room.Side < 0 ? 90.0 : -90.0, 0), Room.Name, BuildHouseRoot, Enamel, Gold);

        // Use the space above the route for furniture and room-specific details.
        const FRotator IntoRoom(0, Room.Side < 0 ? 90.0 : -90.0, 0);
        MakeShowcasePlaque(FVector(MiddleX, FarY - Room.Side * 4.3, 154.0), FVector2D(104, 17), IntoRoom, Room.Name, BuildHouseRoot, Enamel, Gold);
        Part(FVector(MiddleX, FarY - Room.Side * 12.0, 91), FVector(199, 24, 3.4), BuildWood, true);
        for (int32 Jar = 0; Jar < 5; ++Jar)
        {
            const FVector Center(MiddleX + (Jar - 2) * 36.0, FarY - Room.Side * 13.0, 92.7);
            if (Index == 2)
            {
                const double Height = 14 + (Jar % 3) * 5.0;
                Part(Center + FVector(0, 0, Height * 0.5), FVector(6, 14, Height),
                    BuildLacquer[(Jar + 1) % 6])->SetRelativeRotation(FRotator(0, Jar * 5, 0));
            }
            else
            {
                const float Tall = 12.5f + (Jar % 3) * 4.0f;
                Cylinder(BuildHouseRoot, Center + FVector(0, 0, Tall * 0.5), 4.1f + Jar * 0.48f, Tall,
                    (Jar % 3) == 0 ? Lantern : (Jar % 2) == 0 ? Porcelain : Enamel);
            }
        }
        const double BenchX = Room.Lateral > 0 ? Room.Left + 20.0 : Room.Right - 20.0;
        const double BenchY = WallY + Room.Side * 240.0;
        Part(FVector(BenchX, BenchY, 42), FVector(31.0, 93, 5.4), BuildWood, true);
        for (double Leg : {-38.0, 38.0})
        {
            Part(FVector(BenchX, BenchY + Leg, 20), FVector(27.0, 4.5, 40.0), Enamel);
        }

        const bool bBed = Index == 2;
        const double Height = FurnitureHeight(Index);
        const double Thickness = bBed ? 13.0 : 4.0;
        const double Lower = Height - Thickness;
        Part(RoomPoint(Room, FVector2D(58.0, 617.0), Height - Thickness * 0.5),
            FVector(222, 132, Thickness), bBed ? BedLinen : BuildWood.Get(), true);
        Part(RoomPoint(Room, FVector2D(58.0, 617.0), Lower - 4.5), FVector(216, 126, 9), BuildWood);
        for (double X : {-43.0, 159.0})
        {
            for (double Y : {559.0, 674.0})
            {
                const double Leg = Lower - 7.5;
                Part(RoomPoint(Room, FVector2D(X, Y), Leg * 0.5), FVector(8.5, 8.5, Leg), BuildWood, true);
            }
        }
        if (bBed)
        {
            Part(RoomPoint(Room, FVector2D(58.0, 686.0), 49.0), FVector(226, 5.4, 83), BuildWood, true);
            for (const double X : {1.0, 111.0})
            {
                Shape(BuildSphereMesh, BuildHouseRoot, RoomPoint(Room, FVector2D(X, 674.3), Height + 2.7),
                    FVector(86, 13.7, 8.0), Porcelain);
            }
        }
    }
}

void UChildlikeToyScene::BuildHouseShowcase()
{
    SetHouseVisible(true);
    MakeShowcasePlaque(FVector(225, HallY, 190.0), FVector2D(93, 15), FRotator(0, 180, 0), GetShowcaseName(ShowcaseLayout));
    TArray<FTransform> Poses;
    TArray<uint8> Colors;
    const bool bFestival = ShowcaseLayout == EShowcaseLayout::Festival;
    const int32 FloorTiles = bFestival ? FestivalRoomTiles : RoomTiles;
    Poses.Reserve(FloorTiles);
    Colors.Reserve(FloorTiles);
    for (int32 Index = 0; Index < HallTiles; ++Index)
    {
        Poses.Emplace(FRotator::ZeroRotator, FVector(MainStart + Index * TileSpacing, HallY, TileCenterZ));
        Colors.Add(Index % 32 < 16 ? 4 : 5);
    }
    const bool bStars = ShowcaseLayout == EShowcaseLayout::Stars;
    AddShowcaseTrack(Poses, Colors, 1, bStars ? EShowcaseTrigger::Pendulum : EShowcaseTrigger::Ball);

    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Rooms); ++Index)
    {
        const FHouseRoom& Room = Rooms[Index];
        const double WallY = RoomBoundary(Room);
        const int32 RelayTile = FMath::RoundToInt((Room.DoorX - MainStart) / TileSpacing);
        const EShowcaseTrigger Trigger = Index == 2 ? EShowcaseTrigger::Slider
            : (Index % 2 == 0) == bStars ? EShowcaseTrigger::Pendulum : EShowcaseTrigger::Ball;
        const int32 FirstBranch = ShowcaseTracks.Num();
        if (bFestival)
        {
            const double TopZ = FurnitureHeight(Index);
            Poses.Reset();
            Colors.Reset();
            const TArray<FVector2D> Route = RaisedWaypoints();
            TraceRoomTrack(Room, Route, RaisedTiles, false, true, TopZ, Poses, Colors);
            AddShowcaseTrack(Poses, Colors, Index + 2, EShowcaseTrigger::Slider, RelayTile);

            // Each raised line rolls off real furniture onto a supported ramp.
            const FVector RampEntry = RoomPoint(Room, FVector2D(RampX, RampTop), TopZ);
            const FVector RampExit = RoomPoint(Room, FVector2D(RampX, RampFoot), 0.1);
            const FVector Along = RampExit - RampEntry;
            const FQuat Facing = Along.Rotation().Quaternion();
            const FVector Center = (RampEntry + RampExit) * 0.5;
            auto* Deck = Box(ShowcaseRoot, Center - Facing.GetUpVector() * 1.6,
                FVector(Along.Size(), 27.0, 3.2), BuildWood, true);
            Deck->SetRelativeRotation(Facing);
            for (double Side : {-1.0, 1.0})
            {
                auto* Rail = Box(ShowcaseRoot, Center + Facing.GetRightVector() * (Side * 12.7)
                    + Facing.GetUpVector() * 0.34, FVector(Along.Size(), 0.97, 0.69), ShowcaseGold);
                Rail->SetRelativeRotation(Facing);
                Rail->SetCastShadow(false);
            }
            for (double Offset : {0.22, 0.59})
            {
                const FVector Brace = FMath::Lerp(RampEntry, RampExit, Offset);
                Box(ShowcaseRoot, FVector(Brace.X, Brace.Y, (Brace.Z - 2.0) * 0.5),
                    FVector(24.0, 6.3, Brace.Z - 2.0), ShowcaseEnamel);
            }
        }

        Poses.Reset();
        Colors.Reset();
        const bool bSpiral = (Index % 2 == 0) == (bStars || bFestival);
        const TArray<FVector2D> FloorRoute = bSpiral ? SpiralWaypoints(bFestival) : ZigzagWaypoints(bFestival);
        TraceRoomTrack(Room, FloorRoute, FloorTiles, bSpiral, bFestival, 0.0, Poses, Colors);
        AddShowcaseTrack(Poses, Colors, Index + 2, Trigger, bFestival ? RaisedTiles - 1 : RelayTile,
            bFestival ? FirstBranch : 0);

        FShowcaseTrack& Branch = ShowcaseTracks[FirstBranch];
        const double PivotY = HallY + Room.Side * 7.2;
        const double TriggerX = MainStart + RelayTile * TileSpacing + 2.1;
        Branch.RelayArm = Pivot(FVector(TriggerX, PivotY, 2.9), ShowcaseRoot);
        Box(Branch.RelayArm, FVector(0, -Room.Side * 3.25, 0), FVector(0.74, 6.65, 0.71), ShowcaseGold);
        Cylinder(ShowcaseRoot, FVector(TriggerX, PivotY, 1.1), 2.58f, 2.1f, ShowcaseEnamel);
        Box(ShowcaseRoot, FVector(Room.DoorX, (PivotY + WallY) * 0.5, 0.01),
            FVector(0.52, FMath::Abs(PivotY - WallY), 0.047), ShowcaseGold)->SetCastShadow(false);
    }
}
