#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "WorkshopTrials.h"
#include "WorkshopGameMode.generated.h"

class UCameraComponent;
class UFont;
class UInputComponent;
class UMaterialInterface;
class UMotionControllerComponent;
class UPoseableMeshComponent;
class UProceduralMeshComponent;
class USceneComponent;
class USoundAttenuation;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;
class UChildlikeToyScene;
class UWorkshopJourneySave;
struct FXRHandTrackingState;
struct FInputActionValue;
enum class EWorkshopPiece : uint8;

UCLASS()
class AWorkshopPawn : public APawn
{
    GENERATED_BODY()

public:
    AWorkshopPawn();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;

    int32 GetSelectedToy() const { return SelectedToy; }
    int32 GetCubeFace() const { return CubeFace; }
    bool IsUsingXR() const { return bUsingXR; }
    FString RaceTimeCaption(const UChildlikeToyScene& Toys) const;

#if PLATFORM_ANDROID && !UE_BUILD_SHIPPING
    void SimulateInput(const TArray<FString>& Args);
#endif

private:
#if WITH_EDITOR
    friend class AWorkshopGameMode;
#endif
    struct FHand
    {
        bool bTracked = false;
        bool bPinching = false;
        FVector IndexTip = FVector::ZeroVector;
        FVector ThumbTip = FVector::ZeroVector;
        FVector MiddleKnuckle = FVector::ZeroVector;
        FVector MiddleAxis = FVector::ZeroVector;
        FVector Pinch = FVector::ZeroVector;
        FQuat Wrist = FQuat::Identity;
    };

    enum class EGripSource : uint8 { None, Hand, Controller, Placeholder };
    struct FGripMotion
    {
        EGripSource Source = EGripSource::None;
        FTransform Pose;
        bool bContinuous = false;
        FVector Tip = FVector::ZeroVector;
        FVector PreviousTip = FVector::ZeroVector;
        FVector TipVelocity = FVector::ZeroVector;
        FVector PinchSpan = FVector::ZeroVector;
        FVector PreviousPinchSpan = FVector::ZeroVector;
        FQuat WristDelta = FQuat::Identity;
        FVector LinearVelocity = FVector::ZeroVector;
        FVector AngularVelocity = FVector::ZeroVector;
    };

    void CreatePicoHands();
    void BuildControllerHands();
    void CreateToyLabel();
    void CreatePlayCard(UStaticMesh* Mesh, UMaterialInterface* Material);
    void InitializeInterface();
    void CreateGazeDot();
    void PlaceGazeDot(double Distance, bool bFocused);
    void StartConfirmEffect();
    void UpdateConfirmEffect();
    void SetXRMode(bool bEnabled);
    void ReadHands();
    void ReadHand(int32 Index, const FXRHandTrackingState& Data);
    void UpdateGripMotion(int32 Index, float DeltaSeconds);
    void UpdateSpatialToys(UChildlikeToyScene& Toys, float Dt = 0.0f);
    void UpdateHandPickup(UChildlikeToyScene& Toys);
    void UpdatePlayCard(UChildlikeToyScene& Toys, float Dt);
    void UpdateTrial(UChildlikeToyScene& Toys, float Dt);
    void UpdateChain(UChildlikeToyScene& Toys, float Dt);
    void ResetChain(UChildlikeToyScene& Toys);
    void LeaveChain(UChildlikeToyScene& Toys);
    void PlaceChainBridge(UChildlikeToyScene& Toys, int32 Slot);
    void FinishBridgePlacement(UChildlikeToyScene& Toys, int32 Slot);
    bool UseChainGrip(UChildlikeToyScene& Toys, bool bPinching, bool bReleased, bool bWithHand);
    int32 FindBridgeSlot(const UChildlikeToyScene& Toys, FVector Origin, FVector Direction) const;
    void HidePlayCard();
    int32 FindAimedToy(const UChildlikeToyScene& Toys, double& Depth) const;
    int32 FindTouchedToy(const UChildlikeToyScene& Toys) const;
    void UpdateHeldTop(UChildlikeToyScene& Toys, float Dt);
    void UpdateHeldCube(UChildlikeToyScene& Toys, float Dt);
    FTransform YoYoGrip() const;
    bool IsControllerPinching(int32 Index) const;
    bool GetControllerGripPose(int32 Index, FTransform& Pose, bool* bPlaceholder = nullptr) const;
    void GrabOrReleaseToy();
    void ConfirmOrGrab();
    void ClickInEmulator();
    void ClickEmulatorMouse();
    void ClickEmulatorTouch(ETouchIndex::Type Finger, FVector Location);
    void RecordScreenPointer(FVector2D Position);
    void UpdateInteractionAim(bool bDesktopPointer);
    bool ConfirmPlayCard(UChildlikeToyScene& Toys);
    void GrabToy(UChildlikeToyScene& Toys, int32 Toy, bool bUsingHand = false);
    void ReleaseHeldToy(UChildlikeToyScene& Toys, bool bUseMomentum);
    void PutToyBack(UChildlikeToyScene& Toys);
    void MoveTrial(UChildlikeToyScene& Toys, bool bRetry);
    void SelectToy(int32 Index);
    void SelectYoYo() { SelectToy(0); }
    void SelectTop() { SelectToy(1); }
    void SelectCar() { SelectToy(2); }
    void SelectCube() { SelectToy(3); }
    void PressAction();
    void ReleaseAction();
    void PressPrimaryInput();
    void ReleasePrimaryInput();
    void SecondaryAction();
    void ResetToy();
    void Scramble();
    void NextCubeFace();
    void PinchLeft();
    void ReleaseLeftPinch();
    static FVector PinchOffset(int32 Index);
    static FVector IndexTipOffset(int32 Index);
    static const TCHAR* ToyName(int32 Index);

    enum class EPlayAction : uint8
    {
        None, Pickup, PutBack, Play, Reverse, Walk, SwingYoYo, SlowTop, Push, Tap, TurnCar, CubeFace, ScrambleCube, PracticeCube, UndoCube,
        YoYoTricks, YoYoTrickPage, PracticeYoYo, RewindYoYo, TogglePlaybackMenu, OpenHomeMenu,
        StartMarbles, MarbleRelease, MarbleReplay, MarbleMode, LeaveMarbles,
        StartBowling, BowlingRoll, BowlingReplay,
        StartTopChallenge, TopReleaseAt, FollowCubeGuide,
        StartTrials, NextTrial, RetryTrial, LeaveTrials, StartChain, PlaceBridge, RefitBridge,
        RetryChain, NextChain, LeaveChain, ResumeJourney, RestartJourney, LeaveJourney, ReturnToPark, CollectParkStar, PlayParkChime,
        ExploreOutdoorPark, StartRace, RaceGo, RaceBrake, RaceReverse, RaceSteer, RaceAssist, RaceReset, RacePractice, RaceRecover, LeaveRace,
        StartBuilder, BuilderMaterials, BuilderFurniture, BuilderChoose,
        BuilderPlace, BuilderRotate, BuilderVariant, BuilderToggleLine, BuilderUndo, BuilderTest,
        BuilderStrike, BuilderRoom, BuilderVisit, BuilderReset, BuilderExit,
        StartShowcase, ShowcaseChoose, ShowcaseLaunch, ShowcaseReplay, ShowcaseReset,
        ShowcaseCameraMenu, ShowcaseSetCamera, ShowcaseRooms, ShowcaseVisit, ShowcaseRelayMode, ShowcaseRelease, ShowcaseContinue
    };
    enum class EShowcaseCamera : uint8 { Fixed, Close, Overview };
    enum class EPlayCardLayout : uint8 { Standard, Park, HomeTab, PlaybackPanel, PlaybackTab };
    enum class EFeedback : uint8 { Touch, Progress, Clear, Miss, Bell };
    struct FPlayCardContent;
    FPlayCardContent DescribePlayCard(const UChildlikeToyScene& Toys, bool bBusy) const;
    EPlayCardLayout GetPlayCardLayout(const UChildlikeToyScene& Toys, double Now) const;
    void CollapsePlaybackMenu();
    void ActivatePlayAction(UChildlikeToyScene& Toys, EPlayAction Action, int32 Toy);
    void ReturnToPark(UChildlikeToyScene& Toys);
    void ReturnToParkShortcut();
    void EnterTableGame(UChildlikeToyScene& Toys, bool bBowling = false);
    void ExitTableGame(UChildlikeToyScene& Toys);
    void ToggleMarbleShortcut();
    void ToggleBowlingShortcut();
    void ClickTableGameMouse();
    void LoadJourney();
    void SaveJourney();
    void ResumeJourney(UChildlikeToyScene& Toys);
    void LeaveJourney(UChildlikeToyScene& Toys);
    void PlayFeedback(EFeedback Feedback, const FVector& Location, float Pitch = 1.0f) const;
    void CollectParkStar(UChildlikeToyScene& Toys, int32 Index);
    void StartParkMelody(UChildlikeToyScene& Toys, int32 Length);
    int32 UpdateParkMelody(UChildlikeToyScene& Toys, double Now);
    FString ParkMelodyHint() const;
    void PlayParkChime(const FVector& Location);
    void UpdateParkHint(int32 FocusedTile, const FString& DefaultHint, double Now);
    EPlayAction GetPrimaryToyAction(const UChildlikeToyScene& Toys) const;
    int32 FindCubeFace(const UChildlikeToyScene& Toys) const;
    int32 UpdateBuilderAim(UChildlikeToyScene& Toys, double& Depth, FString& Label, FVector& LabelLocation);
    void ActivateBuilderAction(UChildlikeToyScene& Toys, EPlayAction Action, int32 Payload);
    void UpdateBuildTrial(const UChildlikeToyScene& Toys);
    void MoveToBuildView(FVector2D Location);
    void UpdateShowcaseFeedback(const UChildlikeToyScene& Toys);
    void SetShowcaseCamera(UChildlikeToyScene& Toys, EShowcaseCamera Mode);
    void ApplyViewPitch();
    void EnterRace(UChildlikeToyScene& Toys);
    void ExitRace(UChildlikeToyScene& Toys);
    void UpdateRace(UChildlikeToyScene& Toys, float Dt);
    void ActivateRaceAction(UChildlikeToyScene& Toys, EPlayAction Action, int32 Payload);
    void ToggleRaceShortcut();
    void ReadRaceStick(const FInputActionValue& Value);
    void ReadRaceThrottle(const FInputActionValue& Value);
    static const TCHAR* ShowcaseCameraName(EShowcaseCamera Mode);
    bool IsFollowingShowcase() const { return ShowcaseCamera != EShowcaseCamera::Fixed; }
    void UpdateShowcaseFollow(const UChildlikeToyScene& Toys, float Dt);
    void UpdateRoomView(const UChildlikeToyScene& Toys);
    void FadeRoomView(float Opacity);
    static const TCHAR* BuildPieceName(EWorkshopPiece Piece);

    UPROPERTY()
    TObjectPtr<UCameraComponent> Camera;

    UPROPERTY()
    TObjectPtr<USceneComponent> ViewRig;

    UPROPERTY()
    TObjectPtr<UPoseableMeshComponent> HandModels[2];

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> ControllerHands[2];

    UPROPERTY()
    TObjectPtr<UMotionControllerComponent> HandGripSources[2];

    UPROPERTY()
    TObjectPtr<UMotionControllerComponent> EmulatorAimSource;

    UPROPERTY()
    TObjectPtr<UTextRenderComponent> ToyLabel;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> ToyLabelPlate;

    UPROPERTY()
    TObjectPtr<USceneComponent> PlayCard;

    UPROPERTY()
    TObjectPtr<UTextRenderComponent> CardTitle;

    UPROPERTY()
    TObjectPtr<UTextRenderComponent> CardDetail;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> CardBackground;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> CardAccent;

    UPROPERTY()
    TObjectPtr<UTextRenderComponent> CardButtonText[8];

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> CardButtons[8];

    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> ParkTileMaterials[7];

    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> ParkBoardMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> StandardBoardMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> IdleButtonMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> FocusButtonMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> DisabledButtonMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> FeaturedButtonMaterial;

    UPROPERTY()
    TObjectPtr<USoundBase> FeedbackSounds[5];

    UPROPERTY()
    TObjectPtr<USoundAttenuation> FeedbackAttenuation;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> GazeDot;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> GazeDotOutline;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> ConfirmSparks[8];

    FVector ConfirmEffectOrigin = FVector::ZeroVector;
    FQuat ConfirmEffectFacing = FQuat::Identity;
    double ConfirmEffectStartedAt = -1.0;

    bool bSimulatingHands = false;
    bool bEmulatorGaze = false;
    bool bAllowEmulatorDwell = false;
    bool bPointerAim = false;
    bool bScreenPointerActive = false;
    TOptional<FVector2D> LastViewportPointer;
    FVector2D EmulatorPointer = FVector2D::ZeroVector;
    double ScreenPointerMovedAt = -1.0;
    FVector InteractionDirection = FVector::ForwardVector;
    FVector InteractionOrigin = FVector::ZeroVector;
    bool bEyeAim = false;
    bool bEmulatorTableCar = false;
    bool bPlayCardVisible = false;
    int32 ParkPreviewTile = INDEX_NONE;
    TArray<int32> ParkMelody;
    double ParkMelodyStartedAt = -1.0;
    int32 ParkMelodyLastNote = INDEX_NONE;
    int32 ParkMelodyCorrect = 0;
    FString ParkMelodyResult;
    double ParkPreviewSince = 0;
    FTimerHandle ParkChimeTimer;
    bool bOverCardControl = false;
    bool bRightHandWasPinching = false;
    bool bLeftHandWasPinching = false;
    bool bHeldByHand = false;
    int32 YoYoPracticePage = INDEX_NONE;
    int32 LastHeardCubeMove = 0;
    FWorkshopTrials Trials;
    UPROPERTY()
    TObjectPtr<UWorkshopJourneySave> Journey;
    bool bJourneyActive = false;
    bool bJourneySummary = false;
    bool bJourneySaveFailed = false;
    EPlayAction AimedAction = EPlayAction::None;
    int32 AimedActionToy = INDEX_NONE;
    int32 DwellKey = INDEX_NONE;
    EPlayAction DwellAction = EPlayAction::None;
    int32 DwellPayload = INDEX_NONE;
    float DwellSeconds = 0.0f;
    float GazeGap = 0.0f;
    bool bDwellConsumed = false;
    FVector LastConfirmPoint = FVector::ZeroVector;
    double LastConfirmTime = -1.0;

    enum class EChainStage : uint8 { Closed, SetBridge, Ready, Tumbling, Missed, Rung };
    EChainStage ChainStage = EChainStage::Closed;
    int32 ChainLayout = 0;
    int32 ChainProgress = 0;
    int32 ChainMotionSlot = INDEX_NONE;
    float ChainStillTime = 0.0f;
    bool bHoldingBridge = false;
    bool bBridgeByHand = false;

    enum class EBuilderPanel : uint8 { Closed, Materials, Furniture, Placing, Testing, TestResults, Rooms, ShowcasePicker, Showcase };
    EBuilderPanel BuilderPanel = EBuilderPanel::Closed;
    EBuilderPanel BuildPreviousPanel = EBuilderPanel::Materials;
    EWorkshopPiece BuilderPiece;
    FTransform BuildPose;
    FVector BuildSurface = FVector::ZeroVector;
    FVector BuildDwellPosition = FVector::ZeroVector;
    FVector BuildLineStart = FVector::ZeroVector;
    bool bBuildPoseValid = false;
    bool bBuildLineMode = false;
    bool bBuildLineStarted = false;
    int32 BuildViewRoom = 0;
    int32 BuildColor = 0;
    int32 BuildYawStep = 0;
    int32 BuildSlope = 1;
    FString BuilderNotice;
    double BuilderNoticeUntil = 0.0;
    double PlayCardReadyAt = 0.0;
    double HomeMenuUntil = 0.0;
    FTransform TableGameReturnView;
    FRotator TableGameReturnCamera;
    int32 LastTableGameShot = 0;
    double PlaybackMenuUntil = 0.0;
    EPlayCardLayout PlayCardLayout = EPlayCardLayout::Standard;
    double BuildRunStartedAt = -1.0;
    double BuildLastMovementAt = 0.0;
    double BuildNextSampleAt = 0.0;
    int32 BuildFallen = 0;
    double BuildRunSeconds = 0.0;
    bool bPlayedShowcaseBell = false;
    EShowcaseCamera ShowcaseCamera = EShowcaseCamera::Fixed;
    bool bShowcaseCameraMenu = false;
    bool bShowcaseRooms = false;
    int32 ShowcaseViewRoom = 0;
    int32 FollowRoom = INDEX_NONE;
    int32 FollowTrack = INDEX_NONE;
    FVector FollowAnchor = FVector::ZeroVector;
    double FollowYaw = 0.0;
    double ViewPitch = 0.0;
    double FollowHeadPitch = 0.0;
    bool bControllingRace = false;
    bool bRaceTriggerHeld = false;
    bool bRaceAssist = false;
    bool bRaceBraking = false;
    bool bNewRaceRecord = false;
    double RaceRemoteThrottle = 0.0;
    double RaceRemoteSteer = 0.0;
    double RaceSteerUntil = 0.0;
    float RaceStick = 0.0f;
    float RaceTrigger = 0.0f;
    int32 HeardRaceLaps = 0;
    double RaceAppliedSteering = 0.0;
    FTransform RaceReturnView;
    FTransform FollowReturnView;
    FBox RoomViewBounds{ForceInit};
    bool bWallFade = false;
    double RoomFadeUntil = 0.0;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> RoomFadePlane;

    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> RoomFadeMaterial;

#if PLATFORM_ANDROID
    enum class EHandAction : uint8
    {
        None, UnpinchRight, LetGo, PinchLeft, UnpinchLeft,
        GripCarForTurn, GripCarForPush, PlaceCar, PlaceAndPushCar, FinishCarPush,
        TakeToy, ReturnToy, TakeBridge, SetBridge
    };
    struct FHandMovement
    {
        FTransform Target;
        float Duration;
        int32 Hand;
        EHandAction OnArrival = EHandAction::None;
    };
    void StartSimulatorHands();
    void ConfigureSimulatorInput();
    void BeginEmulatorHandMotion();
    void PlayHeldToyFromGaze(UChildlikeToyScene& Toys, int32 Direction, TOptional<FVector> TopSurface = {});
    void SwingSleepingYoYo(UChildlikeToyScene& Toys);
    void StopEmulatorToyMotion();
    void TakeEmulatorToy(UChildlikeToyScene& Toys, int32 Toy);
    void ReturnEmulatorToy(UChildlikeToyScene& Toys);
    void PlaceEmulatorCar(UChildlikeToyScene& Toys, bool bBegin, bool bPushAfter, bool bTap = false);
    void PushEmulatorCar(UChildlikeToyScene& Toys, bool bTap = false);
    void SimulateToyMotion(UChildlikeToyScene& Toys, int32 Direction, TOptional<FVector> TopSurface = {});
    void SimulateAlternateMotion(UChildlikeToyScene& Toys);
    EHandAction MoveSimulatorHands(float Dt);
    void FinishSimulatorMotion(UChildlikeToyScene& Toys, EHandAction Action);
    void QueueSimulatorMove(int32 Hand, FVector Pinch, FQuat Rotation, float Seconds,
                            EHandAction OnArrival = EHandAction::None);

    FTransform SimulatedHands[2];
    FTransform MotionStart;
    FVector SimulatorReleaseVelocity = FVector::ZeroVector;
    FVector SimulatorReleaseAngularVelocity = FVector::ZeroVector;
    TArray<FHandMovement> HandMovements;
    float MotionTime = 0;
    bool bStartSimulatorHands = false;
    bool bTapAfterPlacement = false;
    int32 ReachingToy = INDEX_NONE;
    FVector CarPushStart = FVector::ZeroVector;
#endif

    FHand Hands[2];
    FGripMotion Grips[2];
    bool bLoggedHandTracking = false;
    bool bLoggedGripHands = false;
    int32 SelectedToy = 0;
    int32 CubeFace = 0;
    int32 FocusedToy = INDEX_NONE;
    int32 HeldToy = INDEX_NONE;
    bool bUsingXR = false;
    bool bActionHeld = false;
    bool bLeftPinching = false;
    bool bDraggingCube = false;
    bool bSweepingCube = false;
    bool bTopFingerGrip = false;
    bool bHoldingYoYoSpool = false;
    double TopFingerRoll = 0.0;
    FVector TopDropPoint = FVector::ZeroVector;
    double TopFingerSpin = 0.0;
    bool bDesktopYoYo = false;
    float DesktopTugRemaining = 0.0f;
    FTransform DesktopYoYoGrip;
};

UCLASS()
class AWorkshopHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void BeginPlay() override;
    virtual void DrawHUD() override;

private:
    UPROPERTY()
    TObjectPtr<UFont> ChineseFont;
};

UCLASS()
class AWorkshopGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AWorkshopGameMode();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    UChildlikeToyScene* GetToys() const { return Toys; }

private:
    UPROPERTY()
    TObjectPtr<UChildlikeToyScene> Toys;

    float SmokeTime = 0.0f;
    int32 SmokePhase = -1;
    int32 SmokeYoYoTrick = 0;
    float SmokeYoYoMaxCord = 0.0f;
    FVector SmokeCarStart = FVector::ZeroVector;
    FVector SmokeYoYoStart = FVector::ZeroVector;
    FVector SmokeMarbleStart = FVector::ZeroVector;
    FTransform SmokeGrip;
    float SmokeNextPush = 0.0f;
    int32 SmokeLastBuildTile = INDEX_NONE;
    bool bRunSmoke = false;
    bool bSmokeResumedShowcase = false;
    int32 SmokeFestivalResumes = 0;
    bool bSmokeSawRaisedFollow = false;
    int32 SmokeFollowTrack = INDEX_NONE;

#if WITH_EDITOR
    void UpdateCapture(float Dt);
    FString CaptureDirectory;
    int32 CaptureFrame = 0;
    float CaptureRelayWait = 0.0f;
    bool bCaptureShowcaseStarted = false;
#endif
};
