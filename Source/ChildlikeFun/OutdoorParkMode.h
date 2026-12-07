#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "InputCoreTypes.h"
#include "OutdoorParkMode.generated.h"

class ACameraActor;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

UCLASS()
class AOutdoorParkMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AOutdoorParkMode();
    void BeginPlay() override;
    void Tick(float DeltaSeconds) override;

private:
    enum class EForm : uint8 { Cube, Cylinder, Sphere, Cone };
    enum class EColor : uint8 { Sand, Cream, Wood, Coral, Teal, Gold, Blue, Steel, Water, Lawn, Leaf, Moss, Blossom, Glow, Brick, DarkLeaf, Flower, IvoryLight, Paving };

    void AssemblePark();
    void BuildParkScenery();
    void BuildCoaster(FVector Center);
    void BuildFerrisWheel(FVector Center);
    void BuildLogFlume(FVector Center);
    void BuildBumperCars(FVector Center);
    void BuildCarousel(FVector Center);
    void BuildSwingRide(FVector Center);
    void BuildPirateShip(FVector Center);
    void BuildGiantPendulum(FVector Center);
    void BuildSwingForecourt(FVector Origin, double HalfWidth);
    void BuildDropTower(FVector Center);

    void Form(EForm Shape, EColor Finish, FVector Location, FVector Dimensions, FRotator Rotation = FRotator::ZeroRotator, bool bLights = false);
    void Box(EColor Finish, FVector Location, FVector Dimensions, FRotator Rotation = FRotator::ZeroRotator);
    void Disk(EColor Finish, FVector Location, double Radius, double Height);
    void Beam(EColor Finish, FVector From, FVector To, double Width);
    void Tube(EColor Finish, FVector From, FVector To, double Diameter);
    void Hoop(EColor Finish, FVector Center, FVector AxisA, FVector AxisB, double Radius, double Width, int32 Segments = 40);
    void Fence(FVector A, FVector B, double Height = 105.0);
    void Pavilion(FVector Center, FVector2D Dimensions, double Eave, EColor Roof);
    void Track(TConstArrayView<FVector> Path, double Spacing, EColor Rail, bool bSupports, double Width = 11);
    void Tree(FVector Ground, double Scale, bool bPink);
    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> TreeCards[2];
    void Sign(FVector Location, const TCHAR* Caption, FRotator Facing = FRotator(0, 180, 0));
    void SetView(int32 Index);
    void UpdateAim();
    void BuildDirectory();
    void UpdateTower(float DeltaSeconds);
    void MoveTower(double Height);
    void UpdateCarousel(float DeltaSeconds);
    void Confirm();
    void ConfirmTouch(ETouchIndex::Type Finger, FVector Position);
    void GoBack();
    void ToggleEffect();
    void ConnectStar(int32 Star);
    void ResetConstellation();
    void StartSwingRide();
    void StopSwingRide();
    void UpdateSwingRide(float DeltaSeconds);
    void ApplySwingPose(int32 Ride, double Angle, double SpinAngle = 0);
    void ConfirmSwingRide();
    FTransform SampleCoaster(double Distance) const;
    void UpdateCoaster(float DeltaSeconds);
    void StopCoaster();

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
    TObjectPtr<UMaterialInterface> SteelSurface;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> TurfSurface;
    UPROPERTY()
    TObjectPtr<UStaticMesh> DomeMesh;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> DomeMaterial;
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> ReturnLabel;
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> AimDot;
    UPROPERTY()
    TObjectPtr<UTextRenderComponent> RideHint;
    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> ConstellationLines;
    UPROPERTY()
    TObjectPtr<UStaticMesh> Forms[4];
    UPROPERTY()
    TMap<int32, TObjectPtr<UInstancedStaticMeshComponent>> Batches;

    struct FView
    {
        FVector Eye;
        FVector LookAt;
    };
    FView Views[10]{};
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
    struct FCoasterCar
    {
        double StartDistance = 0;
        FTransform RestFrame;
        TObjectPtr<UStaticMeshComponent> Body;
    };
    FCoasterCar CoasterCars[4];
    TArray<FVector> CoasterPath;
    TArray<double> CoasterDistances;
    double CoasterDistance = 0;
    bool bCoasterActive = false;
    UPROPERTY()
    TObjectPtr<USceneComponent> PirateHull;
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> SwingTarget;
    int32 RecordingSwing = INDEX_NONE;
    int32 ActiveSwing = INDEX_NONE;
    int32 SwingScore = 0;
    int32 SwingGate = INDEX_NONE;
    int32 LastSwingGate = INDEX_NONE;
    double SwingElapsed = 0;
    bool bAimSwingTarget = false;
    bool bAimSwingBoard = false;
    bool bSwingBraking = false;
    UPROPERTY()
    TArray<TObjectPtr<UTextRenderComponent>> DirectoryLabels;
    UPROPERTY()
    TObjectPtr<USceneComponent> CarouselDrive;
    bool bRecordingCarousel = false;
    double CarouselTime = -1;
    TArray<FRidePart> TowerSeats;
    bool bRecordingTower = false;
    double TowerTime = -1;
    FVector Portals[9]{};
    int32 SelectedView = 0;
    int32 BuildingDistrict = 0;
    int32 FocusedView = INDEX_NONE;
    int32 FocusedStar = INDEX_NONE;
    TArray<FVector> ConstellationNodes;
    TArray<int32> ConnectedStars;
    bool bWasPinched[2]{};
    bool bEffectVisible = false;
    bool bAimingReturn = false;
    bool bWasXR = false;
    bool bEmulator = false;
    TOptional<FVector2D> TouchAim;
    TOptional<FVector2D> LastMouse;
    double MouseMovedAt = -10;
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
