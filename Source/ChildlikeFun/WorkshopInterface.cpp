#include "WorkshopGameMode.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "MotionControllerComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "ToyScene.h"
#include "WorkshopProgress.h"

namespace
{
using EPhase = FWorkshopTrials::EPhase;

constexpr FColor Cream(250, 239, 213);
constexpr FColor Copper(245, 189, 104);
constexpr FColor Mint(150, 239, 202);
constexpr FColor Muted(194, 203, 201);
constexpr double PlaybackMenuTimeout = 3.5;

void SetCaption(UTextRenderComponent& Label, const FString& Caption)
{
    if (!Label.Text.ToString().Equals(Caption))
    {
        Label.SetText(FText::FromString(Caption));
    }
}

UMaterialInstanceDynamic* Tint(UStaticMeshComponent& Plate, FColor Color)
{
    UMaterialInstanceDynamic* Material = Plate.CreateDynamicMaterialInstance(0);
    if (Material)
    {
        Material->SetVectorParameterValue(TEXT("Tint"), FLinearColor(Color));
    }
    return Material;
}

FVector CardHalfExtent(const FQuat& Rotation, bool bTab)
{
    return Rotation.GetRightVector().GetAbs() * (bTab ? 13.5 : 31.0)
        + Rotation.GetUpVector().GetAbs() * (bTab ? 3.5 : 16.5) + FVector(1.5);
}
}

struct AWorkshopPawn::FPlayCardContent
{
    struct FChoice
    {
        const TCHAR* Label;
        EPlayAction Action;
        bool bEnabled;
        int32 Payload;
    };

    FString Title;
    FString Detail;
    TArray<FChoice, TInlineAllocator<8>> Choices;

    void Add(const TCHAR* Label, EPlayAction Action, bool bEnabled = true, int32 Payload = INDEX_NONE)
    {
        Choices.Add({Label, Action, bEnabled, Payload});
    }
};

void AWorkshopPawn::CreatePlayCard(UStaticMesh* Mesh, UMaterialInterface* Material)
{
    PlayCard = CreateDefaultSubobject<USceneComponent>(TEXT("PlayCard"));
    PlayCard->SetupAttachment(GetRootComponent());
    PlayCard->SetAbsolute(true, true, true);

    auto MakePlate = [this, Mesh, Material](FName Name)
    {
        UStaticMeshComponent* Plate = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Plate->SetupAttachment(PlayCard);
        Plate->SetStaticMesh(Mesh);
        Plate->SetMaterial(0, Material);
        Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Plate->SetCastShadow(false);
        return Plate;
    };
    auto MakeText = [this](FName Name, float Size, FColor Color)
    {
        UTextRenderComponent* Text = CreateDefaultSubobject<UTextRenderComponent>(Name);
        Text->SetupAttachment(PlayCard);
        Text->SetHorizontalAlignment(EHTA_Center);
        Text->SetVerticalAlignment(EVRTA_TextCenter);
        Text->SetTextRenderColor(Color);
        Text->SetWorldSize(Size);
        Text->SetCastShadow(false);
        return Text;
    };

    CardBackground = MakePlate(TEXT("CardBackground"));
    CardAccent = MakePlate(TEXT("CardAccent"));
    CardAccent->SetRelativeLocation(FVector(-0.36, 0, 14.45));
    CardTitle = MakeText(TEXT("CardTitle"), 3.45f, Copper);
    CardTitle->SetRelativeLocation(FVector(0.68, 0, 10.35));
    CardDetail = MakeText(TEXT("CardDetail"), 2.41f, Cream);
    CardDetail->SetRelativeLocation(FVector(0.68, 0, 5.82));
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(CardButtons); ++Index)
    {
        CardButtons[Index] = MakePlate(FName(*FString::Printf(TEXT("CardButton%d"), Index)));
        CardButtonText[Index] = MakeText(FName(*FString::Printf(TEXT("CardButtonText%d"), Index)), 2.62f, Cream);
    }
    PlayCard->SetHiddenInGame(true, true);
}

void AWorkshopPawn::InitializeInterface()
{
    if (UMaterialInterface* Fade = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/RoomBoundaryFade.RoomBoundaryFade")))
    {
        RoomFadeMaterial = RoomFadePlane->CreateDynamicMaterialInstance(0, Fade);
    }
    if (UFont* Font = LoadObject<UFont>(nullptr, TEXT("/Game/Fonts/WorkshopChinese.WorkshopChinese")))
    {
        ToyLabel->SetFont(Font);
        CardTitle->SetFont(Font);
        CardDetail->SetFont(Font);
        for (UTextRenderComponent* Button : CardButtonText)
        {
            Button->SetFont(Font);
        }
    }
    Tint(*ToyLabelPlate, FColor(20, 27, 28));
    Tint(*CardBackground, FColor(24, 31, 33));
    Tint(*CardAccent, Copper);
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(ConfirmSparks); ++Index)
    {
        Tint(*ConfirmSparks[Index], Index % 2 == 0 ? Copper : Mint);
    }
    Tint(*GazeDot, FColor(251, 253, 255));
    Tint(*GazeDotOutline, FColor(17, 23, 26));
    UMaterialInterface* Base = CardButtons[0]->GetMaterial(0);
    IdleButtonMaterial = Tint(*CardButtons[0], FColor(44, 65, 67));
    CardButtons[0]->SetMaterial(0, Base);
    FocusButtonMaterial = Tint(*CardButtons[0], FColor(86, 134, 120));
    CardButtons[0]->SetMaterial(0, Base);
    DisabledButtonMaterial = Tint(*CardButtons[0], FColor(37, 44, 45));
    CardButtons[0]->SetMaterial(0, Base);
    FeaturedButtonMaterial = Tint(*CardButtons[0], FColor(29, 106, 89));

    const TCHAR* SoundNames[] = {TEXT("Touch"), TEXT("Progress"), TEXT("Clear"), TEXT("Miss"), TEXT("Bell")};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(FeedbackSounds); ++Index)
    {
        FeedbackSounds[Index] = LoadObject<USoundBase>(nullptr,
            *FString::Printf(TEXT("/Game/Audio/%s.%s"), SoundNames[Index], SoundNames[Index]));
    }
    FeedbackAttenuation = NewObject<USoundAttenuation>(this);
    FeedbackAttenuation->Attenuation.bSpatialize = true;
    FeedbackAttenuation->Attenuation.AttenuationShapeExtents = FVector(55);
    FeedbackAttenuation->Attenuation.FalloffDistance = 235.0f;
}

void AWorkshopPawn::PlayFeedback(EFeedback Feedback, const FVector& Location) const
{
    if (USoundBase* Sound = FeedbackSounds[int32(Feedback)])
    {
        UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, 0.72f, 1.0f, 0.0f, FeedbackAttenuation);
    }
}

AWorkshopPawn::FPlayCardContent AWorkshopPawn::DescribePlayCard(const UChildlikeToyScene& Toys, bool bBusy) const
{
    FPlayCardContent Card;
    if (Toys.IsRaceOpen())
    {
        Card.Title = bNewRaceRecord ? TEXT("刷新本机纪录") : Toys.IsRaceFinished() ? TEXT("计时完成") : TEXT("遥控赛车");
        Card.Detail = RaceTimeCaption(Toys);
        if (!Toys.IsRaceFinished())
        {
            Card.Add(TEXT("油门"), EPlayAction::RaceGo);
            Card.Add(TEXT("刹车"), EPlayAction::RaceBrake);
            Card.Add(TEXT("倒车"), EPlayAction::RaceReverse);
            Card.Add(bRaceAssist ? TEXT("辅助开") : TEXT("辅助关"), EPlayAction::RaceAssist);
            Card.Add(TEXT("左转"), EPlayAction::RaceSteer, true, -1);
            Card.Add(TEXT("右转"), EPlayAction::RaceSteer, true, 1);
        }
        Card.Add(Toys.IsRaceFinished() ? TEXT("再跑一次") : TEXT("重摆"), EPlayAction::RaceReset);
        Card.Add(TEXT("回主页"), EPlayAction::LeaveRace);
        return Card;
    }
    if (bJourneySummary)
    {
        Card.Title = TEXT("开园路线完成");
        Card.Detail = bJourneySaveFailed ? TEXT("进度待保存") : FString::Printf(TEXT("玩具 %.1f 秒 · 全屋 %.1f 秒"),
            Journey->ToySeconds, Journey->HouseSeconds);
        Card.Add(TEXT("自由搭建"), EPlayAction::StartBuilder);
        Card.Add(TEXT("再走一遍"), EPlayAction::RestartJourney);
        Card.Add(TEXT("回主页"), EPlayAction::LeaveJourney);
        return Card;
    }
    if (BuilderPanel == EBuilderPanel::ShowcasePicker)
    {
        Card.Title = TEXT("机关模板");
        Card.Detail = TEXT("床面、桌面、斜坡和跨房间接力");
        Card.Add(Toys.GetShowcaseName(EShowcaseLayout::Festival), EPlayAction::ShowcaseChoose, true, int32(EShowcaseLayout::Festival));
        Card.Add(Toys.GetShowcaseName(EShowcaseLayout::Waves), EPlayAction::ShowcaseChoose, true, int32(EShowcaseLayout::Waves));
        Card.Add(Toys.GetShowcaseName(EShowcaseLayout::Stars), EPlayAction::ShowcaseChoose, true, int32(EShowcaseLayout::Stars));
        Card.Add(Toys.GetShowcaseName(EShowcaseLayout::Echo), EPlayAction::ShowcaseChoose, true, int32(EShowcaseLayout::Echo));
        Card.Add(TEXT("返回"), EPlayAction::BuilderExit);
        return Card;
    }
    if (BuilderPanel == EBuilderPanel::Showcase)
    {
        const EShowcaseStage Stage = Toys.GetShowcaseStage();
        const bool bHouse = Toys.GetShowcaseLayout() != EShowcaseLayout::Echo;
        const bool bFollowing = IsFollowingShowcase();
        const int32 ArmedRoom = Toys.GetShowcaseArmedRoom();
        if (bShowcaseCameraMenu)
        {
            Card.Title = TEXT("镜头模式");
            Card.Detail = FString::Printf(TEXT("当前：%s"), ShowcaseCameraName(ShowcaseCamera));
            for (EShowcaseCamera Mode : {EShowcaseCamera::Close, EShowcaseCamera::Overview, EShowcaseCamera::Fixed})
            {
                Card.Add(ShowcaseCameraName(Mode), EPlayAction::ShowcaseSetCamera, true, int32(Mode));
            }
            Card.Add(TEXT("返回"), EPlayAction::ShowcaseCameraMenu);
            return Card;
        }
        if (bShowcaseRooms)
        {
            Card.Title = TEXT("选观景位置");
            Card.Detail = FString::Printf(TEXT("当前在%s"), Toys.GetShowcaseRoomName(ShowcaseViewRoom));
            Card.Add(TEXT("回起点"), EPlayAction::ShowcaseVisit, true, 0);
            for (int32 Room = 1; Room < Toys.GetShowcaseRoomCount(); ++Room)
            {
                Card.Add(Toys.GetShowcaseRoomName(Room), EPlayAction::ShowcaseVisit, true, Room);
            }
            Card.Add(TEXT("返回"), EPlayAction::ShowcaseRooms);
            return Card;
        }

        Card.Title = bFollowing ? ShowcaseCameraName(ShowcaseCamera) : Toys.GetShowcaseName(Toys.GetShowcaseLayout());
        const TCHAR* Room = Toys.GetShowcaseRoomName(bFollowing ? FollowRoom : ShowcaseViewRoom);
        Card.Detail = FString::Printf(TEXT("%s  %d / %d"), Room, Toys.GetShowcaseFallenCount() / 10 * 10,
            Toys.GetShowcaseTileCount());
        if (Stage == EShowcaseStage::Ready)
        {
            const bool bSwing = Toys.GetShowcaseLayout() == EShowcaseLayout::Stars;
            Card.Detail = FString::Printf(TEXT("%d 块 · %s"), Toys.GetShowcaseTileCount(),
                bSwing ? TEXT("摆锤启动") : TEXT("放球启动"));
            Card.Add(bSwing ? TEXT("放摆锤") : TEXT("放玻璃球"), EPlayAction::ShowcaseLaunch);
        }
        else if (Stage == EShowcaseStage::Rung || Stage == EShowcaseStage::Stalled)
        {
            Card.Title = Stage == EShowcaseStage::Rung ? bHouse ? TEXT("全屋接力完成") : TEXT("终点铃响了")
                : TEXT("连锁停下了");
            if (Stage == EShowcaseStage::Rung)
            {
                Card.Detail = FString::Printf(TEXT("%d 块 · %.1f 秒"), Toys.GetShowcaseFallenCount(), Toys.GetShowcaseSeconds());
                if (bJourneyActive && Journey->Chapter == EWorkshopChapter::Complete)
                {
                    Card.Add(TEXT("查看通关"), EPlayAction::ResumeJourney);
                }
            }
            else
            {
                int32 StalledRoom, StalledTile;
                if (Toys.GetShowcaseStall(StalledRoom, StalledTile))
                {
                    Card.Detail = FString::Printf(TEXT("%s · 第 %d 块停下"), Toys.GetShowcaseRoomName(StalledRoom), StalledTile);
                    Card.Add(TEXT("从停点续推"), EPlayAction::ShowcaseContinue);
                }
            }
            Card.Add(TEXT("再跑一次"), EPlayAction::ShowcaseReplay);
        }
        if (ArmedRoom != INDEX_NONE)
        {
            if (Stage != EShowcaseStage::Stalled)
            {
                Card.Detail = FString::Printf(TEXT("%s待放行  %d / %d"), Toys.GetShowcaseRoomName(ArmedRoom),
                    Toys.GetShowcaseFallenCount() / 10 * 10, Toys.GetShowcaseTileCount());
            }
            Card.Add(TEXT("放行"), EPlayAction::ShowcaseRelease, true, ArmedRoom);
        }
        Card.Add(TEXT("镜头模式"), EPlayAction::ShowcaseCameraMenu);
        if (bFollowing)
        {
            Card.Add(TEXT("固定视角"), EPlayAction::ShowcaseSetCamera, true, int32(EShowcaseCamera::Fixed));
        }
        else
        {
            Card.Add(TEXT("选房间"), EPlayAction::ShowcaseRooms);
        }
        if (Stage == EShowcaseStage::Ready && bHouse)
        {
            Card.Add(Toys.UsesManualRelays() ? TEXT("改自动") : TEXT("改手动"), EPlayAction::ShowcaseRelayMode);
        }
        else if (Stage == EShowcaseStage::Rolling || Stage == EShowcaseStage::Tumbling || Stage == EShowcaseStage::AcrossDoor)
        {
            Card.Add(TEXT("重摆"), EPlayAction::ShowcaseReset);
        }
        Card.Add(bJourneyActive ? TEXT("回主页") : TEXT("模板"), bJourneyActive ? EPlayAction::LeaveJourney : EPlayAction::BuilderExit);
        return Card;
    }
    if (BuilderPanel != EBuilderPanel::Closed)
    {
        const bool bHasPieces = Toys.CountBuiltPieces() > 0;
        Card.Title = TEXT("自由搭建");
        const auto Piece = [&Card](const TCHAR* Label, EWorkshopPiece Kind)
        {
            Card.Add(Label, EPlayAction::BuilderChoose, true, int32(Kind));
        };
        switch (BuilderPanel)
        {
        case EBuilderPanel::Materials:
            Card.Detail = FString::Printf(TEXT("骨牌已用 %d / %d"), Toys.CountBuildDominoes(), Toys.MaxBuildDominoes);
            Piece(TEXT("骨牌"), EWorkshopPiece::Domino);
            Piece(TEXT("木板"), EWorkshopPiece::Board);
            Piece(TEXT("玻璃球"), EWorkshopPiece::Marble);
            Card.Add(TEXT("家具"), EPlayAction::BuilderFurniture);
            Card.Add(TEXT("试跑"), EPlayAction::BuilderTest, Toys.HasBuildStarter());
            Card.Add(TEXT("回主页"), EPlayAction::BuilderExit);
            break;
        case EBuilderPanel::Furniture:
            Card.Title = TEXT("家具");
            Card.Detail = TEXT("选一件，放到空地上");
            Piece(TEXT("矮凳"), EWorkshopPiece::Stool);
            Piece(TEXT("长凳"), EWorkshopPiece::Bench);
            Piece(TEXT("木柜"), EWorkshopPiece::Cabinet);
            Card.Add(TEXT("返回"), EPlayAction::BuilderMaterials);
            break;
        case EBuilderPanel::Placing:
            Card.Title = BuildPieceName(BuilderPiece);
            Card.Detail = bBuildLineMode ? (bBuildLineStarted ? TEXT("瞄准要连铺到的位置") : TEXT("在地面或平面上选择起点"))
                : TEXT("对准表面放置，可以连续摆放");
            Card.Add(TEXT("旋转"), EPlayAction::BuilderRotate, !bBuildLineMode);
            if (BuilderPiece == EWorkshopPiece::Domino)
            {
                Card.Add(TEXT("换色"), EPlayAction::BuilderVariant);
                Card.Add(bBuildLineMode ? TEXT("单块放置") : TEXT("连铺一排"), EPlayAction::BuilderToggleLine);
            }
            else if (BuilderPiece == EWorkshopPiece::Board)
            {
                Card.Add(TEXT("调坡度"), EPlayAction::BuilderVariant);
            }
            Card.Add(TEXT("撤销"), EPlayAction::BuilderUndo, bHasPieces || bBuildLineStarted);
            Card.Add(TEXT("选房间"), EPlayAction::BuilderRoom);
            Card.Add(TEXT("材料"), EPlayAction::BuilderMaterials);
            break;
        case EBuilderPanel::Testing:
            Card.Title = BuildRunStartedAt < 0.0 ? TEXT("试跑准备") : TEXT("正在试跑");
            Card.Detail = BuildRunStartedAt < 0.0 ? TEXT("瞄准骨牌推倒，或释放玻璃球")
                : FString::Printf(TEXT("已倒下 %d / %d 块"), BuildFallen, Toys.CountBuildDominoes());
            Card.Add(TEXT("重摆"), EPlayAction::BuilderReset);
            Card.Add(TEXT("继续搭建"), EPlayAction::BuilderMaterials);
            Card.Add(TEXT("选房间"), EPlayAction::BuilderRoom);
            Card.Add(TEXT("回主页"), EPlayAction::BuilderExit);
            break;
        case EBuilderPanel::TestResults:
            Card.Title = TEXT("试跑结束");
            Card.Detail = FString::Printf(TEXT("倒下 %d / %d 块 · %.1f 秒"), BuildFallen, Toys.CountBuildDominoes(), BuildRunSeconds);
            Card.Add(TEXT("再跑一次"), EPlayAction::BuilderTest);
            Card.Add(TEXT("继续搭建"), EPlayAction::BuilderMaterials);
            Card.Add(TEXT("选房间"), EPlayAction::BuilderRoom);
            Card.Add(TEXT("回主页"), EPlayAction::BuilderExit);
            break;
        case EBuilderPanel::Rooms:
            Card.Title = TEXT("全屋搭建");
            Card.Detail = FString::Printf(TEXT("当前在%s"), Toys.GetHouseRoomName(BuildViewRoom));
            Card.Add(TEXT("客厅"), EPlayAction::BuilderVisit, true, 0);
            for (int32 Room = 1; Room < Toys.HouseViewCount; ++Room)
            {
                Card.Add(Toys.GetHouseRoomName(Room), EPlayAction::BuilderVisit, true, Room);
            }
            Card.Add(TEXT("返回"), EPlayAction::BuilderRoom);
            break;
        default: break;
        }
        if (!BuilderNotice.IsEmpty() && GetWorld()->GetTimeSeconds() < BuilderNoticeUntil)
        {
            Card.Detail = BuilderNotice;
        }
        return Card;
    }
    if (ChainStage != EChainStage::Closed)
    {
        Card.Title = ChainLayout == 0 ? TEXT("多米诺连锁") : TEXT("多米诺连锁 · 反向路线");
        switch (ChainStage)
        {
        case EChainStage::SetBridge:
            Card.Detail = bHoldingBridge ? TEXT("把黄牌放进一个槽位") : TEXT("看向桌上的槽位，补入黄牌");
            Card.Add(TEXT("重摆"), EPlayAction::RetryChain);
            break;
        case EChainStage::Ready:
            Card.Detail = TEXT("瞄准车身推车，让骨牌撞响铃铛");
            if (bEmulatorGaze)
            {
                Card.Add(TEXT("推车"), EPlayAction::Push, !bBusy);
            }
            Card.Add(TEXT("调整黄牌"), EPlayAction::RefitBridge, !bBusy);
            break;
        case EChainStage::Tumbling:
            Card.Detail = FString::Printf(TEXT("已传递 %d / %d 块"), ChainProgress, Toys.ChainTileCount);
            break;
        case EChainStage::Rung:
            Card.Title = TEXT("铃铛响了");
            Card.Detail = FString::Printf(TEXT("连通 %d / %d 块骨牌"), ChainProgress, Toys.ChainTileCount);
            Card.Add(bJourneyActive ? TEXT("全屋终场") : TEXT("切换路线"), bJourneyActive ? EPlayAction::ResumeJourney : EPlayAction::NextChain);
            break;
        case EChainStage::Missed:
            Card.Title = TEXT("连锁停下了");
            Card.Detail = FString::Printf(TEXT("传递停在第 %d 块 / 共 %d 块"), ChainProgress, Toys.ChainTileCount);
            Card.Add(TEXT("再试一次"), EPlayAction::RetryChain);
            break;
        default: break;
        }
        Card.Add(bJourneyActive ? TEXT("回主页") : TEXT("退出"), bJourneyActive ? EPlayAction::LeaveJourney : EPlayAction::LeaveChain);
        return Card;
    }
    const EPhase Phase = Trials.Phase;
    if (Phase == EPhase::Results)
    {
        Card.Title = TEXT("四项挑战完成");
        Card.Detail = FString::Printf(TEXT("%.1f 秒"), Trials.GetRunSeconds());
        if (Trials.IsNewRecord())
        {
            Card.Detail += TEXT("   /   新纪录");
        }
        else if (Trials.GetBestSeconds() > 0.0f)
        {
            Card.Detail += FString::Printf(TEXT("   /   最佳 %.1f 秒"), Trials.GetBestSeconds());
        }
        Card.Add(bJourneyActive ? TEXT("桌面接力") : TEXT("再玩一轮"), bJourneyActive ? EPlayAction::ResumeJourney : EPlayAction::StartTrials);
        Card.Add(bJourneyActive ? TEXT("回主页") : TEXT("自由玩"), bJourneyActive ? EPlayAction::LeaveJourney : EPlayAction::LeaveTrials);
        return Card;
    }
    if (Phase == EPhase::Cleared)
    {
        const int32 Round = Trials.GetRound() + 1;
        Card.Title = TEXT("本关通过");
        Card.Detail = FString::Printf(TEXT("%d / %d   /   %s"), Round, FWorkshopTrials::RoundCount, Toys.ToyDisplayName(Trials.GetToy()));
        Card.Add(Round == FWorkshopTrials::RoundCount ? TEXT("查看成绩") : TEXT("下一关"), EPlayAction::NextTrial);
        Card.Add(bJourneyActive ? TEXT("回主页") : TEXT("自由玩"), bJourneyActive ? EPlayAction::LeaveJourney : EPlayAction::LeaveTrials);
        return Card;
    }

    const bool bTrial = Phase == EPhase::Playing;
    const int32 Toy = bTrial ? Trials.GetToy() : bEmulatorTableCar ? 2 : HeldToy;
    if (Toy == INDEX_NONE)
    {
        Card.Title = TEXT("童年乐园");
        const bool bStarted = Journey->Chapter != EWorkshopChapter::Toys || Journey->NextToyRound > 0;
        Card.Detail = bEmulatorGaze ? bPointerAim ? TEXT("鼠标瞄准，左键确认") : TEXT("注视确认 · 鼠标用眼手模式")
            : TEXT("瞄准按 A，或伸手捏取");
        Card.Add(Journey->Chapter == EWorkshopChapter::Complete ? TEXT("查看通关") : bStarted ? TEXT("继续游玩") : TEXT("开始游玩"),
            EPlayAction::ResumeJourney);
        Card.Add(TEXT("机关模板"), EPlayAction::StartShowcase);
        Card.Add(TEXT("自由搭建"), EPlayAction::StartBuilder);
        Card.Add(TEXT("多米诺连锁"), EPlayAction::StartChain);
        Card.Add(TEXT("四项挑战"), EPlayAction::StartTrials);
        Card.Add(TEXT("遥控赛车"), EPlayAction::StartRace);
        return Card;
    }

    Card.Title = bTrial ? FString::Printf(TEXT("%d / %d   %s"),
        Trials.GetRound() + 1, FWorkshopTrials::RoundCount, Toys.ToyDisplayName(Toy)) : Toys.ToyDisplayName(Toy);
    const bool bCanPlay = bEmulatorGaze && !bBusy;
    switch (Toy)
    {
    case 0:
        Card.Detail = bTrial ? FString::Printf(TEXT("空转后提手收球   %d / %d"),
            Trials.GetProgress(), FWorkshopTrials::YoYoReturns) : TEXT("向下甩出，空转后提手收球");
        if (!bTrial && HeldToy == 0 && YoYoPracticePage != INDEX_NONE)
        {
            const TCHAR* Category = Toys.YoYoTrickCategory(YoYoPracticePage);
            Card.Title = FString::Printf(TEXT("悠悠球花式 · %s"), Category);
            const bool bRewind = !Toys.IsYoYoInHand() && !Toys.IsYoYoTrickPlaying()
                && (YoYoPracticePage == 0 || !Toys.CanTugYoYo());
            Card.Detail = Toys.IsYoYoTrickPlaying() ? TEXT("示范中，请看手腕和光迹")
                : bRewind ? TEXT("选择重新绕线，准备下一次甩球") : TEXT("选择花式，观察发力和回收");
            for (int32 Row = 0; Row < Toys.YoYoTricksPerPage; ++Row)
            {
                const int32 Trick = YoYoPracticePage * Toys.YoYoTricksPerPage + Row;
                Card.Add(Toys.YoYoTrickName(Trick), EPlayAction::PracticeYoYo, !bBusy && Toys.CanStartYoYoTrick(Trick), Trick);
            }
            Card.Add(TEXT("下一组"), EPlayAction::YoYoTrickPage);
            Card.Add(bRewind ? TEXT("重新绕线") : TEXT("返回"), bRewind ? EPlayAction::RewindYoYo : EPlayAction::YoYoTricks);
            return Card;
        }
        if (HeldToy == 0 && bEmulatorGaze)
        {
            if (Toys.IsYoYoInHand())
            {
                Card.Add(TEXT("甩出"), EPlayAction::Play, bCanPlay);
            }
            else if (Toys.IsYoYoSleeping())
            {
                Card.Add(Toys.CanTugYoYo() ? TEXT("收球") : TEXT("已停转"), EPlayAction::Play, bCanPlay && Toys.CanTugYoYo());
                if (!bTrial)
                {
                    Card.Add(TEXT("遛狗"), EPlayAction::Walk, bCanPlay);
                    Card.Add(TEXT("钟摆"), EPlayAction::SwingYoYo, bCanPlay);
                }
            }
            else
            {
                Card.Add(TEXT("等待空转"), EPlayAction::Play, false);
            }
        }
        if (!bTrial && HeldToy == 0)
        {
            Card.Add(TEXT("花式示范"), EPlayAction::YoYoTricks, !bBusy);
            Card.Add(TEXT("重新绕线"), EPlayAction::RewindYoYo, !bBusy && !Toys.IsYoYoTrickPlaying() && !Toys.IsYoYoInHand());
        }
        break;
    case 1:
        Card.Detail = bTrial ? FString::Printf(TEXT("直立旋转   %.1f / %.1f 秒"),
            Trials.GetSpinTime(), FWorkshopTrials::TopSeconds) : TEXT("靠近桌面捻动陀螺柄");
        if (HeldToy == 1 && bEmulatorGaze)
        {
            Card.Add(TEXT("旋转"), EPlayAction::Play, bCanPlay);
            if (!bTrial)
            {
                Card.Add(TEXT("慢捻"), EPlayAction::SlowTop, bCanPlay);
            }
        }
        break;
    case 2:
        if (bTrial)
        {
            Card.Detail = Trials.DidMiss() ? TEXT("偏离标线，重摆后再试") :
                FString::Printf(TEXT("滚过两道标线   %d / %d"), Trials.GetProgress(), FWorkshopTrials::CarGateCount);
            if (bEmulatorGaze)
            {
                Card.Add(TEXT("推车"), EPlayAction::Push, bCanPlay && !Trials.DidMiss());
                Card.Add(TEXT("轻推"), EPlayAction::Tap, bCanPlay && !Trials.DidMiss());
            }
        }
        else
        {
            Card.Detail = TEXT("从车尾推行，也可以掉头");
            if (bEmulatorGaze)
            {
                Card.Add(TEXT("掉头"), EPlayAction::TurnCar, bCanPlay);
                Card.Add(TEXT("推车"), EPlayAction::Push, bCanPlay);
            }
            Card.Add(TEXT("前往赛道"), EPlayAction::StartRace, !bBusy);
        }
        break;
    case 3:
        if (bTrial && Toys.GetCubeMoves() < 3)
        {
            Card.Detail = TEXT("先向右转动黄面");
        }
        else if (bTrial)
        {
            Card.Detail = Toys.GetCubeMoves() == 3 ? TEXT("再向左转动橙面") : TEXT("复原六个面的颜色");
        }
        else
        {
            Card.Detail = FString::Printf(TEXT("拨动色层 · %d 步"), Toys.GetCubeMoves());
        }
        if (HeldToy == 3 && bEmulatorGaze)
        {
            Card.Detail += FString::Printf(TEXT("   /   %s"), UChildlikeToyScene::FaceDisplayName(CubeFace));
            Card.Add(TEXT("换面"), EPlayAction::CubeFace, bCanPlay);
            Card.Add(TEXT("左转"), EPlayAction::Reverse, bCanPlay && !Toys.IsCubeTurning());
            Card.Add(TEXT("右转"), EPlayAction::Play, bCanPlay && !Toys.IsCubeTurning());
        }
        break;
    default: break;
    }

    if (bTrial)
    {
        if (HeldToy == INDEX_NONE && Toy != 2 && bEmulatorGaze)
        {
            const bool bStillSpinning = Toy == 1 && Toys.IsTopSpinningOnTable();
            Card.Add(bStillSpinning ? TEXT("正在旋转") : TEXT("拿起"), EPlayAction::Pickup, bCanPlay && !bStillSpinning);
        }
        Card.Add(TEXT("重摆"), EPlayAction::RetryTrial);
        Card.Add(bJourneyActive ? TEXT("回主页") : TEXT("退出"), bJourneyActive ? EPlayAction::LeaveJourney : EPlayAction::LeaveTrials);
    }
    else
    {
        Card.Add(bEmulatorTableCar ? TEXT("结束") : TEXT("放回桌上"), EPlayAction::PutBack, !bBusy);
        if (Toy == 3)
        {
            Card.Add(TEXT("三步练习"), EPlayAction::PracticeCube, !bBusy && !Toys.IsCubeTurning());
            Card.Add(TEXT("进阶打乱"), EPlayAction::ScrambleCube, !bBusy && !Toys.IsCubeTurning());
            Card.Add(TEXT("撤销一步"), EPlayAction::UndoCube, !bBusy && Toys.CanUndoCubeTurn());
        }
    }
    return Card;
}

int32 AWorkshopPawn::FindAimedToy(const UChildlikeToyScene& Toys, double& Depth) const
{
    if (bControllingRace || bJourneySummary || HeldToy != INDEX_NONE || bEmulatorTableCar || ChainStage != EChainStage::Closed || BuilderPanel != EBuilderPanel::Closed
        || Trials.Phase == EPhase::Cleared || Trials.Phase == EPhase::Results)
    {
        return INDEX_NONE;
    }

    const FVector Eye = Camera->GetComponentLocation();
    const FVector Forward = InteractionDirection;
    constexpr double AimRadii[] = {8.8, 9.4, 13.8, 9.1};
    double Best = 1.0;
    int32 Result = INDEX_NONE;
    for (int32 Toy = 0; Toy < UE_ARRAY_COUNT(AimRadii); ++Toy)
    {
        if (Trials.Phase == EPhase::Playing && Toy != Trials.GetToy())
        {
            continue;
        }
        const FVector Delta = Toys.GetToyCenter(Toy) - Eye;
        const double AlongView = Delta | Forward;
        const double Radius = AimRadii[Toy] * (Toy == FocusedToy ? 1.17 : 1.0);
        const double Error = (Delta - AlongView * Forward).SizeSquared() / FMath::Square(Radius);
        if (AlongView > 0.0 && AlongView < 350.0 && Error < Best)
        {
            Best = Error;
            Result = Toy;
            Depth = AlongView - AimRadii[Toy];
        }
    }
    return Result;
}

AWorkshopPawn::EPlayAction AWorkshopPawn::GetPrimaryToyAction(const UChildlikeToyScene& Toys) const
{
#if PLATFORM_ANDROID
    if (bEmulatorGaze && HandMovements.IsEmpty() && !Toys.IsYoYoTrickPlaying() && YoYoPracticePage == INDEX_NONE)
    {
        if (ChainStage == EChainStage::Ready || (ChainStage == EChainStage::Closed && HeldToy == 2)
            || bEmulatorTableCar || (Trials.Phase == EPhase::Playing && Trials.GetToy() == 2 && !Trials.DidMiss()))
        {
            return EPlayAction::Push;
        }
        if (Trials.Phase == EPhase::Cleared || Trials.Phase == EPhase::Results)
        {
            return EPlayAction::None;
        }
        if (HeldToy == 1 || (HeldToy == 0 && (Toys.IsYoYoInHand() || Toys.CanTugYoYo()))
            || (HeldToy == 3 && !Toys.IsCubeTurning()))
        {
            return EPlayAction::Play;
        }
    }
#endif
    return EPlayAction::None;
}

int32 AWorkshopPawn::FindCubeFace(const UChildlikeToyScene& Toys) const
{
    const FTransform Cube = Toys.GetCubePose();
    const FVector Origin = Cube.InverseTransformPosition(Camera->GetComponentLocation());
    const FVector Ray = Cube.InverseTransformVector(InteractionDirection);
    double Nearest = TNumericLimits<double>::Max();
    int32 Result = INDEX_NONE;
    constexpr double Edge = 7.12;
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        if (FMath::Abs(Ray[Axis]) < 0.01)
        {
            continue;
        }
        const int32 Side = Ray[Axis] < 0.0 ? 1 : -1;
        const double Depth = (Side * Edge - Origin[Axis]) / Ray[Axis];
        FVector Point = Origin + Ray * Depth;
        Point[Axis] = 0;
        if (Depth > 0.0 && Depth < Nearest && Point.GetAbsMax() <= Edge)
        {
            Result = Axis * 2 + int32(Side < 0);
            Nearest = Depth;
        }
    }
    return Result;
}

void AWorkshopPawn::UpdateInteractionAim()
{
    InteractionDirection = Camera->GetForwardVector();
    const bool bWasPointer = bPointerAim;
    const bool bWasScreenPointer = bScreenPointerActive;
    bPointerAim = false;
    bScreenPointerActive = false;
    if (bEmulatorGaze)
    {
        const FHand* Hand = Hands[1].bTracked ? &Hands[1] : Hands[0].bTracked ? &Hands[0] : nullptr;
        const FVector Eye = Camera->GetComponentLocation();
        const FVector Pointer = Hand ? Hand->Pinch
            : EmulatorAimSource && EmulatorAimSource->IsTracked() ? EmulatorAimSource->GetComponentLocation() : Eye;
        const FVector Offset = Pointer - Eye;
        const FVector PicoAim = Offset.GetSafeNormal();
        const bool bHasPicoAim = Offset.SizeSquared() > FMath::Square(12.0) && (PicoAim | InteractionDirection) > 0.40;
        if (const APlayerController* Player = Cast<APlayerController>(GetController()))
        {
            float X, Y;
            const bool bHasMouse = Player->GetMousePosition(X, Y);
            if (bHasMouse)
            {
                const FVector2D Position(X, Y);
                if (LastViewportPointer.IsSet() && !Position.Equals(LastViewportPointer.GetValue(), 0.7))
                {
                    RecordScreenPointer(Position);
                }
                LastViewportPointer = Position;
            }
            else
            {
                LastViewportPointer.Reset();
            }
            const double IdleSeconds = GetWorld()->GetTimeSeconds() - ScreenPointerMovedAt;
            const bool bUseScreen = ScreenPointerMovedAt >= 0.0
                && (IdleSeconds < 2.0 || (bHasMouse && !bHasPicoAim));
            if (bUseScreen)
            {
                FVector Origin, Direction;
                if (Player->DeprojectScreenPositionToWorld(EmulatorPointer.X, EmulatorPointer.Y, Origin, Direction))
                {
                    InteractionDirection = Direction;
                    bPointerAim = bScreenPointerActive = true;
                }
            }
        }
        if (!bPointerAim && bHasPicoAim)
        {
            InteractionDirection = PicoAim;
            bPointerAim = true;
        }
    }
    if (bPointerAim != bWasPointer || bScreenPointerActive != bWasScreenPointer)
    {
        DwellSeconds = 0.0f;
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE EMULATOR POINTER SOURCE %s"),
            bScreenPointerActive ? TEXT("SCREEN") : bPointerAim ? TEXT("PICO AIM") : TEXT("HEAD"));
    }
}

AWorkshopPawn::EPlayCardLayout AWorkshopPawn::GetPlayCardLayout(const UChildlikeToyScene& Toys, double Now) const
{
    const bool bShowcase = BuilderPanel == EBuilderPanel::Showcase;
    const EShowcaseStage Stage = Toys.GetShowcaseStage();
    const bool bShowcasePlaying = bShowcase && (Stage == EShowcaseStage::Rolling
        || Stage == EShowcaseStage::Tumbling || Stage == EShowcaseStage::AcrossDoor);
    const bool bWatching = bShowcasePlaying || ChainStage == EChainStage::Tumbling
        || (BuilderPanel == EBuilderPanel::Testing && BuildRunStartedAt >= 0.0);
    if (bWatching)
    {
        return Now < PlaybackMenuUntil ? EPlayCardLayout::PlaybackPanel : EPlayCardLayout::PlaybackTab;
    }
    const bool bShowcaseResult = bShowcase && (Stage == EShowcaseStage::Rung || Stage == EShowcaseStage::Stalled);
    return bShowcaseResult || Toys.IsRaceOpen() || ChainStage == EChainStage::Rung || ChainStage == EChainStage::Missed
        || BuilderPanel == EBuilderPanel::TestResults ? EPlayCardLayout::PlaybackPanel : EPlayCardLayout::Standard;
}

void AWorkshopPawn::CollapsePlaybackMenu()
{
    PlaybackMenuUntil = 0.0;
    bShowcaseCameraMenu = bShowcaseRooms = false;
    HidePlayCard();
}

void AWorkshopPawn::UpdatePlayCard(UChildlikeToyScene& Toys, float Dt)
{
    UpdateInteractionAim();
    const FTransform View = Camera->GetComponentTransform();
    const FVector Eye = View.GetLocation();
    const FVector Forward = InteractionDirection;
    double Depth = 208.0;
    const int32 Toy = FindAimedToy(Toys, Depth);
    int32 Key = Toy;
    const bool bAimToPush = Toy == 2 && bEmulatorGaze && Trials.Phase == EPhase::Playing;
    AimedAction = Toy == INDEX_NONE ? EPlayAction::None : bAimToPush ? EPlayAction::Push : EPlayAction::Pickup;
    if (bAimToPush && Trials.DidMiss())
    {
        AimedAction = EPlayAction::None;
    }
    AimedActionToy = Toy;
    bOverCardControl = false;
    bool bBusy = false;
#if PLATFORM_ANDROID
    bBusy = !HandMovements.IsEmpty();
#endif
    FString WorldCaption;
    FVector WorldLabelLocation;
    const auto Hits = [Eye, Forward](const FVector& Center, double Radius)
    {
        const FVector Delta = Center - Eye;
        const double At = Delta | Forward;
        return At > 0.0 && At < 265.0 && (Delta - At * Forward).SizeSquared() < FMath::Square(Radius);
    };
    const auto ShowWorldAction = [&](EPlayAction Action, int32 Target, int32 Id, const FVector& Center, FString Text)
    {
        Key = Id;
        AimedAction = bBusy ? EPlayAction::None : Action;
        AimedActionToy = Target;
        Depth = ((Center - Eye) | Forward) - 5.0;
        WorldCaption = MoveTemp(Text);
        WorldLabelLocation = Center + FVector(0, 0, 12.5);
    };
    if (BuilderPanel != EBuilderPanel::Closed)
    {
        Key = UpdateBuilderAim(Toys, Depth, WorldCaption, WorldLabelLocation);
    }
    else if (ChainStage == EChainStage::SetBridge)
    {
        const int32 Slot = FindBridgeSlot(Toys, Eye, Forward);
        Toys.HighlightBridgeSlot(Slot);
        if (Slot != INDEX_NONE)
        {
            ShowWorldAction(EPlayAction::PlaceBridge, Slot, 20 + Slot, Toys.GetBridgeSlot(Slot).GetLocation(), TEXT("在此补牌"));
        }
    }
    else if (ChainStage == EChainStage::Ready && Hits(Toys.GetBridgeLocation(), 4.5))
    {
        ShowWorldAction(EPlayAction::RefitBridge, INDEX_NONE, 23, Toys.GetBridgeLocation(), TEXT("调整黄牌"));
    }
    else if (const EPlayAction Primary = GetPrimaryToyAction(Toys); Primary != EPlayAction::None)
    {
        const int32 Active = Primary == EPlayAction::Push ? 2 : HeldToy;
        const FVector Center = Active == 0 && !Toys.IsYoYoInHand() ? YoYoGrip().GetLocation() : Toys.GetToyCenter(Active);
        const int32 Face = Active == 3 ? FindCubeFace(Toys) : INDEX_NONE;
        if (Active == 3 ? Face != INDEX_NONE : Hits(Center, Active == 2 ? 11.4 : 8.3))
        {
            const TCHAR* Prompt = Active == 0 ? Toys.IsYoYoInHand() ? TEXT("甩出") : TEXT("收球")
                : Active == 1 ? TEXT("旋转") : TEXT("推车");
            FString Text = Active == 3 ? FString::Printf(TEXT("转动%s"), UChildlikeToyScene::FaceDisplayName(Face)) : Prompt;
            ShowWorldAction(Primary, Face, 10 + Active, Center, MoveTemp(Text));
        }
    }
    if (!bSimulatingHands || bEmulatorGaze || bControllingRace)
    {
        const double Now = GetWorld()->GetTimeSeconds();
        const EPlayCardLayout Layout = GetPlayCardLayout(Toys, Now);
        const bool bLayoutChanged = Layout != PlayCardLayout;
        const bool bTab = Layout == EPlayCardLayout::PlaybackTab;
        const bool bAtEdge = Layout != EPlayCardLayout::Standard;
        if (bLayoutChanged && bTab)
        {
            CollapsePlaybackMenu();
        }
        if (!bAtEdge)
        {
            PlaybackMenuUntil = 0.0;
        }
        PlayCardLayout = Layout;

        const bool bKeepCardAboveTable = BuilderPanel != EBuilderPanel::Closed || ChainStage != EChainStage::Closed;
        const bool bShowcase = BuilderPanel == EBuilderPanel::Showcase;
        const bool bFollowViewPitch = bShowcase || bControllingRace;
        const FRotator Angles = View.Rotator();
        // Only the collapsed tab follows the programmed camera. An open card stays where it was placed.
        const bool bTrackPlaybackView = bTab && bShowcase && IsFollowingShowcase() && FollowRoom != INDEX_NONE;
        const FQuat CardView = bTrackPlaybackView ? FRotator(ViewPitch + FollowHeadPitch, FollowYaw, 0).Quaternion()
            : bAtEdge ? FRotator(Angles.Pitch, Angles.Yaw, 0).Quaternion()
            : bFollowViewPitch ? FRotator(FMath::Clamp(Angles.Pitch, -47.0, 15.0), Angles.Yaw, 0).Quaternion()
            : bKeepCardAboveTable ? FRotator(0, Angles.Yaw, 0).Quaternion() : View.GetRotation();
        const FVector CardLocation = PlayCard->GetComponentLocation();
        const FQuat PanelRotation = PlayCard->GetComponentQuat();
        const double PreviousScale = PlayCard->GetComponentScale().X;
        const FVector Offset = View.InverseTransformPositionNoScale(CardLocation);
        const FVector ViewExtent = CardHalfExtent(View.GetRotation().Inverse() * PanelRotation, bTab) * PreviousScale;
        const double FarDepth = Offset.X + ViewExtent.X;
        const bool bOutOfView = FarDepth <= 0.0 || FMath::Abs(Offset.Y) > FarDepth * 0.94 + ViewExtent.Y
            || FMath::Abs(Offset.Z) > FarDepth * 0.70 + ViewExtent.Z;
        const double DistanceToPanel = (Eye - CardLocation) | PanelRotation.GetForwardVector();
        const FVector PreviousExtent = CardHalfExtent(PanelRotation, bTab) * PreviousScale;
        const bool bBlocked = RoomViewBounds.IsValid
            && (!RoomViewBounds.IsInsideOrOn(CardLocation - PreviousExtent) || !RoomViewBounds.IsInsideOrOn(CardLocation + PreviousExtent));
        if (!bPlayCardVisible || bLayoutChanged || bTrackPlaybackView || bBlocked || bOutOfView
            || DistanceToPanel < 38.0 * PreviousScale || Offset.SizeSquared() > FMath::Square(155.0))
        {
            const FVector Anchor = bTrackPlaybackView ? FollowAnchor : Eye;
            const FVector CardOffset = bAtEdge ? FVector(74.0, 32.0, bTab ? 23.0 : 16.0)
                : FVector(bFollowViewPitch ? 70.0 : 74.0, 0,
                bFollowViewPitch ? 13.0 : bKeepCardAboveTable ? 6.5 : 17.0);
            const FVector Delta = CardView.RotateVector(CardOffset);
            const FQuat Rotation = FRotationMatrix::MakeFromXZ(-CardView.GetForwardVector(), FVector::UpVector).ToQuat();
            const double LayoutScale = bAtEdge ? 0.66 : 1.0;
            double Scale = 1.0;
            if (RoomViewBounds.IsValid)
            {
                const FVector Extent = CardHalfExtent(Rotation, bTab) * LayoutScale;
                for (int32 Axis = 0; Axis < 3; ++Axis)
                {
                    if (const double Far = Delta[Axis] + Extent[Axis]; Far > 0.0)
                    {
                        Scale = FMath::Min(Scale, (RoomViewBounds.Max[Axis] - Anchor[Axis]) / Far);
                    }
                    if (const double Near = Delta[Axis] - Extent[Axis]; Near < 0.0)
                    {
                        Scale = FMath::Min(Scale, (RoomViewBounds.Min[Axis] - Anchor[Axis]) / Near);
                    }
                }
                Scale = FMath::Max(0.25, Scale);
            }
            PlayCard->SetWorldTransform(FTransform(Rotation, Anchor + Delta * Scale, FVector(Scale * LayoutScale)));
            PlayCard->SetHiddenInGame(false, true);
            bPlayCardVisible = true;
        }

        FPlayCardContent Card;
        if (bTab)
        {
            const int32 ArmedRoom = bShowcase ? Toys.GetShowcaseArmedRoom() : INDEX_NONE;
            if (ArmedRoom != INDEX_NONE)
            {
                Card.Add(TEXT("放行"), EPlayAction::ShowcaseRelease, true, ArmedRoom);
            }
            Card.Add(TEXT("菜单"), EPlayAction::TogglePlaybackMenu);
        }
        else
        {
            Card = DescribePlayCard(Toys, bBusy);
            if (bAtEdge && Now < PlaybackMenuUntil && Card.Choices.Num() < UE_ARRAY_COUNT(CardButtons))
            {
                Card.Add(TEXT("收起"), EPlayAction::TogglePlaybackMenu);
            }
        }
        CardBackground->SetHiddenInGame(bTab);
        CardAccent->SetHiddenInGame(bTab);
        CardTitle->SetHiddenInGame(bTab);
        CardDetail->SetHiddenInGame(bTab);
        SetCaption(*CardTitle, Card.Title);
        SetCaption(*CardDetail, Card.Detail);
        CardTitle->SetTextRenderColor(bJourneySummary || BuilderPanel == EBuilderPanel::TestResults
            || Trials.Phase == EPhase::Cleared || Trials.Phase == EPhase::Results
            || ChainStage == EChainStage::Rung || (bShowcase && Toys.GetShowcaseStage() == EShowcaseStage::Rung) ? Mint : Copper);
        const int32 Count = Card.Choices.Num();
        const bool bTwoRows = Count > 3;
        const int32 TopCount = bTwoRows ? (Count + 1) / 2 : Count;
        const double Width = TopCount == 4 ? 60.2 : FMath::Max(47.0, TopCount * 16.4 + 3.1);
        CardBackground->SetRelativeLocation(FVector(-1.10, 0, bTwoRows ? 1.3 : 5.0));
        CardBackground->SetRelativeScale3D(FVector(0.008, Width / 100.0, bTwoRows ? 0.28 : 0.206));
        CardAccent->SetRelativeScale3D(FVector(0.003, Width / 100.0, 0.0042));

        const FTransform Panel = PlayCard->GetComponentTransform();
        const FVector Normal = Panel.GetRotation().GetForwardVector();
        const double Facing = Forward | Normal;
        const double PanelDepth = Facing < -0.25 ? ((Panel.GetLocation() - Eye) | Normal) / Facing : -1.0;
        const FVector Point = Panel.InverseTransformPosition(Eye + Forward * PanelDepth);
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(CardButtons); ++Index)
        {
            const bool bVisible = Index < Count;
            CardButtons[Index]->SetHiddenInGame(!bVisible);
            CardButtonText[Index]->SetHiddenInGame(!bVisible);
            if (!bVisible)
            {
                continue;
            }

            const bool bBottom = Index >= TopCount;
            const int32 RowIndex = bBottom ? Index - TopCount : Index;
            const int32 PerRow = bBottom ? Count - TopCount : TopCount;
            const double ButtonWidth = bTab ? 12.0 : PerRow >= 4 ? 13.6 : PerRow == 3 ? 15.45 : PerRow == 2 ? 19.0 : 23.0;
            const double Y = (0.5 * (PerRow - 1) - RowIndex) * (ButtonWidth + 1.1);
            const double Z = bBottom ? -7.6 : 0.4;
            const bool bHit = PanelDepth > 38.0 * Panel.GetScale3D().X && FMath::Abs(Point.Y - Y) <= ButtonWidth * 0.5
                && FMath::Abs(Point.Z - Z) <= 3.43;
            const auto& Choice = Card.Choices[Index];
            CardButtons[Index]->SetRelativeLocation(FVector(-0.15, Y, Z));
            CardButtons[Index]->SetRelativeScale3D(FVector(0.008, ButtonWidth / 100.0, 0.067));
            CardButtonText[Index]->SetRelativeLocation(FVector(0.68, Y, Z));
            CardButtonText[Index]->SetTextRenderColor(Choice.bEnabled ? Cream : Muted);
            SetCaption(*CardButtonText[Index], Choice.Label);
            const bool bFeatured = Choice.Action == EPlayAction::ResumeJourney
                || Choice.Action == EPlayAction::ShowcaseChoose || Choice.Action == EPlayAction::ShowcaseLaunch
                || Choice.Action == EPlayAction::ShowcaseReplay || Choice.Action == EPlayAction::ShowcaseContinue
                || Choice.Action == EPlayAction::ShowcaseRelease;
            UMaterialInterface* Material = DisabledButtonMaterial;
            if (Choice.bEnabled)
            {
                Material = bHit ? FocusButtonMaterial.Get() : bFeatured ? FeaturedButtonMaterial.Get() : IdleButtonMaterial.Get();
            }
            if (CardButtons[Index]->GetMaterial(0) != Material)
            {
                CardButtons[Index]->SetMaterial(0, Material);
            }
            if (bHit)
            {
                Depth = PanelDepth - 2.0;
                Key = 4 + Index;
                AimedActionToy = Choice.Payload;
                if (Choice.Action == EPlayAction::Pickup && Trials.Phase == EPhase::Playing)
                {
                    AimedActionToy = Trials.GetToy();
                }
                AimedAction = Choice.bEnabled ? Choice.Action : EPlayAction::None;
                bOverCardControl = true;
            }
        }
        if (bAtEdge && !bTab && bOverCardControl && Now < PlaybackMenuUntil)
        {
            PlaybackMenuUntil = Now + PlaybackMenuTimeout;
        }
    }

    const int32 NewFocus = bOverCardControl ? INDEX_NONE : Toy;
    if (NewFocus != FocusedToy && NewFocus != INDEX_NONE)
    {
        const TCHAR* Prompt = bPointerAim ? bAimToPush ? TEXT("左键推车") : TEXT("左键拿起")
            : bAimToPush ? TEXT("注视车身推车") : bEmulatorGaze ? TEXT("点击玩具拿起")
            : bSimulatingHands ? TEXT("终端按 E 拿取") : TEXT("按 A、握把键或捏取");
        SetCaption(*ToyLabel, FString::Printf(TEXT("%s\n%s"), Toys.ToyDisplayName(NewFocus), Prompt));
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE FOCUS %s"), ToyName(NewFocus));
    }
    FocusedToy = NewFocus;
    const bool bWorldAction = !bOverCardControl && !WorldCaption.IsEmpty();
    const bool bShowLabel = bWorldAction || NewFocus != INDEX_NONE;
    ToyLabel->SetHiddenInGame(!bShowLabel);
    ToyLabelPlate->SetHiddenInGame(!bShowLabel);
    if (bShowLabel)
    {
        if (bWorldAction)
        {
            SetCaption(*ToyLabel, WorldCaption);
        }
        const FVector Label = bWorldAction ? WorldLabelLocation : Toys.GetToyCenter(NewFocus) + FVector(0, 0, 17);
        ToyLabel->SetWorldLocationAndRotation(Label, FRotationMatrix::MakeFromXZ(Eye - Label, FVector::UpVector).ToQuat());
    }

    const bool bCanActivate = AimedAction != EPlayAction::None;
    PlaceGazeDot(Depth, bCanActivate);
    GazeGap = Key == INDEX_NONE ? GazeGap + Dt : 0.0f;
    if ((Key != INDEX_NONE || GazeGap > 0.13f) && (Key != DwellKey || AimedAction != DwellAction || AimedActionToy != DwellPayload))
    {
        DwellKey = Key;
        DwellAction = AimedAction;
        DwellPayload = AimedActionToy;
        DwellSeconds = 0.0f;
    }
    const FVector TrackingAim = GetActorTransform().InverseTransformPositionNoScale(Eye + Forward * 70.0);
    if (FVector::DistSquared(TrackingAim, LastConfirmPoint) > FMath::Square(4.5))
    {
        bDwellConsumed = false;
    }
    const float HoldTime = AimedAction == EPlayAction::BuilderPlace ? 0.63f : AimedAction == EPlayAction::Pickup ? 0.55f :
        AimedAction == EPlayAction::RetryTrial || AimedAction == EPlayAction::LeaveTrials || AimedAction == EPlayAction::LeaveChain
            || AimedAction == EPlayAction::LeaveJourney || AimedAction == EPlayAction::RestartJourney
        ? 0.76f : 0.44f;
    const bool bDeliberateDwell = bOverCardControl || AimedAction != EPlayAction::Play;
    const bool bCanDwell = bEmulatorGaze && !bPointerAim && bCanActivate && bDeliberateDwell && !bDwellConsumed && !bBusy && !bWallFade
        && GetWorld()->GetTimeSeconds() >= PlayCardReadyAt;
    if (bCanDwell)
    {
        DwellSeconds += FMath::Min(Dt, 0.12f);
    }
    if (bCanDwell && DwellSeconds >= HoldTime)
    {
        ConfirmPlayCard(Toys);
    }
}

void AWorkshopPawn::HidePlayCard()
{
    PlayCard->SetHiddenInGame(true, true);
    ToyLabel->SetHiddenInGame(true, true);
    bPlayCardVisible = bOverCardControl = false;
    AimedAction = EPlayAction::None;
    AimedActionToy = DwellKey = INDEX_NONE;
    DwellAction = EPlayAction::None;
    DwellPayload = INDEX_NONE;
    DwellSeconds = GazeGap = 0.0f;
}

bool AWorkshopPawn::ConfirmPlayCard(UChildlikeToyScene& Toys)
{
    if (bWallFade)
    {
        return true;
    }
    if (AimedAction == EPlayAction::None)
    {
        if (bOverCardControl || bPointerAim || GetPlayCardLayout(Toys, GetWorld()->GetTimeSeconds()) != EPlayCardLayout::PlaybackTab)
        {
            return bOverCardControl;
        }
        AimedAction = EPlayAction::TogglePlaybackMenu;
    }
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now - LastConfirmTime >= 0.22)
    {
        LastConfirmTime = Now;
        LastConfirmPoint = GetActorTransform().InverseTransformPositionNoScale(
            Camera->GetComponentLocation() + InteractionDirection * 70.0);
        bDwellConsumed = true;
        DwellSeconds = 0;
        const EPlayAction Action = AimedAction;
        const int32 Toy = AimedActionToy;
        AimedAction = EPlayAction::None;
        StartConfirmEffect();
        ActivatePlayAction(Toys, Action, Toy);
    }
    return true;
}

void AWorkshopPawn::PutToyBack(UChildlikeToyScene& Toys)
{
    if (HeldToy != INDEX_NONE)
    {
        const int32 Toy = HeldToy;
        ReleaseHeldToy(Toys, false);
        Toys.ReturnToTable(Toy);
    }
    if (bEmulatorTableCar && !Toys.IsCarOnTable())
    {
        Toys.ReturnToTable(2);
    }
    bEmulatorTableCar = false;
    DwellSeconds = 0.0f;
#if PLATFORM_ANDROID
    StopEmulatorToyMotion();
#endif
}

void AWorkshopPawn::MoveTrial(UChildlikeToyScene& Toys, bool bRetry)
{
    PutToyBack(Toys);
    PlayCardReadyAt = GetWorld()->GetTimeSeconds() + 0.55;
    if (bRetry)
    {
        Trials.Retry(Toys);
    }
    else
    {
        Trials.Next(Toys);
    }
}

void AWorkshopPawn::ActivatePlayAction(UChildlikeToyScene& Toys, EPlayAction Action, int32 Toy)
{
    if (Action >= EPlayAction::StartRace && Action <= EPlayAction::LeaveRace)
    {
        ActivateRaceAction(Toys, Action, Toy);
        return;
    }
    if (Action >= EPlayAction::StartBuilder)
    {
        ActivateBuilderAction(Toys, Action, Toy);
        return;
    }
    switch (Action)
    {
    case EPlayAction::TogglePlaybackMenu:
        if (GetWorld()->GetTimeSeconds() < PlaybackMenuUntil)
        {
            CollapsePlaybackMenu();
        }
        else
        {
            PlaybackMenuUntil = GetWorld()->GetTimeSeconds() + PlaybackMenuTimeout;
        }
        break;
    case EPlayAction::ResumeJourney: ResumeJourney(Toys); break;
    case EPlayAction::RestartJourney:
        Journey->Chapter = EWorkshopChapter::Toys;
        Journey->NextToyRound = 0;
        Journey->ToySeconds = Journey->HouseSeconds = 0.0f;
        SaveJourney();
        ResumeJourney(Toys);
        break;
    case EPlayAction::LeaveJourney: LeaveJourney(Toys); break;
    case EPlayAction::Pickup:
#if PLATFORM_ANDROID
        if (bEmulatorGaze)
        {
            TakeEmulatorToy(Toys, Toy);
            break;
        }
#endif
        GrabToy(Toys, Toy, Hands[1].bTracked);
        break;
    case EPlayAction::PutBack:
#if PLATFORM_ANDROID
        if (bEmulatorGaze && HeldToy != INDEX_NONE)
        {
            ReturnEmulatorToy(Toys);
            break;
        }
#endif
        PutToyBack(Toys);
        break;
    case EPlayAction::StartTrials:
        LeaveChain(Toys);
        PutToyBack(Toys);
        Trials.Start(Toys);
        break;
    case EPlayAction::NextTrial: MoveTrial(Toys, false); break;
    case EPlayAction::RetryTrial: MoveTrial(Toys, true); break;
    case EPlayAction::LeaveTrials:
        PutToyBack(Toys);
        Trials.Leave(Toys);
        break;
    case EPlayAction::ScrambleCube: Toys.ScrambleCube(); break;
    case EPlayAction::PracticeCube: Toys.ScrambleCube(3); break;
    case EPlayAction::UndoCube: Toys.UndoCubeTurn(); break;
    case EPlayAction::YoYoTricks: YoYoPracticePage = YoYoPracticePage == INDEX_NONE ? 0 : INDEX_NONE; break;
    case EPlayAction::YoYoTrickPage: YoYoPracticePage = (YoYoPracticePage + 1) % Toys.YoYoTrickPages; break;
    case EPlayAction::PracticeYoYo: Toys.StartYoYoTrick(Toy); break;
    case EPlayAction::RewindYoYo:
        if (HeldToy == 0)
        {
            Toys.Grab(0, YoYoGrip());
        }
        break;
    case EPlayAction::StartChain:
        ChainLayout = 0;
        bPlayCardVisible = false;
        ResetChain(Toys);
        break;
    case EPlayAction::NextChain:
        ChainLayout = 1 - ChainLayout;
        ResetChain(Toys);
        break;
    case EPlayAction::PlaceBridge: PlaceChainBridge(Toys, Toy); break;
    case EPlayAction::RefitBridge: FinishBridgePlacement(Toys, INDEX_NONE); break;
    case EPlayAction::RetryChain: ResetChain(Toys); break;
    case EPlayAction::LeaveChain: LeaveChain(Toys); break;
    case EPlayAction::CubeFace:
        {
            // Put the visible front and top next to each other in the selector.
            constexpr int32 NextFace[] = {5, 4, 0, 1, 2, 3};
            CubeFace = NextFace[CubeFace];
            break;
        }
#if PLATFORM_ANDROID
    case EPlayAction::Play:
        if (HeldToy == 3 && Toy != INDEX_NONE)
        {
            CubeFace = Toy;
        }
        PlayHeldToyFromGaze(Toys, 1);
        break;
    case EPlayAction::Reverse: PlayHeldToyFromGaze(Toys, -1); break;
    case EPlayAction::SlowTop: PlayHeldToyFromGaze(Toys, 2); break;
    case EPlayAction::SwingYoYo: SwingSleepingYoYo(Toys); break;
    case EPlayAction::Walk:
        BeginEmulatorHandMotion();
        SimulateAlternateMotion(Toys);
        break;
    case EPlayAction::Push:
    case EPlayAction::Tap: PushEmulatorCar(Toys, Action == EPlayAction::Tap); break;
    case EPlayAction::TurnCar: PlaceEmulatorCar(Toys, false, false); break;
#endif
    default: break;
    }
}

void AWorkshopPawn::UpdateTrial(UChildlikeToyScene& Toys, float Dt)
{
    if (FApp::UseVRFocus() && !FApp::HasVRFocus())
    {
        return;
    }
    using EEvent = FWorkshopTrials::EEvent;
    const EEvent Event = Trials.Update(Toys, HeldToy, Dt);
    if (bJourneyActive && Event == EEvent::Cleared && Journey->Chapter == EWorkshopChapter::Toys)
    {
        Journey->ToySeconds = Trials.GetRunSeconds();
        if (Trials.GetRound() + 1 < FWorkshopTrials::RoundCount)
        {
            Journey->NextToyRound = Trials.GetRound() + 1;
        }
        else
        {
            Journey->Chapter = EWorkshopChapter::Bridge;
            Journey->NextToyRound = 0;
        }
        SaveJourney();
    }
    if (Event != EEvent::None)
    {
        const EFeedback Feedback = Event == EEvent::Cleared ? EFeedback::Clear :
            Event == EEvent::Missed ? EFeedback::Miss : EFeedback::Progress;
        PlayFeedback(Feedback, Toys.GetToyCenter(Trials.GetToy()));
    }
}
