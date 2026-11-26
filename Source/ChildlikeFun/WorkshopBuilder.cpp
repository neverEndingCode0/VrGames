#include "WorkshopGameMode.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ToyScene.h"
#include "WorkshopProgress.h"

namespace
{
constexpr double RoomFadeTime = 0.18;
}

const TCHAR* AWorkshopPawn::BuildPieceName(EWorkshopPiece Piece)
{
    switch (Piece)
    {
    case EWorkshopPiece::Domino: return TEXT("彩色骨牌");
    case EWorkshopPiece::Board: return TEXT("木板");
    case EWorkshopPiece::Marble: return TEXT("玻璃球");
    case EWorkshopPiece::Stool: return TEXT("矮凳");
    case EWorkshopPiece::Bench: return TEXT("长凳");
    case EWorkshopPiece::Cabinet: return TEXT("木柜");
    default: return TEXT("");
    }
}

int32 AWorkshopPawn::UpdateBuilderAim(UChildlikeToyScene& Toys, double& Depth, FString& Label, FVector& LabelLocation)
{
    if (BuilderPanel == EBuilderPanel::Showcase)
    {
        if (!IsFollowingShowcase() && !bShowcaseRooms && !bShowcaseCameraMenu
            && Toys.GetShowcaseStage() == EShowcaseStage::Ready)
        {
            const FVector Button = Toys.GetShowcaseButtonLocation();
            const FVector Delta = Button - Camera->GetComponentLocation();
            const FVector Forward = InteractionDirection;
            const double AlongView = Delta | Forward;
            if (AlongView > 0.0 && AlongView < 245.0
                && (Delta - AlongView * Forward).SizeSquared() < FMath::Square(11.0))
            {
                Depth = AlongView - 3.0;
                Label = TEXT("启动机关");
                LabelLocation = Button + FVector(0, 0, 12.0);
                AimedAction = EPlayAction::ShowcaseLaunch;
                return 43;
            }
        }
        return INDEX_NONE;
    }
    if (BuilderPanel == EBuilderPanel::ShowcasePicker || BuilderPanel == EBuilderPanel::Rooms)
    {
        return INDEX_NONE;
    }

    bBuildPoseValid = false;
    FHitResult Hit;
    const bool bLooking = Toys.TraceBuildRoom(Camera->GetComponentLocation(), InteractionDirection, Hit);
    if (BuilderPanel == EBuilderPanel::Placing && bLooking && Hit.Distance < (bBuildLineStarted ? 475.0 : 360.0)
        && Hit.ImpactNormal.Z >= 0.72
        && Hit.GetComponent() && !Hit.GetComponent()->IsSimulatingPhysics())
    {
        static constexpr double Slopes[] = {0.0, 10.0, 18.0};
        const double Yaw = FMath::GridSnap(Camera->GetComponentRotation().Yaw, 45.0) + 45.0 * BuildYawStep;
        BuildSurface = Hit.ImpactPoint;
        if (FVector::DistSquared(BuildSurface, BuildDwellPosition) > FMath::Square(2.6))
        {
            BuildDwellPosition = BuildSurface;
            DwellSeconds = 0.0f;
        }
        BuildPose = Toys.MakeBuildPose(BuilderPiece, Hit, Yaw, Slopes[BuildSlope]);
        bBuildPoseValid = Toys.FitsBuildRoom(BuilderPiece, BuildPose);
        if (bBuildPoseValid)
        {
            Toys.PreviewBuildPiece(BuilderPiece, &BuildPose, bBuildLineStarted ? &BuildLineStart : nullptr);
            Label = bBuildLineMode ? bBuildLineStarted ? TEXT("确定终点") : TEXT("确定起点") : TEXT("放在这里");
            LabelLocation = Hit.ImpactPoint + FVector(0, 0, 15);
            Depth = Hit.Distance - 1.9;
            AimedAction = EPlayAction::BuilderPlace;
            return bBuildLineStarted ? 41 : 40;
        }
    }

    Toys.PreviewBuildPiece(EWorkshopPiece::None, nullptr);
    if (BuilderPanel == EBuilderPanel::Testing && bLooking)
    {
        const int32 Index = Toys.FindBuildTestPiece(Hit.GetComponent());
        if (Index != INDEX_NONE)
        {
            Depth = Hit.Distance - 1.9;
            AimedAction = EPlayAction::BuilderStrike;
            AimedActionToy = Index;
            Label = Toys.GetBuiltPieceType(Index) == EWorkshopPiece::Marble ? TEXT("放开玻璃球") : TEXT("推倒这一块");
            LabelLocation = Hit.ImpactPoint + FVector(0, 0, 14);
            return 100 + Index;
        }
    }
    return INDEX_NONE;
}

void AWorkshopPawn::MoveToBuildView(FVector2D Location)
{
    const FVector Eye = Camera->GetComponentLocation();
    AddActorWorldOffset(FVector(Location.X - Eye.X, Location.Y - Eye.Y, 0.0));
    RoomFadeUntil = GetWorld()->GetTimeSeconds() + RoomFadeTime;
    FadeRoomView(1.0f);
    bPlayCardVisible = false;
}

void AWorkshopPawn::FadeRoomView(float Opacity)
{
    const bool bVisible = RoomFadeMaterial && Opacity > 0.001f;
    RoomFadePlane->SetHiddenInGame(!bVisible);
    if (bVisible)
    {
        RoomFadeMaterial->SetScalarParameterValue(TEXT("FadeOpacity"), Opacity);
    }
}

void AWorkshopPawn::UpdateRoomView(const UChildlikeToyScene& Toys)
{
    const bool bShowcase = BuilderPanel == EBuilderPanel::Showcase;
    const int32 Room = bShowcase ? IsFollowingShowcase() ? FollowRoom : ShowcaseViewRoom : BuildViewRoom;
    RoomViewBounds = bShowcase && ShowcaseCamera == EShowcaseCamera::Close
        ? Toys.GetShowcaseTravelBounds(Room) : Toys.GetRoomViewBounds(Room);
    float Fade = 0.0f;
    if (RoomViewBounds.IsValid)
    {
        const FVector Eye = Camera->GetComponentLocation();
        const FVector Closest = (Eye - RoomViewBounds.Min).ComponentMin(RoomViewBounds.Max - Eye);
        Fade = float(1.0 - FMath::Clamp(Closest.GetMin() / 17.0, 0.0, 1.0));
    }
    bWallFade = Fade > 0.0f;
    const float Blend = float(FMath::Clamp((RoomFadeUntil - GetWorld()->GetTimeSeconds()) / RoomFadeTime, 0.0, 1.0));
    FadeRoomView(FMath::Max(Fade, Blend));
}

const TCHAR* AWorkshopPawn::ShowcaseCameraName(EShowcaseCamera Mode)
{
    switch (Mode)
    {
    case EShowcaseCamera::Close: return TEXT("贴近跟随");
    case EShowcaseCamera::Overview: return TEXT("全局跟随");
    default: return TEXT("固定视角");
    }
}

void AWorkshopPawn::SetShowcaseCamera(UChildlikeToyScene& Toys, EShowcaseCamera Mode)
{
    bShowcaseCameraMenu = false;
    bShowcaseRooms = false;
    bPlayCardVisible = false;
    if (Mode == ShowcaseCamera)
    {
        return;
    }
    ViewRig->SetRelativeTransform(FTransform::Identity);
    ViewPitch = 0.0;
    FollowHeadPitch = Camera->GetRelativeRotation().Pitch;
    if (IsFollowingShowcase())
    {
        SetActorTransform(FollowReturnView);
    }
    else
    {
        FollowReturnView = GetActorTransform();
    }
    ShowcaseCamera = Mode;
    if (Mode == EShowcaseCamera::Fixed)
    {
        RoomFadeUntil = GetWorld()->GetTimeSeconds() + RoomFadeTime;
        FadeRoomView(1.0f);
    }
    else
    {
        FollowRoom = FollowTrack = INDEX_NONE;
        UpdateShowcaseFollow(Toys, 0.0f);
    }
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SHOWCASE CAMERA MODE %d"), int32(Mode));
}

void AWorkshopPawn::ApplyViewPitch()
{
    // Pitch the view around the tracked eye without pitching the controller origin.
    const FQuat Tilt = FRotator(ViewPitch, 0, 0).Quaternion();
    const FVector Pivot = Camera->GetRelativeLocation();
    ViewRig->SetRelativeLocationAndRotation(Pivot - Tilt.RotateVector(Pivot), Tilt);
}

void AWorkshopPawn::UpdateShowcaseFollow(const UChildlikeToyScene& Toys, float Dt)
{
    if (!IsFollowingShowcase())
    {
        return;
    }
    // Keep the player's viewpoint steady while a visible playback menu accepts input.
    if (FollowRoom != INDEX_NONE && bPlayCardVisible && PlayCardLayout == EPlayCardLayout::PlaybackPanel
        && GetPlayCardLayout(Toys, GetWorld()->GetTimeSeconds()) == EPlayCardLayout::PlaybackPanel)
    {
        ApplyViewPitch();
        return;
    }
    const bool bOverview = ShowcaseCamera == EShowcaseCamera::Overview;
    const FShowcaseFollowTarget Target = bOverview ? FShowcaseFollowTarget() : Toys.GetShowcaseFollowTarget(FollowTrack);
    if (!bOverview && Target.Track == INDEX_NONE)
    {
        return;
    }
    const int32 Room = bOverview ? Toys.GetShowcaseFocusRoom() : Target.Room;
    if (bOverview && Room == FollowRoom)
    {
        ApplyViewPitch();
        return;
    }
    const FTransform Overview = bOverview ? Toys.GetShowcaseOverviewPose(Room) : FTransform::Identity;
    const FVector Destination = bOverview ? Overview.GetLocation()
        : Toys.GetShowcaseFollowEye(Target, Room == FollowRoom ? FollowAnchor : Camera->GetComponentLocation());
    FollowTrack = Target.Track;
    if (Room != FollowRoom)
    {
        const FRotator Aim = bOverview ? Overview.Rotator() : (Target.Focus - Destination).Rotation();
        const double Yaw = Aim.Yaw;
        const double PreviousYaw = FollowRoom == INDEX_NONE ? Camera->GetComponentRotation().Yaw : FollowYaw;
        const double AlignYaw = FMath::FindDeltaAngleDegrees(PreviousYaw, Yaw);
        FollowRoom = Room;
        FollowAnchor = Destination;
        FollowYaw = Yaw;
        ViewPitch = FMath::Clamp(Aim.Pitch - FollowHeadPitch, -58.0, 30.0);
        RoomFadeUntil = GetWorld()->GetTimeSeconds() + RoomFadeTime;
        FadeRoomView(1.0f);
        SetActorRotation(FRotator(0, GetActorRotation().Yaw + AlignYaw, 0));
        ApplyViewPitch();
        AddActorWorldOffset(Destination - Camera->GetComponentLocation());
        bPlayCardVisible = false;
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SHOWCASE FOLLOW VIEW ROOM %d MODE %d"), Room, int32(ShowcaseCamera));
        return;
    }
    // Both ends of the camera path stay in the same convex interior. Changing the
    // preferred side of a turn uses the normal movement limits instead of a snap.
    const double StepTime = FMath::Min(Dt, 0.05f);
    const FVector Eye = Camera->GetComponentLocation();
    FVector Step = (Destination - FollowAnchor) * (1.0 - FMath::Exp(-7.0 * StepTime));
    const double Lift = FMath::Clamp(Step.Z, -65.0 * StepTime, 65.0 * StepTime);
    Step.Z = 0.0;
    Step = Step.GetClampedToMaxSize(238.0 * StepTime);
    Step.Z = Lift;
    const FBox Bounds = Toys.GetShowcaseTravelBounds(Room);
    if (Bounds.IsValid)
    {
        for (int32 Axis = 0; Axis < 3; ++Axis)
        {
            Step[Axis] = FMath::Clamp(Step[Axis], FMath::Min(0.0, Bounds.Min[Axis] + 21.0 - Eye[Axis]),
                FMath::Max(0.0, Bounds.Max[Axis] - 21.0 - Eye[Axis]));
        }
    }
    FollowAnchor += Step;
    const FRotator Aim = (Target.Focus - FollowAnchor).Rotation();
    const double Turn = FMath::Clamp(FMath::FindDeltaAngleDegrees(FollowYaw, Aim.Yaw), -98.0 * StepTime, 98.0 * StepTime);
    FollowYaw = FRotator::NormalizeAxis(FollowYaw + Turn);
    ViewPitch = FMath::FInterpConstantTo(ViewPitch, FMath::Clamp(Aim.Pitch - FollowHeadPitch, -58.0, 30.0), StepTime, 53.0);
    SetActorRotation(FRotator(0, GetActorRotation().Yaw + Turn, 0));
    ApplyViewPitch();
    AddActorWorldOffset(Step + Eye - Camera->GetComponentLocation());
}

void AWorkshopPawn::UpdateShowcaseFeedback(const UChildlikeToyScene& Toys)
{
    if (BuilderPanel == EBuilderPanel::Showcase && !bPlayedShowcaseBell && Toys.GetShowcaseStage() == EShowcaseStage::Rung)
    {
        bPlayedShowcaseBell = true;
        PlayFeedback(EFeedback::Bell, Toys.GetShowcaseBellLocation());
        if (bJourneyActive && Journey->Chapter == EWorkshopChapter::House)
        {
            Journey->Chapter = EWorkshopChapter::Complete;
            Journey->HouseSeconds = Toys.GetShowcaseSeconds();
            SaveJourney();
        }
    }
}

void AWorkshopPawn::UpdateBuildTrial(const UChildlikeToyScene& Toys)
{
    const bool bPickingRoom = BuilderPanel == EBuilderPanel::Rooms;
    if (BuildRunStartedAt < 0.0 || (bPickingRoom ? BuildPreviousPanel : BuilderPanel) != EBuilderPanel::Testing)
    {
        return;
    }
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now < BuildNextSampleAt)
    {
        return;
    }
    BuildNextSampleAt = Now + 0.18;
    bool bMoving;
    const int32 Fallen = Toys.ReadBuildRun(bMoving);
    if (bMoving || Fallen != BuildFallen)
    {
        BuildLastMovementAt = Now;
        BuildFallen = Fallen;
    }
    if (Now - BuildLastMovementAt >= 1.35)
    {
        BuildRunSeconds = FMath::Max(0.0, BuildLastMovementAt - BuildRunStartedAt);
        BuildRunStartedAt = -1.0;
        (bPickingRoom ? BuildPreviousPanel : BuilderPanel) = EBuilderPanel::TestResults;
        if (!bPickingRoom)
        {
            bPlayCardVisible = false;
        }
        PlayCardReadyAt = Now + 0.64;
        PlayFeedback(EFeedback::Clear, Camera->GetComponentLocation());
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE BUILD TRIAL COMPLETE %d/%d IN %.2fs"),
            BuildFallen, Toys.CountBuildDominoes(), BuildRunSeconds);
    }
}

void AWorkshopPawn::ActivateBuilderAction(UChildlikeToyScene& Toys, EPlayAction Action, int32 Payload)
{
    auto Notice = [this](FString Text)
    {
        BuilderNotice = MoveTemp(Text);
        BuilderNoticeUntil = GetWorld()->GetTimeSeconds() + 2.6;
    };
    const auto SaveLayout = [&]()
    {
        if (!Toys.SaveBuildLayout(BuildViewRoom))
        {
            Notice(TEXT("当前布局暂未保存"));
        }
    };
    switch (Action)
    {
    case EPlayAction::StartShowcase:
    case EPlayAction::ShowcaseChoose:
    case EPlayAction::ShowcaseRooms:
    case EPlayAction::ShowcaseVisit:
    case EPlayAction::ShowcaseCameraMenu:
    case EPlayAction::ShowcaseSetCamera:
    case EPlayAction::ShowcaseLaunch:
    case EPlayAction::ShowcaseReplay:
    case EPlayAction::ShowcaseRelease:
    case EPlayAction::ShowcaseContinue:
    case EPlayAction::BuilderRoom:
    case EPlayAction::BuilderVisit:
    case EPlayAction::BuilderExit:
    case EPlayAction::BuilderTest:
    case EPlayAction::BuilderReset:
        PlayCardReadyAt = GetWorld()->GetTimeSeconds() + 0.64;
        break;
    default:
        break;
    }

    switch (Action)
    {
    case EPlayAction::StartShowcase:
        LeaveChain(Toys);
        PutToyBack(Toys);
        Trials.Leave(Toys);
        BuilderPanel = EBuilderPanel::ShowcasePicker;
        bPlayCardVisible = false;
        break;
    case EPlayAction::ShowcaseChoose:
        Toys.OpenShowcase(static_cast<EShowcaseLayout>(Payload));
        BuilderPanel = EBuilderPanel::Showcase;
        bPlayedShowcaseBell = bShowcaseRooms = bShowcaseCameraMenu = false;
        ShowcaseCamera = EShowcaseCamera::Fixed;
        ShowcaseViewRoom = 0;
        MoveToBuildView(Toys.GetShowcaseView(0));
        break;
    case EPlayAction::ShowcaseReplay:
        Toys.ResetShowcase();
        bPlayedShowcaseBell = false;
        [[fallthrough]];
    case EPlayAction::ShowcaseLaunch:
        if (Toys.LaunchShowcase())
        {
            CollapsePlaybackMenu();
            SetShowcaseCamera(Toys, static_cast<EShowcaseCamera>(Journey->PreferredShowcaseCamera));
            PlayFeedback(EFeedback::Touch, Toys.GetShowcaseButtonLocation());
        }
        break;
    case EPlayAction::ShowcaseReset:
        Toys.ResetShowcase();
        bPlayedShowcaseBell = false;
        break;
    case EPlayAction::ShowcaseCameraMenu:
        bShowcaseCameraMenu = !bShowcaseCameraMenu;
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SHOWCASE CAMERA MENU %d"), bShowcaseCameraMenu);
        break;
    case EPlayAction::ShowcaseSetCamera:
        if (Payload >= int32(EShowcaseCamera::Fixed) && Payload <= int32(EShowcaseCamera::Overview))
        {
            SetShowcaseCamera(Toys, static_cast<EShowcaseCamera>(Payload));
            if (Journey->PreferredShowcaseCamera != uint8(Payload))
            {
                Journey->PreferredShowcaseCamera = uint8(Payload);
                SaveJourney();
            }
        }
        break;
    case EPlayAction::ShowcaseRooms:
        bShowcaseRooms = !bShowcaseRooms;
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SHOWCASE ROOM MENU %d"), bShowcaseRooms);
        break;
    case EPlayAction::ShowcaseVisit:
        if (Payload >= 0 && Payload < Toys.GetShowcaseRoomCount())
        {
            ShowcaseViewRoom = Payload;
            bShowcaseRooms = false;
            MoveToBuildView(Toys.GetShowcaseView(Payload));
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SHOWCASE VIEW %d"), Payload);
        }
        break;
    case EPlayAction::ShowcaseRelayMode:
        Toys.ToggleShowcaseRelays();
        break;
    case EPlayAction::ShowcaseRelease:
        if (Toys.ReleaseShowcaseRelay(Payload))
        {
            CollapsePlaybackMenu();
            PlayFeedback(EFeedback::Progress, Camera->GetComponentLocation());
        }
        break;
    case EPlayAction::ShowcaseContinue:
        if (Toys.ContinueShowcase())
        {
            CollapsePlaybackMenu();
            PlayFeedback(EFeedback::Touch, Camera->GetComponentLocation());
        }
        break;
    case EPlayAction::StartBuilder:
        if (bJourneyActive)
        {
            LeaveJourney(Toys);
        }
        LeaveChain(Toys);
        PutToyBack(Toys);
        Trials.Leave(Toys);
        Toys.ShowBuildRooms(true, true);
        BuilderPanel = EBuilderPanel::Materials;
        BuilderNotice.Reset();
        if (!Toys.LoadBuildLayout(BuildViewRoom))
        {
            Notice(TEXT("布局存档无法读取"));
        }
        MoveToBuildView(Toys.GetHouseView(BuildViewRoom));
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE BUILDER OPEN"));
        break;
    case EPlayAction::BuilderMaterials:
        BuilderPanel = EBuilderPanel::Materials;
        bBuildLineStarted = false;
        BuildRunStartedAt = -1.0;
        break;
    case EPlayAction::BuilderFurniture: BuilderPanel = EBuilderPanel::Furniture; break;
    case EPlayAction::BuilderChoose:
        BuilderPiece = static_cast<EWorkshopPiece>(Payload);
        BuilderPanel = EBuilderPanel::Placing;
        bBuildLineMode = BuilderPiece == EWorkshopPiece::Domino;
        bBuildLineStarted = false;
        BuilderNotice.Reset();
        break;
    case EPlayAction::BuilderRotate: BuildYawStep = (BuildYawStep + 1) % 8; break;
    case EPlayAction::BuilderVariant:
        if (BuilderPiece == EWorkshopPiece::Board)
        {
            BuildSlope = (BuildSlope + 1) % 3;
            const int32 Degrees[] = {0, 10, 18};
            Notice(FString::Printf(TEXT("坡度 %d 度"), Degrees[BuildSlope]));
        }
        else
        {
            BuildColor = (BuildColor + 1) % 6;
            const TCHAR* Colors[] = {TEXT("红色"), TEXT("蓝色"), TEXT("绿色"), TEXT("紫色"), TEXT("黄色"), TEXT("橙色")};
            Notice(FString::Printf(TEXT("已选%s骨牌"), Colors[BuildColor]));
        }
        break;
    case EPlayAction::BuilderToggleLine:
        bBuildLineMode = !bBuildLineMode;
        bBuildLineStarted = false;
        BuilderNotice.Reset();
        break;
    case EPlayAction::BuilderPlace:
        if (!bBuildPoseValid)
        {
            break;
        }
        if (bBuildLineMode && !bBuildLineStarted)
        {
            bBuildLineStarted = true;
            BuildLineStart = BuildSurface;
            Notice(TEXT("已定起点，瞄准同一表面的终点"));
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE BUILDER LINE START %s"), *BuildLineStart.ToCompactString());
            break;
        }
        if (bBuildLineStarted)
        {
            const int32 Count = Toys.BuildDominoLine(BuildLineStart, BuildSurface, BuildColor);
            if (Count > 0)
            {
                bBuildLineStarted = false;
                PlayFeedback(EFeedback::Touch, BuildSurface);
                Notice(FString::Printf(TEXT("铺好 %d 块骨牌"), Count));
                SaveLayout();
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE BUILDER LINE COUNT %d FROM %s TO %s"),
                    Count, *BuildLineStart.ToCompactString(), *BuildSurface.ToCompactString());
            }
            else
            {
                Notice(TEXT("路线受阻，请换一个终点"));
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE BUILDER LINE BLOCKED FROM %s TO %s"),
                    *BuildLineStart.ToCompactString(), *BuildSurface.ToCompactString());
            }
        }
        else if (Toys.AddBuildPiece(BuilderPiece, BuildPose, BuildColor))
        {
            PlayFeedback(EFeedback::Touch, BuildSurface);
            Notice(FString::Printf(TEXT("已放好%s"), BuildPieceName(BuilderPiece)));
            SaveLayout();
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE BUILDER PLACED TYPE %d AT %s"),
                int32(BuilderPiece), *BuildPose.GetLocation().ToCompactString());
        }
        else
        {
            Notice(TEXT("这里放不下，试试别处"));
        }
        break;
    case EPlayAction::BuilderUndo:
        if (bBuildLineStarted)
        {
            bBuildLineStarted = false;
            Notice(TEXT("已取消起点"));
        }
        else if (Toys.UndoBuild())
        {
            Notice(TEXT("已撤销上一步"));
            SaveLayout();
        }
        break;
    case EPlayAction::BuilderTest:
        if (!Toys.HasBuildStarter())
        {
            break;
        }
        Toys.SetBuildPhysics(true);
        BuilderPanel = EBuilderPanel::Testing;
        BuildRunStartedAt = -1.0;
        BuildFallen = 0;
        bBuildLineStarted = false;
        BuilderNotice.Reset();
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE BUILDER TEST PIECES %d"), Toys.CountBuiltPieces());
        break;
    case EPlayAction::BuilderStrike:
        if (Toys.StartBuildRun(Payload))
        {
            const double Now = GetWorld()->GetTimeSeconds();
            if (BuildRunStartedAt < 0.0)
            {
                BuildRunStartedAt = Now;
            }
            BuildLastMovementAt = Now;
            BuildNextSampleAt = Now + 0.18;
            BuilderNotice.Reset();
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE BUILDER STARTED TYPE %d ITEM %d"),
                int32(Toys.GetBuiltPieceType(Payload)), Payload);
        }
        break;
    case EPlayAction::BuilderReset:
        Toys.SetBuildPhysics(true);
        BuildRunStartedAt = -1.0;
        BuildFallen = 0;
        Notice(TEXT("器材已归位"));
        break;
    case EPlayAction::BuilderRoom:
        bPlayCardVisible = false;
        if (BuilderPanel == EBuilderPanel::Rooms)
        {
            BuilderPanel = BuildPreviousPanel;
            break;
        }
        BuildPreviousPanel = BuilderPanel;
        BuilderPanel = EBuilderPanel::Rooms;
        Toys.PreviewBuildPiece(EWorkshopPiece::None, nullptr);
        break;
    case EPlayAction::BuilderVisit:
        if (Payload >= 0 && Payload < Toys.HouseViewCount)
        {
            BuildViewRoom = Payload;
            BuilderPanel = BuildPreviousPanel;
            MoveToBuildView(Toys.GetHouseView(Payload));
            Notice(FString::Printf(TEXT("已到%s"), Toys.GetHouseRoomName(Payload)));
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE BUILDER ROOM %d"), Payload);
        }
        break;
    case EPlayAction::BuilderExit:
        if (BuilderPanel == EBuilderPanel::Showcase)
        {
            SetShowcaseCamera(Toys, EShowcaseCamera::Fixed);
            Toys.CloseShowcase();
            BuilderPanel = EBuilderPanel::ShowcasePicker;
        }
        else
        {
            if (BuilderPanel != EBuilderPanel::ShowcasePicker)
            {
                SaveLayout();
            }
            Toys.ShowBuildRooms(false);
            BuilderPanel = EBuilderPanel::Closed;
        }
        bBuildLineStarted = false;
        BuildRunStartedAt = -1.0;
        SetActorLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
        bPlayCardVisible = false;
        break;
    default: break;
    }

    if (Action == EPlayAction::BuilderMaterials && BuilderPanel == EBuilderPanel::Materials)
    {
        Toys.SetBuildPhysics(false);
    }
}
