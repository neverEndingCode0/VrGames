#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "InputCoreTypes.h"
#include "OutdoorParkMode.generated.h"

class ACameraActor;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USceneComponent;
class UProceduralMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;
class UPoseableMeshComponent;
class UMotionControllerComponent;
class USoundAttenuation;
class UAudioComponent;

UCLASS()
class AOutdoorParkMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AOutdoorParkMode();
    void BeginPlay() override;
    void Tick(float DeltaSeconds) override;

private:
    enum class EForm : uint8 { Cube, Cylinder, Sphere, Cone, Rounded, ChairShell, FerrisShell, FlightChain };
    enum class EColor : uint8 { Sand, Cream, Wood, Coral, Teal, Gold, Blue, Steel, Water, Lawn, Leaf, Moss, Blossom, Glow, Brick, DarkLeaf, Flower, IvoryLight, Paving, Concrete, Asphalt, Glazing, SeatVinyl, CoasterSoffit, CoasterQueueRoof, CoasterGrip, FerrisFloor, FerrisFabric, BumperRubber };

    void AssemblePark();
    void PlayParkCue(const TCHAR* Name, FVector Source, float Volume, float Pitch = 1);
    void PlayParkConfirmation();
    USoundAttenuation* GetParkRideAttenuation();
    void UpdateParkRideAudio(float DeltaSeconds);
    void StopParkRideAudio();
    void StartParkAmbience();
    UPROPERTY()
    TObjectPtr<UAudioComponent> ParkAmbience;
    float ParkAmbienceVolume = 0;
    UPROPERTY()
    TObjectPtr<UAudioComponent> ParkRideLoop;
    UPROPERTY()
    TObjectPtr<UAudioComponent> ParkFountainLoop;
    UPROPERTY()
    TObjectPtr<class USoundWave> ParkFountainSound;
    void UpdateParkFountainAudio();
    const TCHAR* ParkRideLoopName = nullptr;
    float ParkRideLoopVolume = 0;
    float ParkRideLoopPitch = 1;
    UPROPERTY()
    TObjectPtr<USoundAttenuation> ParkRideAttenuation;
    void BuildParkScenery();
    void BuildParkPathTrees(UStaticMesh* Broadleaf);
    void BuildParkEntrance();
    void BuildParkGroves(TArray<FTransform>& InteriorTrees);
    void BuildCoasterPromenade();
    void BuildCoasterPlanting(TArray<FTransform>& InteriorTrees);
    void BuildEastLake();
    void BuildEastGardenVerges();
    void BuildEastLakeReflection();
    void UpdateEastLakeReflection(float DeltaSeconds);
    void BuildWoodlandTrail();
    void BuildParkWalkways(TConstArrayView<FVector> Centers);
    void BuildCentralPlaza(TConstArrayView<double> ApproachAngles);
    void BuildParadeWalk();
    void BuildParadeTheatre(FVector Road, FRotator AcrossRoad);
    void BuildParadeFloats();
    void StartParadeFloats();
    void UpdateParadeFloats(float DeltaSeconds);
    void UpdateParadeLighting(float DeltaSeconds);
    FTransform ParadeFloatPose(double Distance) const;
    bool BlocksParadeWalking(FVector Previous, FVector Requested) const;
    void StartParadeTheatre();
    void UpdateParadeTheatre(float DeltaSeconds);
    void BuildParadeMarket();
    void BuildParadeWaterGarden(FVector Road, FRotator AcrossRoad);
    void RegisterParkFootpath(TConstArrayView<FVector> Points, double HalfWidth);
    FVector ConstrainToParkFootpaths(FVector Previous, FVector Requested) const;
    void UpdateParkWalking(APlayerController* PC, float DeltaSeconds);
    void BuildFountain(FVector Center, bool bFlightChairs);
    void BuildEntryAvenue();
    void GardenBed(FVector Center, FVector2D Radius, FRotator Facing, int32 Seed, bool bPalm);
    void FanPalm(FVector Ground, double Scale, double Yaw);
    void RestShelter(FVector Ground, FRotator Facing);
    void BuildParkFrontage(FVector Front, FVector Walkway, FRotator Heading, int32 Style);
    void BuildCoaster(FVector Center);
    void BuildCoasterLoadingCanopy(FVector Station);
    void BuildCoasterStationFront(FVector Station);
    bool HitsRideEntrance(const UTextRenderComponent* Label, FVector Origin, FVector Direction) const;
    void BuildFerrisWheel(FVector Center);
    void BuildFerrisForecourt(FVector Center);
    void BuildFerrisStation(FVector Center);
    void PositionFerrisPlatformGates();
    void StartFerrisRide();
    void UpdateFerrisWheel(float DeltaSeconds);
    void SetFerrisPose(double Angle);
    void BuildLogFlume(FVector Center);
    void BuildFlumeBoardwalk(FVector Center);
    double FlumeDockRiseAt(FVector Location) const;
    void BuildFlumeCourse(FVector Center);
    void BuildFlumeCruiseBanks(FVector Center);
    void BuildFlumeWaterStrip(FVector From, FVector To, double Width, float Flow, float Agitation);
    UMaterialInterface* FlumeWaterFinish(float Flow, float Agitation, FVector Bedding, double Width);
    FTransform SampleFlumeCourse(const TArray<FVector>& Course, const TArray<double>& Distances, double Alpha) const;
    void ResetFlumeBoat();
    void StartFlume(bool bRide);
    void FollowFlumeBoat(float DeltaSeconds);
    double FlumeCruiseProgress(double Seconds) const;
    void UpdateFlume(float DeltaSeconds);
    void BuildFlumeSpray();
    void PositionFlumeSpray(double Seconds);
    void PositionFlumeWake(double PhaseTime, bool bReturning);
    void BuildBumperCars(FVector Center);
    void BuildBumperPavilion(FVector Center);
    void StartBumperDrive();
    void UpdateBumperCar(float DeltaSeconds);
    void BuildCarousel(FVector Center);
    void BuildCarouselForecourt(FVector Center);
    void PositionCarouselBoardingGates(double OpenAmount);
    double CarouselWalkRiseAt(FVector Location) const;
    void BuildFamilyPromenade();
    void BuildSwingRide(FVector Center);
    void BuildFlightChairCanopy();
    void BuildFlightChairStation(FVector Center);
    void PositionFlightChairGates(double OpenAmount);
    void StartFlightChairs();
    void UpdateFlightChairs(float DeltaSeconds);
    void BuildPirateShip(FVector Center);
    void BuildPirateStationTrim(FVector Center, double Axle);
    void BuildGiantPendulum(FVector Center);
    void BuildPendulumStation(FVector Center);
    void BuildPendulumServiceAccess(FVector Center);
    void BuildPendulumLandscape(FVector Center);
    void SetPendulumRestraintAngle(double Angle);
    void BuildSwingForecourt(FVector Origin, double HalfWidth);
    void BuildDropTower(FVector Center);
    void BuildTowerStation(FVector Center);
    void BuildTowerDriveHead(FVector Center, double CrownHeight);
    void PositionTowerGates(double OpenAmount);

    void Form(EForm Shape, EColor Finish, FVector Location, FVector Dimensions, FRotator Rotation = FRotator::ZeroRotator, bool bLights = false);
    void Box(EColor Finish, FVector Location, FVector Dimensions, FRotator Rotation = FRotator::ZeroRotator);
    void RoundedBox(EColor Finish, FVector Location, FVector Dimensions, FRotator Rotation = FRotator::ZeroRotator);
    void Disk(EColor Finish, FVector Location, double Radius, double Height);
    void Beam(EColor Finish, FVector From, FVector To, double Width);
    void Tube(EColor Finish, FVector From, FVector To, double Diameter);
    void Hoop(EColor Finish, FVector Center, FVector AxisA, FVector AxisB, double Radius, double Width, int32 Segments = 40);
    void Fence(FVector A, FVector B, double Height = 105.0);
    void FixtureLight(FVector Position, float Lumens, float Radius);
    void Pavilion(FVector Center, FVector2D Dimensions, double Eave, EColor Roof);
    void BuildCoasterTrack(double Spacing, double Width);
    void Tree(FVector Ground, double Scale, bool bPink);
    void AddParkTreeShadow(FVector Ground, double Scale);
    void Shrub(FVector Ground, double Height);
    void PlantCards(FVector Ground, double Height, bool bShrub);
    struct FParkTreePlacement
    {
        FVector Ground;
        double Height;
    };
    TArray<FParkTreePlacement> ParkTreePlacements;
    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> TreeCards[2];
    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> ShrubCards[2];
    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> ParkContactShadows;
    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> ParkPalms[2];
    UTextRenderComponent* Sign(FVector Location, const TCHAR* Caption, FRotator Facing = FRotator(0, 180, 0), double Scale = 1);
    void SetView(int32 Index);
    void UpdateAim();
    void BuildParkHands();
    bool UpdateParkHands();
    bool UpdateParkPinch(int32 Index, bool bTracked, double Gap);
    void CheckParkHandPreview();
    void PositionRideControls();
    bool IsRideInProgress() const;
    void UpdateRideControls(APlayerController* PC, float DeltaSeconds);
    void UpdateRideControlVisibility(bool bCompact, bool bReveal, double DeltaSeconds);
    void SetRideHintAvailable(bool bAvailable);
    static FLinearColor RideControlColor(bool bPrimary, bool bFocused);
    UStaticMeshComponent* CreateControlBacking(UTextRenderComponent* Label, double Width, bool bPrimary);
    void BuildDirectory();
    void EnterParkWalk(FVector Position, double Yaw);
    void UpdateTower(float DeltaSeconds);
    void StartTower();
    bool CanReleaseTower() const;
    void MoveTower(double Height, double RestraintAngle);
    void StartCarousel(int32 Horse = INDEX_NONE);
    void StopCarousel();
    void UpdateCarousel(float DeltaSeconds);
    void Confirm();
    void ConfirmTouch(ETouchIndex::Type Finger, FVector Position);
    void GoBack();
    void ToggleEffect();
    void ConnectStar(int32 Star);
    void ResetConstellation();
    void StartSwingRide();
    void SetPirateLapBars(double OpenDegrees);
    void StopSwingRide();
    void UpdateSwingRide(float DeltaSeconds);
    void ApplySwingPose(int32 Ride, double Angle, double SpinAngle = 0);
    void ConfirmSwingRide();
    FTransform SampleCoaster(double Distance) const;
    void UpdateCoaster(float DeltaSeconds);
    void StopCoaster();
    void SetCoasterGateAngle(double Angle);
    void UpdateCoasterDispatch();
    void BuildCoasterTrain(double TrackStartX, FVector Station);
    void SeatCoaster();
    void StartCoaster();
    void FollowCoaster();
    void SetCoasterRestraintAngle(double Angle);

    UPROPERTY()
    TObjectPtr<USceneComponent> ParkRoot;
    UPROPERTY()
    TObjectPtr<ACameraActor> ViewCamera;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> Surface;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> LightSurface;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> OakSurface;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> PavingSurface;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> CoasterSoffitSurface;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> CoasterGripSurface;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> SteelSurface;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> TurfSurface;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> MeadowSurface;
    UPROPERTY()
    TObjectPtr<class UMaterialInstanceDynamic> EastLakeWater;
    UPROPERTY()
    TObjectPtr<class USceneCaptureComponent2D> EastLakeReflection;
    double EastLakeCaptureCountdown = 0;
    float EastLakeReflectionWeight = 0;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> WaterSurface;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> ConcreteSurface;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> AsphaltSurface;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> CabinGlass;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> FerrisGlass;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> FerrisFloorSurface;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> FerrisFabricSurface;
    UPROPERTY()
    TObjectPtr<UStaticMesh> DomeMesh;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> DomeMaterial;
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> ReturnLabel;
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> ReturnBacking;
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> RideBacking;
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> AimDot;
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> RideHint;
    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> ConstellationLines;
    UPROPERTY()
    TObjectPtr<UStaticMesh> Forms[8];
    UPROPERTY()
    TMap<int32, TObjectPtr<UInstancedStaticMeshComponent>> Batches;

    struct FView
    {
        FVector Eye;
        FVector LookAt;
    };
    FView Views[10]{};
    struct FParkFootpath
    {
        FVector Start;
        FVector End;
        double HalfWidth;
    };
    TArray<FParkFootpath> ParkFootpaths;
    bool bAwayFromParkDirectory = false;
    bool bAimingParadeEntry = false;
    bool bAimingEastLakeEntry = false;
    bool bAimingTheatreEntry = false;
    bool bAimingParkEntrance = false;
    bool bAimingParadeTheatre = false;
    double ParadeTheatreTime = -1;
    bool bAimingParadeFloats = false;
    int32 BuildingParadeFloat = INDEX_NONE;
    double ParadeFloatProgress = -1;
    double ParadeDusk = 0;
    UPROPERTY()
    TObjectPtr<class UDirectionalLightComponent> ParkSun;
    UPROPERTY()
    TObjectPtr<class USkyLightComponent> ParkAmbient;
    UPROPERTY()
    TObjectPtr<class UExponentialHeightFogComponent> ParkHaze;
    UPROPERTY()
    TObjectPtr<class UMaterialInstanceDynamic> ParadeSky;
    UPROPERTY()
    TArray<TObjectPtr<class UPointLightComponent>> ParadeApronLights;
    UPROPERTY()
    TArray<TObjectPtr<class UPointLightComponent>> ParadeFloatLights;
    TArray<double> ParadeRouteDistances;
    UPROPERTY()
    TObjectPtr<USceneComponent> ParadeFloatRoots[2];
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> ParadeFloatLabel;
    struct FRidePart
    {
        UInstancedStaticMeshComponent* Mesh = nullptr;
        int32 Instance = INDEX_NONE;
        FTransform Rest;
    };
    struct FSwingRide
    {
        FVector Pivot = FVector::ZeroVector;
        FVector SeatEye = FVector::ZeroVector;
        TArray<FRidePart> Parts;
        FVector GondolaCenter = FVector::ZeroVector;
        int32 FirstGondolaPart = MAX_int32;
    };
    FSwingRide SwingRides[2];
    struct FRideRestraint
    {
        int32 FirstPart;
        int32 EndPart;
        FVector Hinge;
        FVector Axis;
    };
    TArray<FRideRestraint> PendulumRestraints;
    UPROPERTY()
    TObjectPtr<USceneComponent> PendulumBoardingGates[2];
    UPROPERTY()
    TObjectPtr<USceneComponent> PendulumBoardingSteps;
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> PendulumStepBarrels[2];
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> PendulumStepRods[2];
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> PendulumBoardingSign;
    double PendulumRestraintAngle = 74;
    struct FHangingAssembly
    {
        FVector Hanger;
        TArray<FRidePart> Parts;
    };
    TArray<FHangingAssembly> FerrisCabins;
    TArray<FHangingAssembly> FlightChairs;
    TArray<FRideRestraint> FlightChairRestraints;
    UPROPERTY()
    TObjectPtr<USceneComponent> ChairRotor;
    UPROPERTY()
    TObjectPtr<USceneComponent> ChairBoardingGates[2];
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> ChairBoardingStatus;
    bool bChairBoarding = true;
    FVector ChairsCenter = FVector::ZeroVector;
    bool bRecordingChairCanopy = false;
    int32 RecordingChair = INDEX_NONE;
    double ChairTime = -1;
    bool bFlightChairSeated = false;
    FTransform ChairBoardingView;
    UPROPERTY()
    TObjectPtr<USceneComponent> FerrisRotor;
    UPROPERTY()
    TObjectPtr<USceneComponent> FerrisPlatformGates[2];
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> FerrisPlatformStatus;
    double FerrisGateOpen = -1;
    bool bFerrisPlatformReady = true;
    FVector FerrisHub = FVector::ZeroVector;
    FView FerrisObservation{};
    static constexpr int32 FerrisBoardingCabin = 12;
    static constexpr double FerrisClosingSeconds = 1.5;
    static constexpr double FerrisRiseSeconds = 24;
    static constexpr double FerrisDoorTravel = 49;
    static constexpr double FerrisSummitSeconds = 16;
    static constexpr double FerrisDescentSeconds = 25;
    int32 FerrisDoorStart = MAX_int32;
    double FerrisDoorOpen = 1.0;
    bool bRecordingFerrisRim = false;
    int32 RecordingFerrisCabin = INDEX_NONE;
    double FerrisTime = -1;
    struct FCoasterCar
    {
        double StartDistance = 0;
        FTransform RestFrame;
        TObjectPtr<UStaticMeshComponent> Body;
        TArray<TObjectPtr<UStaticMeshComponent>> Restraints;
    };
    static constexpr double CoasterSeatX = 13;
    static constexpr double CoasterSeatHeight = 149;
    static constexpr double CoasterRestraintOpen = 78;
    FCoasterCar CoasterCars[4];
    TArray<FVector> CoasterPath;
    TArray<double> CoasterBank;
    TArray<double> CoasterDistances;
    static constexpr double CoasterLiftStart = 1460;
    static constexpr double CoasterLiftSpeed = 645;
    static constexpr double CoasterBrakeDistance = 2200;
    static constexpr double CoasterBarOpeningSeconds = .76;
    static constexpr double CoasterGateOpeningSeconds = .55;
    static constexpr double CoasterArrivalHoldSeconds = .28;
    double CoasterLiftEnd = 0;
    double CoasterDistance = 0;
    double CoasterSpeed = 0;
    double CoasterStoppedSeconds = 0;
    bool bCoasterActive = false;
    bool bCoasterSeated = false;
    double CoasterRestraintAngle = CoasterRestraintOpen;

    UPROPERTY()
    TArray<TObjectPtr<USceneComponent>> CoasterGates;
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> CoasterDispatchSign;
    enum class ECoasterDispatch : uint8 { Boarding, Checking, Running, Braking, Unloading };
    ECoasterDispatch CoasterDispatch = ECoasterDispatch::Boarding;
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> CoasterDispatchLamps[3];
    double CoasterGateAngle = 75;
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> RideEntranceLabels[10];
    FTransform WalkupReturnPose;
    int32 WalkupRide = INDEX_NONE;
    bool bAimingRideEntrance = false;
    bool bFerrisWalkupBoarded = false;
    UPROPERTY()
    TObjectPtr<USceneComponent> PirateHull;
    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> PirateLapBars;
    UPROPERTY()
    TObjectPtr<USceneComponent> PirateBoardingGates[2];
    UPROPERTY()
    TObjectPtr<USceneComponent> PirateGangways[2];
    FVector PirateGangwayDeployed[2];
    UPROPERTY()
    TObjectPtr<USceneComponent> PirateDeckGates[2];
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> PirateBoardingSign;
    double PirateLapBarAngle = 76;
    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> FlumeBoat;
    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> FlumeMist;
    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> FlumeFoam;
    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> FlumeDrops;
    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> FlumeWake;
    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> FlumeMistMaterial;
    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> FlumeFoamMaterial;
    struct FFlumeParticle
    {
        FVector Origin;
        FVector Velocity;
        double Size;
        double Start;
        double Spin;
    };
    TArray<FFlumeParticle> FlumeParticles;
    TArray<FTransform> FlumeMistTransforms;
    TArray<FTransform> FlumeFoamTransforms;
    TArray<FVector> FlumeSprayVertices;
    TArray<FLinearColor> FlumeSprayColors;
    TArray<FTransform> FlumeWakeTransforms;
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> BumperCar;
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> BumperSteeringWheel;
    UPROPERTY()
    TObjectPtr<USceneComponent> BumperBoardGate;
    void PositionBumperBoardGate();
    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> BumperRivals;
    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> BumperParked;
    void PositionBumperRivals();
    void PositionBumperSteeringWheel();
    void DressBumperCar(UStaticMeshComponent* Car, FLinearColor Paint);
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> BumperBoardSign;
    bool bAimingBumperBoard = false;
    bool bBumperWalkupDriven = false;
    bool bPirateWalkupCompleted = false;
    FVector BumperVelocity = FVector::ZeroVector;
    TArray<FVector> BumperRivalOffsets;
    TArray<FVector> BumperRivalVelocities;
    FVector BumperCenter = FVector::ZeroVector;
    double BumperTime = 0;
    double BumperSteeringAngle = 0;
    double LastBumperCueTime = -1;
    FVector AimDirection = FVector::ForwardVector;
    bool bBumperDriving = false;
    FVector FlumeLiftStart = FVector::ZeroVector;
    FVector FlumeLiftEnd = FVector::ZeroVector;
    FVector FlumeStart = FVector::ZeroVector;
    FVector FlumeSplash = FVector::ZeroVector;
    TArray<FVector> FlumeCruise, FlumeTurn, FlumeReturn;
    TArray<double> FlumeCruiseDistances, FlumeTurnDistances, FlumeReturnDistances;
    double FlumeCruiseSeconds = 0;
    static constexpr double FlumeLiftSeconds = 6.8;
    static constexpr double FlumeTurnSeconds = 3.2;
    static constexpr double FlumeDropSeconds = 3.3;
    static constexpr double FlumeReturnSeconds = 7.7;
    static constexpr double FlumeDepartureSeconds = .85;
    static constexpr double FlumeAccelerationSeconds = 1.2;
    static constexpr double FlumeDockingSeconds = .85;
    UPROPERTY()
    TObjectPtr<USceneComponent> FlumeGangway;
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> FlumeBoardSign;
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> FlumeDockBoardSign;
    FVector FlumeDockRampStart;
    FVector FlumeDockLanding;
    bool bAimingFlumeBoard = false;
    bool bFlumeRiding = false;
    bool bFlumeDocked = false;
    double FlumeTime = -1;
    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> SwingTarget;
    int32 RecordingSwing = INDEX_NONE;
    int32 ActiveSwing = INDEX_NONE;
    int32 SwingScore = 0;
    int32 SwingGate = INDEX_NONE;
    int32 LastSwingGate = INDEX_NONE;
    double SwingElapsed = 0;
    FVector SwingAudioSource = FVector::ZeroVector;
    double SwingAudioSpeed = 0;
    bool bAimSwingTarget = false;
    bool bAimSwingBoard = false;
    bool bSwingBraking = false;
    UPROPERTY()
    TArray<TObjectPtr<UTextRenderComponent>> DirectoryLabels;
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> ParadeDirectoryLabel;
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> EastLakeDirectoryLabel;
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> EntranceDirectoryLabel;
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> TheatreDirectoryLabel;
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> ParadeTheatreLabel;
    UPROPERTY()
    TArray<TObjectPtr<class UPointLightComponent>> ParadeTheatreLights;
    UPROPERTY()
    TObjectPtr<USceneComponent> CarouselDrive;
    UPROPERTY()
    TArray<TObjectPtr<USceneComponent>> CarouselHorses;
    TArray<double> CarouselRestHeights;
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> CarouselBoardSigns[2];
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> CarouselUpperGateSign;
    UPROPERTY()
    TObjectPtr<USceneComponent> CarouselBoardingGates[4];
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> CarouselBoardingStatus[2];
    int32 CarouselBoardDeck = INDEX_NONE;
    int32 CarouselMountedHorse = INDEX_NONE;
    bool bRecordingCarousel = false;
    static constexpr double CarouselRunSeconds = 28;
    static constexpr double CarouselLoadingSeconds = .85;
    static constexpr double CarouselUnloadSeconds = .65;
    static constexpr double CarouselDuration = CarouselLoadingSeconds+CarouselRunSeconds+CarouselUnloadSeconds;
    static constexpr int32 CarouselLowerHorse = 6;
    static constexpr int32 CarouselUpperHorse = 13;
    bool bCarouselBoarding = true;
    double CarouselTime = -1;
    TArray<FRidePart> TowerSeats;
    TArray<FRideRestraint> TowerRestraints;
    UPROPERTY()
    TObjectPtr<USceneComponent> TowerBoardingGates[2];
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> TowerBoardingStatus;
    double TowerHeight = 0;
    bool bTowerBoarding = true;
    bool bRecordingTower = false;
    double TowerTime = -1;
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> FountainWalkLabel;
    bool bAimingFountainWalk = false;
    int32 SelectedView = 0;
    int32 BuildingDistrict = 0;
    int32 FocusedView = INDEX_NONE;
    int32 FocusedStar = INDEX_NONE;
    TArray<FVector> ConstellationNodes;
    TArray<int32> ConnectedStars;
    UPROPERTY()
    TObjectPtr<UPoseableMeshComponent> ParkTrackedHands[2];
    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> ParkGripHands[2];
    UPROPERTY()
    TObjectPtr<UMotionControllerComponent> ParkGripSources[2];
    TArray<int32> ParkHandJointOrder[2];
    bool bParkPinchArmed[2]{};
    bool bWasPinched[2]{};
    bool bCaptureParkHands = false;
    bool bEffectVisible = false;
    bool bAimingReturn = false;
    bool bRideHintAvailable = false;
    bool bRideControlsCompact = false;
    double RideControlsSeconds = 0;
    bool bWasXR = false;
    double ControlEyeHeight = 155;
    bool bEmulator = false;
    TOptional<FVector2D> TouchAim;
    TOptional<FVector2D> LastMouse;
    bool bMouseAim = false;
    double LastConfirmTime = -1;
    FVector EmulatorHandPoint = FVector::ZeroVector;
    bool bEmulatorHandAim = false;
    bool bHeadAimOnly = false;
    bool bHeadAimArmed = false;
    FVector InitialHeadDirection = FVector::ZeroVector;
    int32 DwellTarget = INDEX_NONE;
    float TargetSeconds = 0;
    FString CaptureDirectory;
    int32 CaptureIndex = 0;
    double NextCaptureAt = 0;
};
