#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ToyScene.generated.h"

class UProceduralMeshComponent;
class UBoxComponent;
class UPhysicsConstraintComponent;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMesh;
class UTextureCube;
class UStaticMeshComponent;
class UTextRenderComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

enum class EWorkshopPiece : uint8 { Domino, Board, Marble, Stool, Bench, Cabinet, None };
enum class EShowcaseStage : uint8 { Closed, Ready, Rolling, Tumbling, AcrossDoor, Rung, Stalled };
enum class EShowcaseLayout : uint8 { Waves, Stars, Echo, Festival };

struct FShowcaseFollowTarget
{
    FVector Focus = FVector::ZeroVector;
    FVector Direction = FVector::ForwardVector;
    int32 Room = 0;
    int32 Track = INDEX_NONE;
};

UCLASS()
class UChildlikeToyScene : public UActorComponent
{
    GENERATED_BODY()

public:
    UChildlikeToyScene();
    void Build(bool bPreview = false, bool bPicoLighting = false);
    virtual void TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* ThisTick) override;

    static const TCHAR* FaceName(int32 Face);
    static const TCHAR* FaceDisplayName(int32 Face);
    static const TCHAR* ToyDisplayName(int32 Toy);
    static FVector TabletopPlacement(int32 Index);
    FVector GetToyCenter(int32 Index) const;
    static constexpr int32 ParkStarCount = 3;
    static constexpr uint8 AllParkStars = (1u << ParkStarCount) - 1u;
    FVector GetParkStarCenter(int32 Index) const;
    int32 FindParkStar(const FVector& Origin, const FVector& Direction, uint8 Collected, double MaxDepth) const;
    void UpdateParkDisplay(bool bShow, uint8 Collected, int32 Focused = INDEX_NONE);
    static constexpr int32 MarbleLaneCount = 5;
    static constexpr int32 MarbleShotLimit = 5;
    bool IsTableGameOpen() const { return IsMarbleOpen() || IsBowlingOpen(); }
    static constexpr int32 BowlingLaneCount = 5;
    static constexpr int32 BowlingPinCount = 6;
    static constexpr int32 BowlingRackCount = 3;
    static FVector GetBowlingEntry();
    FVector GetBowlingLaunchPoint(int32 Lane) const;
    void OpenBowling();
    void CloseBowling();
    bool RollBowlingBall(int32 Lane);
    bool IsBowlingOpen() const { return bBowlingOpen; }
    bool IsBowlingRolling() const { return bBowlingRolling; }
    int32 GetBowlingRolls() const { return BowlingRolls; }
    int32 GetBowlingRack() const { return BowlingRack; }
    int32 GetBowlingScore() const { return BowlingScore; }
    int32 GetBowlingLastHit() const { return BowlingLastHit; }
    bool IsBowlingFinished() const { return BowlingRack == BowlingRackCount; }
    static FVector GetMarbleBoardEntry();
    FVector GetMarbleLaunchPoint(int32 Lane) const;
    void OpenMarbles();
    void CloseMarbles();
    bool ReleaseMarble(int32 Lane);
    void SetMarbleObstacleMode(bool bEnabled);
    bool IsMarbleObstacleMode() const { return bMarbleObstacleMode; }
    bool IsMarbleOpen() const { return bMarbleOpen; }
    bool IsMarbleRolling() const { return bMarbleRolling; }
    int32 GetMarbleShots() const { return MarbleShots; }
    int32 GetMarbleScore() const { return MarbleScore; }
    int32 GetMarbleResult() const { return MarbleResult; }

    void Grab(int32 Index, const FTransform& Grip, bool bKeepPose = false);
    void MoveGrip(int32 Index, const FTransform& Grip, FVector Velocity, double FingerRoll = 0.0);
    void LetGo(int32 Index, const FTransform& Grip, FVector Velocity, FVector AngularVelocity);
    void ReleaseYoYoSpool(FVector Velocity, FVector AngularVelocity = FVector::ZeroVector);
    bool CatchYoYoSpool();
    bool IsYoYoInHand() const;
    bool IsYoYoSleeping() const;
    static constexpr int32 YoYoTricksPerPage = 6;
    static constexpr int32 YoYoTrickPages = 4;
    static const TCHAR* YoYoTrickName(int32 Index);
    static const TCHAR* YoYoTrickCategory(int32 Page);
    bool CanStartYoYoTrick(int32 Index) const;
    bool StartYoYoTrick(int32 Index);
    bool IsYoYoTrickPlaying() const { return !YoYoCues.IsEmpty(); }
    FTransform GetYoYoTrickGrip() const { return FTransform(YoYoWrist, YoYoAnchor); }
    bool PushCar(FVector From, FVector To, FVector HandVelocity, float Dt = 0.0f);
    FTransform GetCubePose() const;
    bool BeginCubeDrag(FVector Finger, FVector Sweep = FVector::ZeroVector);
    bool MoveCubeDrag(FVector Finger, float Dt = 0.0f);
    void ReleaseCubeDrag(bool bCommit);

    void Reset(int32 Index);
    void ReturnToTable(int32 Index);
    FTransform GetRestGrip(int32 Index, const FQuat& HandRotation) const;
    void TurnCube(int32 Face, int32 Direction);
    void ScrambleCube(int32 TurnCount = 14);
    void StartCubePractice(int32 Steps = 3);
    FIntPoint GetCubePracticeHint() const;
    bool IsCubePracticeActive() const { return bCubePractice; }
    bool IsCubePracticeComplete() const { return bCubePractice && CubePracticePath.IsEmpty() && !IsCubeTurning(); }
    int32 GetCubePracticeRemaining() const { return CubePracticePath.Num(); }
    void UndoCubeTurn();
    bool CanUndoCubeTurn() const { return !IsCubeTurning() && !CubeHistory.IsEmpty(); }

    float GetYoYoExtension() const;
    bool CanTugYoYo() const;
    FVector GetTopAxis() const;
    float GetTopRPM() const;
    bool IsTopSpinningOnTable() const;
    static FVector GetTopTargetCenter();
    static constexpr double TopTargetRadius = 10.0;
    static constexpr double TopPrecisionRadius = 5.0;
    bool IsTopInTarget(bool bPrecision) const;
    void ShowTopTarget(bool bVisible, bool bPrecision, float Progress);
    float GetCarSpeed() const;
    FVector GetCarLocation() const;
    FTransform GetCarPose() const;
    FTransform GetGripForCarPose(const FTransform& Pose) const;
    FTransform GetCarTablePlacement(bool bBeginning) const;
    bool IsCarOnTable() const;
    bool CanPushCarOnTable(double CoastDistance = 25.0) const;
    float GetCarWheelRPM() const;
    void OpenRace();
    void CloseRace();
    void ResetRace();
    void SetRacePractice(bool bPractice);
    bool RecoverRace();
    void DriveRace(float Dt, double Throttle, double Steering, bool bBrake, bool bAssist);
    void PlaceRaceRemote(const FTransform& Pose, double Throttle, double Steering);
    bool IsRaceOpen() const { return bRaceOpen; }
    bool IsRaceFinished() const { return RaceLaps == RaceTargetLaps; }
    int32 GetRaceLaps() const { return RaceLaps; }
    double GetRaceSeconds() const { return RaceSeconds; }
    double GetRaceLastLapSeconds() const { return RaceLastLapSeconds; }
    bool DidRaceUseAssist() const { return bRaceUsedAssist; }
    static constexpr int32 RaceLapGoal = 3;
    int32 GetRaceTargetLaps() const { return RaceTargetLaps; }
    int32 GetRaceRecoveries() const { return RaceRecoveries; }
    static constexpr double RaceRecoveryPenalty = 3.0;
    static FVector GetRaceView();
    static FVector GetRaceCenter();
    void StageCarForTrial(bool bReverse = false, double StartOffset = 24.0);
    void ShowCarGates(int32 Passed);
    static FVector GetCarGateLocation(int32 Index);
    static double GetCarGateHalfWidth(int32 Index);
    static constexpr int32 ChainTileCount = 22;
    static constexpr int32 ChainSlotCount = 3;
    void SetUpChain(int32 Layout);
    void HideChain();
    FTransform GetBridgeSlot(int32 Slot) const;
    FVector GetBridgeLocation() const;
    void HighlightBridgeSlot(int32 Slot);
    void GrabBridge(const FTransform& Grip);
    void MoveBridge(const FTransform& Grip);
    FTransform GetGripForBridgeSlot(int32 Slot) const;
    void SetBridgeDown(int32 Slot);
    int32 GetChainProgress() const;
    bool DidBellRing() const { return bBellRang; }
    FVector GetBellLocation() const;
    void LogChainState() const;
    void ShowBuildRooms(bool bShow, bool bWholeHouse = false);
    bool TraceBuildRoom(FVector From, FVector Direction, FHitResult& Hit) const;
    FTransform MakeBuildPose(EWorkshopPiece Piece, const FHitResult& Hit, double Yaw, double Slope) const;
    bool FitsBuildRoom(EWorkshopPiece Piece, const FTransform& Pose) const;
    void PreviewBuildPiece(EWorkshopPiece Piece, const FTransform* Pose, const FVector* LineStart = nullptr);
    bool AddBuildPiece(EWorkshopPiece Piece, const FTransform& Pose, int32 Color);
    int32 BuildDominoLine(FVector First, FVector Last, int32 Color);
    bool UndoBuild();
    void SetBuildPhysics(bool bEnabled);
    int32 FindBuildTestPiece(const UPrimitiveComponent* Component) const;
    EWorkshopPiece GetBuiltPieceType(int32 Index) const;
    FTransform GetBuiltPose(int32 Index) const;
    bool StartBuildRun(int32 Index);
    bool HasBuildStarter() const;
    int32 ReadBuildRun(bool& bMoving) const;
    bool LoadBuildLayout(int32& Room);
    bool SaveBuildLayout(int32 Room);
    int32 CountBuiltPieces() const { return BuildObjects.Num(); }
    int32 CountBuildDominoes() const;
    static constexpr double BuilderDoorX = 232.0;
    void OpenShowcase(EShowcaseLayout Layout = EShowcaseLayout::Echo);
    void CloseShowcase();
    bool LaunchShowcase();
    void ResetShowcase();
    bool ContinueShowcase();
    bool GetShowcaseStall(int32& Room, int32& Tile) const;
    void UpdateShowcase(float Dt);
    EShowcaseStage GetShowcaseStage() const { return ShowcaseStage; }
    FVector GetShowcaseBellLocation() const;
    FVector GetShowcaseButtonLocation() const;
    int32 GetShowcaseFallenCount() const { return ShowcaseFallen; }
    float GetShowcaseSeconds() const { return ShowcaseTime; }
    int32 GetShowcaseTileCount() const { return ShowcaseTiles.Num(); }
    EShowcaseLayout GetShowcaseLayout() const { return ShowcaseLayout; }
    static const TCHAR* GetShowcaseName(EShowcaseLayout Layout);
    int32 GetShowcaseRoomCount() const;
    const TCHAR* GetShowcaseRoomName(int32 Room) const;
    FVector2D GetShowcaseView(int32 Room) const;
    int32 GetShowcaseFocusRoom() const;
    int32 GetShowcaseArmedRoom() const;
    bool UsesManualRelays() const { return bManualRelays; }
    void ToggleShowcaseRelays();
    bool ReleaseShowcaseRelay(int32 Room);
    FShowcaseFollowTarget GetShowcaseFollowTarget(int32 PreviousTrack) const;
    FVector GetShowcaseFollowEye(const FShowcaseFollowTarget& Target, const FVector& PreviousEye) const;
    FTransform GetShowcaseOverviewPose(int32 Room) const;
    FBox GetRoomViewBounds(int32 Room) const;
    FBox GetShowcaseTravelBounds(int32 Room) const;
    static constexpr int32 HouseDominoCount = 10000;
    static constexpr int32 FestivalDominoCount = 16000;
    static constexpr int32 MaxBuildDominoes = 16000;
    static constexpr int32 HouseViewCount = 7;
    static const TCHAR* GetHouseRoomName(int32 Room);
    static FVector2D GetHouseView(int32 Room);
    bool IsCubeSolved() const;
    bool IsCubeTurning() const { return ActiveTurn.X != INDEX_NONE || DragFace != INDEX_NONE || !CubeQueue.IsEmpty(); }
    int32 GetCubeMoves() const { return CubeMoves; }

private:
    static constexpr double LegacyRoomCeilingHeight = 270.0;
    UMaterialInterface* Surface(FColor Tint, float Roughness, float Metallic = 0.0f, bool Wood = false);
    UMaterialInstanceDynamic* Finish(UMaterialInterface* Base, FColor Tint, float Roughness, float Metallic = 0.0f);
    UStaticMeshComponent* Shape(UStaticMesh* Mesh, USceneComponent* Parent, FVector Location, FVector Size,
                                UMaterialInterface* Material, FRotator Rotation = FRotator::ZeroRotator);
    UStaticMeshComponent* Box(USceneComponent* Parent, FVector Location, FVector Size,
                              UMaterialInterface* Material, bool Solid = false);
    UStaticMeshComponent* Cylinder(USceneComponent* Parent, FVector Location, float Radius, float Height,
                                   UMaterialInterface* Material, FRotator Rotation = FRotator::ZeroRotator);
    UProceduralMeshComponent* Lathe(USceneComponent* Parent, FVector Location, TConstArrayView<FVector2D> Profile,
                                     UMaterialInterface* Material, bool Simulated = false);
    USceneComponent* Pivot(FVector Location, USceneComponent* Parent);
    UBoxComponent* CollisionBox(FVector Location, FVector Extent, bool bStatic = false);
    void SetContactMaterial(UPrimitiveComponent* Body, float Friction, float Restitution);
    void BuildTable();
    void BuildWorkshopBackdrop();
    void BuildBowling();
    void ResetBowlingPins();
    void UpdateBowling(float Dt);
    void BuildMarbleBoard();
    void UpdateMarbles(float Dt);
    void BuildParkStars();
    void BuildTabletop(UMaterialInterface* Wood);
    void BuildLighting(bool bPicoLighting);
    void BuildYoYo();
    void BuildTop();
    void BuildTopTarget();
    void BuildCar();
    void BuildCarBodyVisual(USceneComponent* Chassis, FColor BodyColor);
    void BuildRaceCourse();
    void SetRaceVisible(bool bVisible);
    void BuildCarGates();
    void BuildChain();
    void BuildRooms();
    void SetBuildRoomVisibility(bool bShow, bool bWholeHouse = false);
    void SetHouseVisible(bool bShow);
    void BuildHouseArchitecture();
    static bool IsInBuildHouse(FVector Point);
    UBoxComponent* MakeBuildDomino(FVector Location);
    UInstancedStaticMeshComponent* MakeDominoMeshGroup(USceneComponent* Parent, int32 Color);
    void SyncBuiltDominoes();
    struct FShowcaseTrack;
    int32 FindShowcaseCameraTrack(int32 PreferredTrack, bool bPreferLatest) const;
    enum class EShowcaseTrigger : uint8 { Ball, Pendulum, Slider };
    void BuildEchoShowcase();
    void BuildHouseShowcase();
    void AddShowcaseTrack(TConstArrayView<FTransform> Poses, TConstArrayView<uint8> Colors, int32 Room,
                          EShowcaseTrigger Trigger, int32 RelayTile = INDEX_NONE, int32 RelaySource = 0);
    void BuildShowcaseTileMeshes();
    void BuildShowcaseStarter(FShowcaseTrack& Track, bool bLongRamp);
    void BuildShowcaseBell(FShowcaseTrack& Track);
    void MakeShowcasePlaque(FVector Center, FVector2D Size, FRotator Facing, const TCHAR* Caption,
                            USceneComponent* Parent = nullptr, UMaterialInterface* Enamel = nullptr,
                            UMaterialInterface* Gold = nullptr);
    void StartShowcaseTrack(FShowcaseTrack& Track);
    bool NudgeShowcaseTrack(FShowcaseTrack& Track, bool bClearFallen = false);
    void ActivateShowcaseTiles(FShowcaseTrack& Track);
    void ReleaseShowcaseTile(int32 Index);
    void RestoreShowcaseTiles();
    void SyncShowcaseTiles(const FShowcaseTrack& Track);
    static FVector BuildHalfExtent(EWorkshopPiece Piece);
    UPhysicsConstraintComponent* MakeTileHinge();
    void AttachTileHinge(UPhysicsConstraintComponent& Hinge, UPrimitiveComponent& Tile, const FTransform& Pose,
                         double HalfHeight);
    void SpawnBuildPiece(EWorkshopPiece Piece, const FTransform& Pose, int32 Color);
    void PinChainTile(int32 Index, const FTransform& Pose);
    void BuildCube();
    void UpdateYoYo(float Dt);
    void StepYoYo(double Dt, FVector Anchor);
    void DrawYoYo();
    void ReleaseYoYoAtGrip(FVector Velocity, FVector AngularVelocity);
    void AdvanceYoYoTrick(float Dt);
    void UpdateYoYoTrail(float Dt);
    void ClearYoYoTrail();
    void SetCarWheelsSimulated(bool bSimulated, FVector Velocity = FVector::ZeroVector,
                              FVector AngularVelocity = FVector::ZeroVector);
    UPrimitiveComponent* GetRigidBody(int32 Index) const;
    void UpdateCube(float Dt);
    void PoseCubeTurn(int32 Face, float Angle, bool bCommit);
    void DrawCubeTurnLight(int32 Face, float Angle, float Pulse);
    void DrawCubePracticeArrow(FIntPoint Hint);
    void ResetCubePuzzle();
    FTransform GetHomePose(int32 Index) const;

    UFUNCTION()
    void OnChainTileHit(UPrimitiveComponent* Tile, AActor* OtherActor, UPrimitiveComponent* Other,
                        FVector NormalImpulse, const FHitResult& Hit);

    UFUNCTION()
    void OnShowcaseBellHit(UPrimitiveComponent* Bell, AActor* OtherActor, UPrimitiveComponent* Other,
                          FVector NormalImpulse, const FHitResult& Hit);

    static constexpr double TableX = 132.0;
    static constexpr double TableDepth = 78.0;
    static constexpr double TableWidth = 142.0;
    static constexpr double TableHeight = 77.0;
    static constexpr double CarLaneX = TableX - TableDepth * 0.5 + 11.0;

    struct FCubie
    {
        USceneComponent* Pivot = nullptr;
        FIntVector Cell = FIntVector::ZeroValue;
        FIntVector Home = FIntVector::ZeroValue;
        FQuat Orientation = FQuat::Identity;
    };

    UPROPERTY()
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY()
    TObjectPtr<USceneComponent> WorkshopBackdrop;

    UPROPERTY()
    TArray<TObjectPtr<UProceduralMeshComponent>> ParkStars;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> ParkStarMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> ParkStarFocusMaterial;

    UPROPERTY()
    TObjectPtr<USceneComponent> ParkDisplayCar;

    UPROPERTY()
    TObjectPtr<USceneComponent> MarbleBoard;
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> MarbleBoardTitle;
    UPROPERTY()
    TObjectPtr<UPrimitiveComponent> MarbleBall;
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> MarbleStopper;
    UPROPERTY()
    TArray<TObjectPtr<UPrimitiveComponent>> MarbleBoardSolids;
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> MarblePockets[MarbleLaneCount];
    UPROPERTY()
    TObjectPtr<UMaterialInterface> MarblePocketIdle;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> MarblePocketGoal;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> MarblePocketScored;
    int32 MarbleShots = 0;
    int32 MarbleScore = 0;
    int32 MarbleResult = INDEX_NONE;
    int32 MarbleRound = -1;
    float MarbleRollingTime = 0.0f;
    float MarbleSettleTime = 0.0f;
    float MarbleStopperTime = 0.0f;
    bool bMarbleOpen = false;
    bool bMarbleRolling = false;
    bool bMarbleObstacleMode = false;

    UPROPERTY()
    TObjectPtr<USceneComponent> BowlingLane;
    UPROPERTY()
    TObjectPtr<UPrimitiveComponent> BowlingBall;
    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> BowlingPins[BowlingPinCount];
    UPROPERTY()
    TArray<TObjectPtr<UPrimitiveComponent>> BowlingSolids;
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> BowlingTitle;
    uint8 BowlingKnocked = 0;
    int32 BowlingRack = 0;
    int32 BowlingThrowsThisRack = 0;
    int32 BowlingRolls = 0;
    int32 BowlingScore = 0;
    int32 BowlingLastHit = 0;
    float BowlingSeconds = 0.0f;
    bool bBowlingOpen = false;
    bool bBowlingRolling = false;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CubeMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CylinderMesh;

    UPROPERTY()
    TObjectPtr<UTextureCube> SkyCubemap;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> Paint;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> WoodGrain;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> WorkshopWood;

    UPROPERTY()
    TObjectPtr<USceneComponent> YoYo;

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> YoYoLoop;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Cord[3];

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> Top;

    UPROPERTY()
    TObjectPtr<UBoxComponent> CarBody;

    UPROPERTY()
    TObjectPtr<UBoxComponent> CarRoof;

    UPROPERTY()
    TObjectPtr<UBoxComponent> CubeBody;

    UPROPERTY()
    TObjectPtr<USceneComponent> CubeFrame;

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> Wheels[4];

    UPROPERTY()
    TObjectPtr<UPhysicsConstraintComponent> Axles[4];

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> CarGateStripes[2];

    UPROPERTY()
    TObjectPtr<UMaterialInterface> UpcomingGateMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> PassedGateMaterial;

    UPROPERTY()
    TObjectPtr<UBoxComponent> ChainTiles[22];

    UPROPERTY()
    TObjectPtr<UPhysicsConstraintComponent> ChainHinges[22];

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> ChainPins[22];

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> ChainFaces[22];

    UPROPERTY()
    TObjectPtr<UMaterialInterface> ChainColors[6];

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> BridgeMarkers[3];

    UPROPERTY()
    TObjectPtr<UBoxComponent> ChainBell;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BridgeMarkerMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BridgeHighlightMaterial;

    FTransform TilePoses[ChainTileCount];
    FTransform SlotPoses[ChainSlotCount];
    FTransform BridgeToGrip;
    int32 BridgeTile = 3;
    uint32 ChainContacts = 0;
    bool bBellRang = false;

    struct FBuiltObject
    {
        UPrimitiveComponent* Body;
        UPhysicsConstraintComponent* Hinge;
        FTransform Rest;
        EWorkshopPiece Piece;
        bool bStarted = false;
        int32 Instance = INDEX_NONE;
        uint8 Color = 0;
        FTransform DrawnPose;
    };
    TArray<FBuiltObject> BuildObjects;
    TArray<int32> BuildGroups;
    TArray<FBuiltObject> ParkedBuildObjects;
    TArray<int32> ParkedBuildGroups;
    int32 BuildDominoCount = 0;
    int32 ParkedBuildDominoCount = 0;
    bool bBuildPhysicsEnabled = false;
    bool bBuildWholeHouse = false;
    bool bBuildLayoutLoaded = false;
    bool bBuildLayoutReadable = true;
    int32 LastBuildRoom = 0;

    UPROPERTY()
    TObjectPtr<USceneComponent> BuildHouseRoot;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> BuildHouseSolids;
    EShowcaseStage ShowcaseStage = EShowcaseStage::Closed;
    EShowcaseLayout ShowcaseLayout = EShowcaseLayout::Echo;
    float ShowcaseTime = 0.0f;
    int32 ShowcaseDoorTile = INDEX_NONE;
    int32 ShowcaseFallen = 0;
    int32 ShowcaseLastBell = INDEX_NONE;
    bool bManualRelays = false;

    struct FShowcaseTile
    {
        FTransform Rest;
        FTransform DrawnPose;
        int32 Instance = INDEX_NONE;
        uint8 Color;
        UBoxComponent* Body = nullptr;
        UPhysicsConstraintComponent* Hinge = nullptr;
        bool bHasFallen = false;
    };
    TArray<FShowcaseTile> ShowcaseTiles;

    struct FShowcaseTrack
    {
        int32 First = 0;
        int32 Count = 0;
        int32 Room = 0;
        int32 RelayTile = INDEX_NONE;
        int32 RelaySource = 0;
        int32 Starter = INDEX_NONE;
        int32 Fallen = 0;
        int32 ActiveBegin = 0;
        int32 ActiveEnd = 0;
        float LastProgress = 0.0f;
        int32 LastAutoNudgedTile = INDEX_NONE;
        int32 AutoNudgeAttempts = 0;
        float BellTime = 0.0f;
        EShowcaseTrigger Trigger = EShowcaseTrigger::Ball;
        UBoxComponent* Bell = nullptr;
        USceneComponent* Dome = nullptr;
        UPhysicsConstraintComponent* Pendulum = nullptr;
        USceneComponent* RelayArm = nullptr;
        UInstancedStaticMeshComponent* TileMeshes[6] = {};
        FVector Anchor = FVector::ZeroVector;
        bool bArmed = false;
        bool bRunning = false;
        bool bRung = false;
        bool bStalled = false;
    };
    TArray<FShowcaseTrack> ShowcaseTracks;

    struct FShowcaseBody
    {
        UBoxComponent* Body;
        UPhysicsConstraintComponent* Hinge;
    };
    TArray<FShowcaseBody> IdleShowcaseBodies;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> BuildTileMeshes[6];

    UPROPERTY()
    TObjectPtr<USceneComponent> ShowcaseRoot;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> ShowcaseEnamel;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> ShowcaseGold;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> ShowcaseButton;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BuildLacquer[6];

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BuildInlay;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> BuildRoomShell;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> BuildRoomSolids;

    int32 BuildRoomCabinetStart = 0;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> BuildGhost;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> BuildLineGhost;

    UPROPERTY()
    TObjectPtr<UStaticMesh> BuildSphereMesh;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BuildGhostMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BuildGlassMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BuildWood;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BuildMetal;

    FTransform WheelMounts[4];

    UPROPERTY()
    TObjectPtr<USceneComponent> RaceRoot;

    UPROPERTY()
    TObjectPtr<USceneComponent> RaceRemote;

    UPROPERTY()
    TObjectPtr<USceneComponent> RaceSteeringDial;

    UPROPERTY()
    TObjectPtr<USceneComponent> RaceThrottleLever;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> RaceSolids;
    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> RaceGateLights;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> RaceGateWaiting;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> RaceGateActive;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> RaceGatePassed;

    void PlaceCarOnCourse(int32 Point);
    void RefreshRaceGateLights();

    TArray<FVector> RaceCenterline;
    bool bRaceOpen = false;
    bool bRaceRestoresPassthrough = false;
    bool bRaceClockRunning = false;
    bool bRaceUsedAssist = false;
    int32 RaceLaps = 0;
    int32 RaceGate = 1;
    int32 RaceTargetLaps = RaceLapGoal;
    int32 RaceRecoveries = 0;
    FVector PreviousRacePosition = FVector::ZeroVector;
    double RaceSeconds = 0.0;
    double RaceLapStartedAt = 0.0;
    double RaceLastLapSeconds = 0.0;

    TArray<FCubie> Cubies;
    TArray<FIntPoint> CubeQueue;
    TArray<FIntPoint> CubePracticePath;
    FIntPoint CubeDrawnHint = FIntPoint(INDEX_NONE,0);
    bool bCubePractice = false;
    TArray<FIntPoint> CubeHistory;
    FIntPoint ActiveTurn = FIntPoint(-1, 0);
    float TurnElapsed = 0.0f;
    float TurnFromAngle = 0.0f;
    float TurnDuration = 0.16f;
    bool bSettlingCubeTurn = false;
    int32 DragFace = INDEX_NONE;
    float DragAngle = 0.0f;
    float DragTargetAngle = 0.0f;
    float DragAngularSpeed = 0.0f;
    FVector PreviousCubeRadial = FVector::ZeroVector;
    FTransform CubeHome;
    int32 CubeMoves = 0;
    int32 CubeScrambleTurns = 0;
    bool bUndoingCubeTurn = false;
    FTransform BodyToGrip;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> CubeTurnRim[4];
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> CubePracticeArrow[3];

    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> CubeTurnLight;

    int32 CubePulseFace = INDEX_NONE;
    float CubePulseTime = 0.0f;

    struct FYoYoCue
    {
        FTransform Grip;
        float Duration;
        bool bThrow = false;
        bool bReturnToPlayer = false;
        bool bWaitForCatch = false;
    };
    TArray<FYoYoCue, TInlineAllocator<9>> YoYoCues;
    FTransform YoYoCueStart;
    FTransform LatestYoYoGrip;
    float YoYoCueElapsed = 0.0f;

    struct FYoYoTracePoint
    {
        FVector Position;
        float Age;
    };
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> YoYoTrail[12];

    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> YoYoTrailMaterial;

    TArray<FYoYoTracePoint, TInlineAllocator<13>> YoYoTrace;
    enum class EYoYoState : uint8 { Parked, InHand, Unwinding, Sleeping, Rewinding, Detached };
    EYoYoState YoYoState = EYoYoState::Parked;
    double PaidOutCord = 0.0;
    double YoYoSpin = 0.0;
    double YoYoRoll = 0.0;
    double TugWindow = 0.0;
    bool bLoggedYoYoRoll = false;
    FVector YoYoPosition = FVector::ZeroVector;
    FVector YoYoVelocity = FVector::ZeroVector;
    FVector YoYoAxle = FVector::RightVector;
    FVector YoYoAnchor = FVector::ZeroVector;
    FVector PreviousYoYoAnchor = FVector::ZeroVector;
    FVector YoYoAnchorVelocity = FVector::ZeroVector;
    FQuat YoYoWrist = FQuat::Identity;
    FTransform TopRest;
    UPROPERTY()
    TObjectPtr<USceneComponent> TopTarget;
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> TopTargetDots[8];
    UPROPERTY()
    TObjectPtr<UMaterialInterface> TopTargetIdle;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> TopTargetLit;
    FVector CarStart = FVector::ZeroVector;
};
