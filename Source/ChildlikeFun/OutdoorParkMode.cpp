#include "OutdoorParkMode.h"
#include "OutdoorParkLayout.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InputComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "Engine/Font.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

#if PLATFORM_ANDROID
#include <sys/system_properties.h>
#include "AndroidPermissionFunctionLibrary.h"
#include "EyeTrackerFunctionLibrary.h"
#endif

namespace
{
constexpr int32 XRLayer = 1000;
constexpr int32 DistrictBatchSize = 256;
constexpr double ReturnWidth = 47;
constexpr double RideWidth = 73;
constexpr double ControlHeight = 17;
constexpr int32 SwingDwellTarget = 30;
constexpr int32 EntryDwellTarget = 31;
constexpr int32 FountainWalkDwellTarget = 32;
const FLinearColor SwingTargetIdle(.12f,.82f,1.02f);
const FLinearColor SwingTargetFocused(1.22f,.76f,.21f);

bool HitsControl(const UTextRenderComponent* Label, FVector Origin, FVector Direction, double Width,
    double Height = ControlHeight)
{
    if (!Label || !Label->IsVisible())
    {
        return false;
    }
    const FTransform& Plane = Label->GetComponentTransform();
    const FVector Start = Plane.InverseTransformPosition(Origin);
    const FVector Ray = Plane.InverseTransformVector(Direction);
    if (Ray.X >= -UE_SMALL_NUMBER)
    {
        return false;
    }
    const double Distance = -Start.X / Ray.X;
    const FVector Point = Start + Ray * Distance;
    return Distance > 0 && FMath::Abs(Point.Y) <= Width * 0.5 && FMath::Abs(Point.Z) <= Height * 0.5;
}
constexpr FColor ParkPalette[] = {
    FColor(201, 162, 124), FColor(244, 221, 178), FColor(219, 184, 148),
    FColor(182, 72, 58), FColor(49, 113, 111), FColor(214, 164, 78),
    FColor(55, 77, 128), FColor(152, 155, 159), FColor(56, 121, 125),
    FColor(110, 130, 67), FColor(80, 106, 46), FColor(119, 139, 63),
    FColor(209, 131, 145), FColor(130, 235, 245), FColor(154, 99, 77),
    FColor(57, 77, 47), FColor(204, 92, 123), FColor(255, 209, 140), FColor(245, 240, 234),
    FColor(241, 232, 219), FColor(234, 235, 235), FColor(166, 213, 219), FColor(49, 59, 68),
    FColor(198, 194, 174), FColor(102, 137, 132), FColor(169, 160, 141),
    FColor(86, 94, 91), FColor(203, 172, 132), FColor(48, 50, 49)
};
using OutdoorParkLayout::RideNames;
}

AOutdoorParkMode::AOutdoorParkMode()
{
    PrimaryActorTick.bCanEverTick = true;
    ParkRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ParkGround"));
    SetRootComponent(ParkRoot);
    ParkAmbience = CreateDefaultSubobject<UAudioComponent>(TEXT("ParkAmbience"));
    ParkAmbience->SetupAttachment(ParkRoot);
    ParkAmbience->SetAutoActivate(false);
    ParkAmbience->bAllowSpatialization = false;
    DefaultPawnClass = nullptr;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> SkyMesh(TEXT("/Engine/EngineSky/SM_SkySphere.SM_SkySphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> SkyMaterial(TEXT("/Game/RealScenery/ParkHorizon/M_ParkHorizon.M_ParkHorizon"));
    DomeMesh = SkyMesh.Object;
    DomeMaterial = SkyMaterial.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
    Forms[0] = Cube.Object;
    Forms[1] = Cylinder.Object;
    Forms[2] = Sphere.Object;
    Forms[3] = Cone.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Rounded(TEXT("/Game/RealScenery/ParkFittings/RoundedFitting/StaticMeshes/RoundedFitting"));
    Forms[4] = Rounded.Succeeded() ? Rounded.Object : Cube.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> ChairShell(
        TEXT("/Game/RealScenery/ParkFittings/FlightChairShell/StaticMeshes/FlightChairShell"));
    Forms[5] = ChairShell.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> FerrisShell(
        TEXT("/Game/RealScenery/ParkFittings/FerrisCabin/StaticMeshes/FerrisCabin"));
    Forms[6] = FerrisShell.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> FlightChain(
        TEXT("/Game/RealScenery/ParkFittings/FlightChairChain.FlightChairChain"));
    Forms[int32(EForm::FlightChain)] = FlightChain.Object;
}

void AOutdoorParkMode::BeginPlay()
{
    Super::BeginPlay();
#if PLATFORM_ANDROID
    char EmulatorProperty[PROP_VALUE_MAX] = {};
    __system_property_get("ro.kernel.qemu", EmulatorProperty);
    bEmulator = FCStringAnsi::Strcmp(EmulatorProperty, "1") == 0;
#endif
    Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkEnamel.ParkEnamel"));
    LightSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/InterfaceSurface.InterfaceSurface"));
    OakSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/WorkshopOak.WorkshopOak"));
    PavingSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/RealParkPavers.RealParkPavers"));
    CoasterSoffitSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/CoasterSoffit.CoasterSoffit"));
    CoasterGripSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/CoasterGripEdge.CoasterGripEdge"));
    SteelSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkBrushedSteel.ParkBrushedSteel"));
    ConcreteSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkGround/M_Aggregate.M_Aggregate"));
    AsphaltSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkGround/M_Asphalt.M_Asphalt"));
    CabinGlass = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkCabinGlass"));
    FerrisGlass = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_FerrisGlass.M_FerrisGlass"));
    FerrisFloorSurface = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/FerrisCabinFloor"));
    FerrisFabricSurface = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/FerrisCabinFabric"));
    WaterSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkChannelWater.ParkChannelWater"));
    TurfSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkTurf.ParkTurf"));
    MeadowSurface = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/ParkGround/M_Meadow.M_Meadow"));
    SetActorHiddenInGame(false);
    AssemblePark();
    ViewCamera = GetWorld()->SpawnActor<ACameraActor>();
    auto* Camera = ViewCamera->GetCameraComponent();
    Camera->SetFieldOfView(78.0f);
    Camera->PostProcessSettings.bOverride_BloomIntensity = true;
    Camera->PostProcessSettings.BloomIntensity = 0.22f;
    Camera->bConstrainAspectRatio = false;
    int32 InitialView = 0;
    FParse::Value(FCommandLine::Get(), TEXT("ParkView="), InitialView);
    FParse::Value(FCommandLine::Get(), TEXT("ParkCapture="), CaptureDirectory);
    StartParkAmbience();
#if WITH_EDITOR
    bCaptureParkHands = !CaptureDirectory.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureHands"));
#endif
    BuildParkHands();
    if (CaptureDirectory.IsEmpty() || FParse::Param(FCommandLine::Get(), TEXT("ParkCaptureControls"))
        || FParse::Param(FCommandLine::Get(), TEXT("ParkCaptureCoasterDispatch"))
        || FParse::Param(FCommandLine::Get(), TEXT("ParkCaptureCoasterArrival"))
        || FParse::Param(FCommandLine::Get(), TEXT("ParkCaptureFlumeDock"))
        || FParse::Param(FCommandLine::Get(), TEXT("ParkCaptureFlumeSplash")))
    {
        AimDot = NewObject<UStaticMeshComponent>(this);
        AimDot->SetupAttachment(ParkRoot);
        AimDot->SetStaticMesh(Forms[int32(EForm::Sphere)]);
        AimDot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        AimDot->SetCastShadow(false);
        AimDot->SetVisibility(false);
        if (LightSurface)
        {
            auto* DotColor = UMaterialInstanceDynamic::Create(LightSurface, AimDot);
            DotColor->SetVectorParameterValue(TEXT("Tint"), FLinearColor::White);
            AimDot->SetMaterial(0, DotColor);
        }
        AimDot->RegisterComponent();
        ReturnLabel = NewObject<UTextRenderComponent>(this);
        ReturnLabel->SetupAttachment(ParkRoot);
        if (UFont* Font = LoadObject<UFont>(nullptr, TEXT("/Game/Fonts/WorkshopChinese.WorkshopChinese")))
        {
            ReturnLabel->SetFont(Font);
        }
        if (auto* TextMaterial = LoadObject<UMaterialInterface>(
            nullptr,TEXT("/Game/Materials/ParkControlText.ParkControlText")))
        {
            ReturnLabel->SetTextMaterial(TextMaterial);
        }
        ReturnLabel->SetWorldSize(7.5f);
        ReturnLabel->SetHorizontalAlignment(EHTA_Center);
        ReturnLabel->SetVerticalAlignment(EVRTA_TextCenter);
        ReturnLabel->SetCastShadow(false);
        ReturnLabel->RegisterComponent();
        RideHint = DuplicateObject<UTextRenderComponent>(ReturnLabel, this);
        RideHint->SetupAttachment(ParkRoot);
        RideHint->SetWorldSize(6.5f);
        RideHint->RegisterComponent();
        ReturnBacking = CreateControlBacking(ReturnLabel, ReturnWidth, false);
        RideBacking = CreateControlBacking(RideHint, RideWidth, true);
    }
    SetView(FMath::Clamp(InitialView, 0, 9));
    NextCaptureAt = GetWorld()->GetTimeSeconds() + 5.0;
}

void AOutdoorParkMode::Form(EForm Shape, EColor Finish, FVector Location, FVector Dimensions, FRotator Rotation, bool bLights)
{
    UStaticMesh* Mesh = Forms[int32(Shape)];
    if (!Mesh)
    {
        return;
    }
    const bool bMovingPart = RecordingSwing != INDEX_NONE || bRecordingTower || bRecordingCarousel
        || bRecordingFerrisRim || RecordingFerrisCabin != INDEX_NONE
        || bRecordingChairCanopy || RecordingChair != INDEX_NONE || BuildingParadeFloat != INDEX_NONE;
    int32 MovingLayer = 5;
    if (RecordingSwing != INDEX_NONE)
    {
        MovingLayer = RecordingSwing + 1;
    }
    else if (bRecordingTower)
    {
        MovingLayer = 4;
    }
    else if (bRecordingFerrisRim || RecordingFerrisCabin != INDEX_NONE)
    {
        MovingLayer = bRecordingFerrisRim ? 6 : 7;
    }
    else if (bRecordingChairCanopy || RecordingChair != INDEX_NONE)
    {
        MovingLayer = bRecordingChairCanopy ? 8 : 9;
    }
    if (BuildingParadeFloat != INDEX_NONE)
    {
        MovingLayer = 10+BuildingParadeFloat;
    }
    const int32 Layer = bMovingPart
        ? -MovingLayer * DistrictBatchSize
        : bLights ? XRLayer + BuildingDistrict * DistrictBatchSize : 0;
    const int32 Key = Layer + int32(Shape) * 32 + int32(Finish);
    auto& Batch = Batches.FindOrAdd(Key);
    if (!Batch)
    {
        Batch = NewObject<UInstancedStaticMeshComponent>(this);
        USceneComponent* MovingRoot = bRecordingCarousel ? CarouselDrive.Get()
            : bRecordingFerrisRim ? FerrisRotor.Get() : bRecordingChairCanopy ? ChairRotor.Get()
            : BuildingParadeFloat != INDEX_NONE ? ParadeFloatRoots[BuildingParadeFloat].Get() : nullptr;
        Batch->SetupAttachment(MovingRoot ? MovingRoot : ParkRoot.Get());
        if (MovingRoot)
        {
            Batch->SetRelativeLocation(-MovingRoot->GetRelativeLocation());
        }
        if (bMovingPart)
        {
            Batch->SetMobility(EComponentMobility::Movable);
        }
        Batch->SetStaticMesh(Mesh);
        UMaterialInterface* Base = bLights || Finish == EColor::IvoryLight ? LightSurface.Get() : Surface.Get();
        if (!bLights && Finish == EColor::Water && WaterSurface)
        {
            Base = WaterSurface;
        }
        else if (!bLights && Finish == EColor::Concrete && ConcreteSurface)
        {
            Base = ConcreteSurface;
        }
        else if (!bLights && Finish == EColor::Asphalt && AsphaltSurface)
        {
            Base = AsphaltSurface;
        }
        else if (!bLights && Finish == EColor::Wood && OakSurface)
        {
            Base = OakSurface;
        }
        else if (!bLights && Finish == EColor::Paving && PavingSurface)
        {
            Base = PavingSurface;
        }
        else if (!bLights && CoasterSoffitSurface
            && (Finish == EColor::CoasterSoffit || Finish == EColor::CoasterQueueRoof))
        {
            Base = CoasterSoffitSurface;
        }
        else if (!bLights && Finish == EColor::CoasterGrip && CoasterGripSurface)
        {
            Base = CoasterGripSurface;
        }
        else if (!bLights && Finish == EColor::Steel && SteelSurface)
        {
            Base = SteelSurface;
        }
        else if (!bLights && Finish == EColor::FerrisFloor && FerrisFloorSurface)
        {
            Base = FerrisFloorSurface;
        }
        else if (!bLights && Finish == EColor::FerrisFabric && FerrisFabricSurface)
        {
            Base = FerrisFabricSurface;
        }
        else if (!bLights && Finish == EColor::Glazing && RecordingFerrisCabin != INDEX_NONE && FerrisGlass)
        {
            Base = FerrisGlass;
        }
        else if (!bLights && Finish == EColor::Glazing && CabinGlass)
        {
            Base = CabinGlass;
        }
        else if (!bLights && MeadowSurface && Finish == EColor::Lawn)
        {
            Base = MeadowSurface;
        }
        else if (!bLights && TurfSurface && (Finish == EColor::Lawn || Finish == EColor::Leaf
            || Finish == EColor::Moss || Finish == EColor::DarkLeaf))
        {
            Base = TurfSurface;
        }
        if (Base)
        {
            auto* Color = UMaterialInstanceDynamic::Create(Base, Batch);
            Color->SetVectorParameterValue(TEXT("Tint"), Base == MeadowSurface ? FLinearColor::White
                : FLinearColor(ParkPalette[int32(Finish)]));
            if (Base == TurfSurface && Finish != EColor::Lawn)
            {
                Color->SetScalarParameterValue(TEXT("Tiling"), 1.0f / 48.0f);
            }
            const bool bSeatPad = Finish == EColor::SeatVinyl
                || (RecordingFerrisCabin != INDEX_NONE && Finish == EColor::Sand);
            Color->SetScalarParameterValue(TEXT("Roughness"), bSeatPad ? .74f
                : Finish == EColor::BumperRubber ? .86f
                : Finish == EColor::Water ? .20f : Finish == EColor::Wood ? .74f : .44f);
            Batch->SetMaterial(0, Color);
        }
        Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Batch->SetCastShadow(!bLights && Finish != EColor::IvoryLight && Finish != EColor::Glazing
            && Shape != EForm::FlightChain);
        Batch->SetVisibility(!bLights);
        Batch->RegisterComponent();
    }
    const FTransform Rest(Rotation, Location, Dimensions / 100.0);
    const int32 Instance = Batch->AddInstance(Rest);
    if (bRecordingTower)
    {
        TowerSeats.Add({Batch.Get(), Instance, Rest});
    }
    else if (RecordingSwing != INDEX_NONE)
    {
        SwingRides[RecordingSwing].Parts.Add({Batch.Get(), Instance, Rest});
    }
    else if (RecordingFerrisCabin != INDEX_NONE)
    {
        FerrisCabins[RecordingFerrisCabin].Parts.Add({Batch.Get(), Instance, Rest});
    }
    else if (RecordingChair != INDEX_NONE)
    {
        FlightChairs[RecordingChair].Parts.Add({Batch.Get(), Instance, Rest});
    }
}

void AOutdoorParkMode::Box(EColor Finish, FVector Location, FVector Dimensions, FRotator Rotation)
{
    Form(EForm::Cube, Finish, Location, Dimensions, Rotation);
}

void AOutdoorParkMode::RoundedBox(EColor Finish, FVector Location, FVector Dimensions, FRotator Rotation)
{
    Form(EForm::Rounded, Finish, Location, Dimensions, Rotation);
}

void AOutdoorParkMode::Disk(EColor Finish, FVector Location, double Radius, double Height)
{
    Form(EForm::Cylinder, Finish, Location, FVector(2 * Radius, 2 * Radius, Height));
}

void AOutdoorParkMode::Beam(EColor Finish, FVector From, FVector To, double Width)
{
    const FVector Delta = To - From;
    Box(Finish, (From + To) * 0.5, FVector(Delta.Size() + Width * 0.45, Width, Width), Delta.Rotation());
}

void AOutdoorParkMode::Tube(EColor Finish, FVector From, FVector To, double Diameter)
{
    const FVector Axis = To - From;
    Form(EForm::Cylinder, Finish, (From + To) * 0.5, {Diameter, Diameter, Axis.Size()},
        FRotationMatrix::MakeFromZ(Axis).Rotator());
}

void AOutdoorParkMode::Hoop(EColor Finish, FVector Center, FVector AxisA, FVector AxisB, double Radius, double Width, int32 Segments)
{
    for (int32 Index = 0; Index < Segments; ++Index)
    {
        const double A = UE_DOUBLE_TWO_PI * Index / Segments;
        const double B = UE_DOUBLE_TWO_PI * (Index + 1) / Segments;
        Beam(Finish, Center + Radius * (AxisA * FMath::Cos(A) + AxisB * FMath::Sin(A)),
            Center + Radius * (AxisA * FMath::Cos(B) + AxisB * FMath::Sin(B)), Width);
    }
}

void AOutdoorParkMode::Fence(FVector A, FVector B, double Height)
{
    const int32 Count = FMath::Max(1, FMath::CeilToInt((B - A).Size() / 125.0));
    Tube(EColor::Steel, A + FVector(0, 0, Height), B + FVector(0, 0, Height), 5.5);
    Tube(EColor::Teal, A + FVector(0, 0, Height * 0.42), B + FVector(0, 0, Height * 0.42), 3.8);
    for (int32 Index = 0; Index <= Count; ++Index)
    {
        const FVector Foot = FMath::Lerp(A, B, double(Index) / Count);
        Tube(EColor::Teal, Foot, Foot + FVector(0, 0, Height), 6.5);
        Disk(EColor::Steel, Foot + FVector(0, 0, 2), 8, 4);
    }
}

void AOutdoorParkMode::FixtureLight(FVector Position, float Lumens, float Radius)
{
    auto* Fixture = NewObject<UPointLightComponent>(this);
    Fixture->SetupAttachment(ParkRoot);
    Fixture->SetRelativeLocation(Position);
    Fixture->SetMobility(EComponentMobility::Movable);
    Fixture->SetIntensityUnits(ELightUnits::Lumens);
    Fixture->SetIntensity(Lumens);
    Fixture->SetAttenuationRadius(Radius);
    Fixture->SetLightColor(FLinearColor(FColor(255,233,206)));
    Fixture->SetCastShadows(false);
    Fixture->RegisterComponent();
}

void AOutdoorParkMode::Pavilion(FVector Center, FVector2D Dimensions, double Eave, EColor Roof)
{
    const double HalfX = Dimensions.X / 2.0;
    const double HalfY = Dimensions.Y / 2.0;
    Box(EColor::Paving, Center + FVector(0, 0, 12), {Dimensions.X + 60, Dimensions.Y + 60, 24});
    for (double Side : {-1.0, 1.0})
    {
        for (double Row : {-1.0, 0.0, 1.0})
        {
            const FVector Foot = Center + FVector(Row * (HalfX - 35), Side * (HalfY - 35), 0);
            Box(EColor::Wood, Foot + FVector(0, 0, Eave / 2), {26, 26, Eave});
            Box(EColor::Concrete, Foot + FVector(0, 0, 28), {38, 38, 56});
            Box(EColor::Steel, Foot + FVector(0,0,57), {32,32,6});
            for (double Direction : {-1.0, 1.0})
            {
                if (FMath::Abs(Row + Direction * 0.1) <= 1)
                {
                    Beam(EColor::Wood, Foot + FVector(0,0,Eave-94),
                        Foot + FVector(Direction*82,0,Eave-15), 12);
                }
            }
        }
        Box(Roof, Center + FVector(0, Side * HalfY / 2, Eave + HalfY * 0.125),
            {Dimensions.X + 120, HalfY * 1.07 + 40, 24}, FRotator(0, 0, Side * 14.0));
        Box(EColor::Cream, Center + FVector(0, Side * (HalfY + 23), Eave - 1), {Dimensions.X + 120, 12, 21});
        Beam(EColor::Wood, Center + FVector(-HalfX, Side * (HalfY - 35), Eave - 15),
            Center + FVector(HalfX, Side * (HalfY - 35), Eave - 15), 26);
        for (double Row : {-0.85, -0.43, 0.0, 0.43, 0.85})
        {
            Beam(EColor::Wood, Center + FVector(Row * HalfX, 0, Eave + HalfY * 0.25 - 20),
                Center + FVector(Row * HalfX, Side * HalfY, Eave - 16), 24);
        }
    }
    Box(EColor::Gold, Center + FVector(0, 0, Eave + HalfY * 0.25 + 12), {Dimensions.X + 125, 24, 19});
}

void AOutdoorParkMode::BuildCoasterTrack(double Spacing, double Width)
{
    const TArray<FVector>& Path = CoasterPath;
    double Distance = 0;
    double NextTie = 0;
    double NextSupport = 360;
    for (int32 Index = 1; Index < Path.Num(); ++Index)
    {
        const FVector A = Path[Index - 1];
        const FVector B = Path[Index];
        const double Length = FVector::Distance(A, B);
        if (Length < UE_SMALL_NUMBER)
        {
            continue;
        }
        const FQuat AtA = SampleCoaster(Distance).GetRotation();
        const double End = Distance + Length;
        const FQuat AtB = SampleCoaster(End).GetRotation();
        const FVector RightA = AtA.GetRightVector()*(Spacing*.5);
        const FVector RightB = AtB.GetRightVector()*(Spacing*.5);
        Tube(EColor::Teal,A-RightA,B-RightB,Width);
        Tube(EColor::Teal,A+RightA,B+RightB,Width);
        Tube(EColor::Teal,A-AtA.GetUpVector()*37,B-AtB.GetUpVector()*37,Width*1.65);

        while (NextTie < End)
        {
            const double Alpha = (NextTie-Distance)/Length;
            const FVector Point = FMath::Lerp(A,B,Alpha);
            const FVector Right = FMath::Lerp(RightA,RightB,Alpha);
            const FVector Up = FMath::Lerp(AtA.GetUpVector(),AtB.GetUpVector(),Alpha).GetSafeNormal();
            const bool bLiftTie = NextTie >= CoasterLiftStart && NextTie < CoasterLiftEnd;
            const FVector Center = Point-Up*(bLiftTie ? 13 : 0);
            Beam(EColor::Steel,Center-Right*1.2,Center+Right*1.2,Width*.67);
            NextTie += 119;
        }
        const FVector Across = FVector::CrossProduct(FVector::UpVector,B-A).GetSafeNormal2D();
        while (NextSupport < End)
        {
            const FVector Top = FMath::Lerp(A, B, (NextSupport-Distance) / Length);
            const bool bLiftPortal = NextSupport >= CoasterLiftStart && NextSupport < CoasterLiftEnd && Top.Z > 1140;
            NextSupport += bLiftPortal ? 790 : 560;
            if (Top.Z < 122)
            {
                continue;
            }
            bool bLowerTrack = false;
            for (int32 Other = 1; Other < Path.Num(); ++Other)
            {
                const FVector Start = Path[Other-1];
                const FVector Delta = Path[Other] - Start;
                const FVector XY(Delta.X, Delta.Y, 0);
                const double T = FMath::Clamp(FVector::DotProduct(Top-Start, XY) /
                    FMath::Max(1.0, XY.SizeSquared()), 0.0, 1.0);
                const FVector Nearest = Start + T * Delta;
                const double Clearance = bLiftPortal ? 460 : 290;
                if (FVector::DistSquared2D(Top, Nearest) < FMath::Square(Clearance) && Nearest.Z < Top.Z - 240)
                {
                    bLowerTrack = true;
                    break;
                }
            }
            if (bLowerTrack)
            {
                continue;
            }
            const FVector Foot(Top.X,Top.Y,0);
            const double HeightFraction = FMath::Clamp(Top.Z/4200.0,0.0,1.0);
            const double Spread = FMath::Lerp(137.0,bLiftPortal ? 350.0 : 302.0,HeightFraction);
            const double Diameter = bLiftPortal ? FMath::Lerp(45.0,79.0,HeightFraction)
                : FMath::Lerp(29.0,57.0,HeightFraction);
            const FVector Header = Top - FVector(0,0,bLiftPortal ? 118 : 30);
            const double HeadOffset = bLiftPortal ? 92.0 : 0.0;
            const FVector Pedestal(0,0,40);
            for (double Side : {-1.0,1.0})
            {
                const FVector Anchor = Foot + Across * (Spread * Side);
                Disk(EColor::Concrete, Anchor + FVector(0,0,18), Diameter * 1.6, 36);
                Disk(EColor::Steel, Anchor + FVector(0,0,38), Diameter*.72, 5);
                Tube(EColor::Sand, Anchor+Pedestal, Header+Across*(HeadOffset*Side), Diameter);
                if (bLiftPortal)
                {
                    for (double Angle : {45.0,135.0,225.0,315.0})
                    {
                        const FVector Bolt = Anchor+FVector(0,0,42)+Across.RotateAngleAxis(Angle,FVector::UpVector)*(Diameter*.62);
                        Disk(EColor::Steel,Bolt,4.1,6);
                    }
                }
            }
            if (bLiftPortal)
            {
                // The crosshead transfers the spine load to two separated legs.
                const FVector EndOfHead = Across*(HeadOffset+Diameter*.32);
                Beam(EColor::Sand,Header-EndOfHead,Header+EndOfHead,Diameter*.78);
                Beam(EColor::Steel,Header+FVector(0,0,16),Top-FVector(0,0,33),Diameter*.72);
            }
            if (Top.Z > 1600)
            {
                const FVector Brace = FMath::Lerp(Foot+Pedestal,Header,.53);
                const FVector BraceEnd = Across*FMath::Lerp(Spread,HeadOffset,.53);
                Tube(EColor::Sand,Brace-BraceEnd,Brace+BraceEnd,Diameter*.52);
                if (bLiftPortal)
                {
                    const FVector High = FMath::Lerp(Foot+Pedestal,Header,.77);
                    const FVector HighEnd = Across*FMath::Lerp(Spread,HeadOffset,.77);
                    Tube(EColor::Sand,Brace-BraceEnd,High+HighEnd,Diameter*.44);
                    Tube(EColor::Sand,Brace+BraceEnd,High-HighEnd,Diameter*.44);
                }
            }
        }
        Distance = End;
    }
}

void AOutdoorParkMode::Tree(FVector Ground, double Scale, bool bPink)
{
    ParkTreePlacements.Add({Ground,(bPink ? 441 : 478)*Scale});
    AddParkTreeShadow(Ground,Scale);
}

void AOutdoorParkMode::AddParkTreeShadow(FVector Ground, double Scale)
{
    using namespace OutdoorParkLayout;
    const bool bNearPendulum = FVector::DistSquared2D(Ground,GiantPendulumGround) < FMath::Square(4800.0);
    if (Ground.SizeSquared2D() > FMath::Square(RingRadius + 6500) && !bNearPendulum)
    {
        return;
    }
    if (!ParkContactShadows)
    {
        auto* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkContactShadow"));
        if (!Material)
        {
            return;
        }
        ParkContactShadows = NewObject<UInstancedStaticMeshComponent>(this);
        ParkContactShadows->SetupAttachment(ParkRoot);
        ParkContactShadows->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane")));
        ParkContactShadows->SetMaterial(0, Material);
        ParkContactShadows->SetCastShadow(false);
        ParkContactShadows->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        ParkContactShadows->RegisterComponent();
    }
    ParkContactShadows->AddInstance(FTransform(FRotator(0,34,0),
        Ground + FVector(72*Scale,39*Scale,3), FVector(4.2*Scale,2.65*Scale,1)));
}

void AOutdoorParkMode::Shrub(FVector Ground, double Height)
{
    PlantCards(Ground, Height, true);
}

void AOutdoorParkMode::PlantCards(FVector Ground, double Height, bool bShrub)
{
    auto& PlantBatches = bShrub ? ShrubCards : TreeCards;
    const double Angle = FMath::Fmod(Ground.X * .19 + Ground.Y * .07, 360.0);
    for (int32 View = 0; View < 2; ++View)
    {
        if (!PlantBatches[View])
        {
            auto* Cards = NewObject<UInstancedStaticMeshComponent>(this);
            Cards->SetupAttachment(ParkRoot);
            Cards->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane")));
            const FString Path = FString::Printf(TEXT("/Game/RealScenery/Foliage/M_%s%d"),
                bShrub ? TEXT("Shrub") : TEXT("Tree"), View);
            if (auto* Material = LoadObject<UMaterialInterface>(nullptr, *Path))
            {
                Cards->SetMaterial(0, Material);
            }
            else
            {
                continue;
            }
            Cards->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Cards->SetCastShadow(false);
            Cards->RegisterComponent();
            PlantBatches[View] = Cards;
        }
        // The shrub atlases leave an eight-percent margin below their roots.
        const double Base = bShrub ? .418 : .49;
        PlantBatches[View]->AddInstance(FTransform(FRotator(0, Angle + View * 90, 90),
            Ground + FVector(0,0,Height * Base), FVector(Height / 100)));
    }
}

UTextRenderComponent* AOutdoorParkMode::Sign(FVector Location, const TCHAR* Caption, FRotator Facing, double Scale)
{
    RoundedBox(EColor::Teal, Location, FVector(19,198,58)*Scale, Facing);
    auto* Label = NewObject<UTextRenderComponent>(this);
    Label->SetupAttachment(ParkRoot);
    Label->SetRelativeLocationAndRotation(Location + Facing.Vector() * (13*Scale), Facing);
    Label->SetRelativeScale3D(FVector(Scale));
    if (UFont* Font = LoadObject<UFont>(nullptr, TEXT("/Game/Fonts/WorkshopChinese.WorkshopChinese")))
    {
        Label->SetFont(Font);
    }
    Label->SetWorldSize(30);
    Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetVerticalAlignment(EVRTA_TextCenter);
    Label->SetTextRenderColor(FColor(255, 235, 191));
    Label->SetText(FText::FromString(Caption));
    Label->SetCastShadow(false);
    Label->RegisterComponent();
    return Label;
}

void AOutdoorParkMode::AssemblePark()
{
    auto* Sun = NewObject<UDirectionalLightComponent>(this);
    Sun->SetupAttachment(ParkRoot);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetRelativeRotation(FRotator(-38, 34, 0));
    Sun->SetIntensity(2.95f);
    Sun->SetLightColor(FLinearColor(FColor(255, 246, 231)));
    Sun->SetCastShadows(true);
    Sun->SetLightSourceAngle(1.25f);
    Sun->SetDynamicShadowDistanceMovableLight(5700);
    Sun->SetDynamicShadowCascades(2);
    Sun->SetAtmosphereSunLight(true);
    Sun->RegisterComponent();
    ParkSun = Sun;

    auto* Atmosphere = NewObject<USkyAtmosphereComponent>(this);
    Atmosphere->SetupAttachment(ParkRoot);
    Atmosphere->RegisterComponent();
    if (DomeMesh && DomeMaterial)
    {
        auto* Dome = NewObject<UStaticMeshComponent>(this);
        Dome->SetupAttachment(ParkRoot);
        Dome->SetStaticMesh(DomeMesh);
        Dome->SetRelativeScale3D(FVector(450));
        auto* DuskMaterial = LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/RealScenery/ParkHorizon/M_ParadeSky.M_ParadeSky"));
        if (DuskMaterial)
        {
            ParadeSky = UMaterialInstanceDynamic::Create(DuskMaterial,Dome);
        }
        Dome->SetMaterial(0,ParadeSky ? ParadeSky.Get() : DomeMaterial.Get());
        Dome->SetCastShadow(false);
        Dome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Dome->RegisterComponent();
    }
    auto* Ambient = NewObject<USkyLightComponent>(this);
    Ambient->SetupAttachment(ParkRoot);
    Ambient->SourceType = SLS_SpecifiedCubemap;
    Ambient->SetCubemap(LoadObject<UTextureCube>(nullptr,
        TEXT("/Engine/MapTemplates/Sky/DaylightAmbientCubemap.DaylightAmbientCubemap")));
    Ambient->SetIntensity(0.88f);
    Ambient->SetCastShadows(false);
    Ambient->RegisterComponent();
    ParkAmbient = Ambient;
    auto* Haze = NewObject<UExponentialHeightFogComponent>(this);
    Haze->SetupAttachment(ParkRoot);
    Haze->SetFogDensity(0.0045f);
    Haze->SetFogHeightFalloff(0.09f);
    Haze->SetStartDistance(10500.0f);
    Haze->SetFogInscatteringColor(FLinearColor(0.63f, 0.52f, 0.43f));
    Haze->RegisterComponent();
    ParkHaze = Haze;

    Box(EColor::Lawn, {0, 0, -70}, {110000, 110000, 105});
    Form(EForm::Cylinder, EColor::Lawn, {0, 0, -15},
        {2 * OutdoorParkLayout::HalfWidth, 2 * OutdoorParkLayout::HalfDepth, 49});
    Disk(EColor::Concrete, {0, 0, 9}, 2070, 12);
    BuildFountain(FVector::ZeroVector, false);
    for (int32 Index = 0; Index < 48; ++Index)
    {
        const double A = UE_DOUBLE_TWO_PI * Index / 48.0;
        const double B = UE_DOUBLE_TWO_PI * (Index + 1) / 48.0;
        const FVector Here(OutdoorParkLayout::HalfWidth * FMath::Cos(A), OutdoorParkLayout::HalfDepth * FMath::Sin(A), 0);
        const FVector Next(OutdoorParkLayout::HalfWidth * FMath::Cos(B), OutdoorParkLayout::HalfDepth * FMath::Sin(B), 0);
        Beam(EColor::Cream, Here + FVector(0,0,85), Next + FVector(0,0,85), 60);
        const int32 RoadSector = Index*OutdoorParkLayout::ParadeSections/48;
        if (FMath::Abs(RoadSector-OutdoorParkLayout::ParadeTheatreSection) > 7
            && FMath::Abs(RoadSector-OutdoorParkLayout::ParadeWaterGardenSection) > 7)
        {
            Tree(Here*.95,1.05+.43*FMath::Square(FMath::Sin(Index*2.41)),Index%6==0);
        }
    }

    const FVector Centers[] = {{2400,11400,0}, {12350,7500,0}, {-10200,9400,0},
        {-11700,3450,0}, OutdoorParkLayout::CarouselGround, OutdoorParkLayout::FlightChairCenter, OutdoorParkLayout::PirateGround,
        OutdoorParkLayout::GiantPendulumGround, OutdoorParkLayout::DropTowerGround};
    void (AOutdoorParkMode::* const Builders[])(FVector) = {
        &AOutdoorParkMode::BuildCoaster, &AOutdoorParkMode::BuildFerrisWheel, &AOutdoorParkMode::BuildLogFlume,
        &AOutdoorParkMode::BuildBumperCars, &AOutdoorParkMode::BuildCarousel, &AOutdoorParkMode::BuildSwingRide,
        &AOutdoorParkMode::BuildPirateShip, &AOutdoorParkMode::BuildGiantPendulum, &AOutdoorParkMode::BuildDropTower};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Builders); ++Index)
    {
        BuildingDistrict = Index + 1;
        (this->*Builders[Index])(Centers[Index]);
    }

    BuildParkEntrance();
    for (int32 Index = 0; Index < 16; ++Index)
    {
        const double A = UE_DOUBLE_TWO_PI * (Index + 0.25) / 16;
        const FVector Along(FMath::Cos(A), FMath::Sin(A), 0);
        const FVector Across(-Along.Y, Along.X, 0);
        const FVector Lamp = Along * 2030.0;
        Disk(EColor::Teal, Lamp + FVector(0,0,21), 24, 34);
        Form(EForm::Cylinder, EColor::Teal, Lamp + FVector(0,0,140), {18,18,258});
        Beam(EColor::Teal, Lamp + FVector(0,0,265) - Across * 43, Lamp + FVector(0,0,265) + Across * 43, 7);
        for (double Side : {-1.0,1.0})
        {
            Form(EForm::Sphere, EColor::Gold, Lamp + FVector(0,0,286) + Across * (43 * Side), {38,38,39});
        }
    }
    BuildParkWalkways(Centers);
    BuildParadeWalk();
    BuildParadeFloats();
    BuildParkScenery();
    BuildEastLakeReflection();
    BuildDirectory();
    Views[0] = {{-44500, -15600, 26300}, {500, 1200, 590}};
}

void AOutdoorParkMode::BuildDirectory()
{
    // A visitor at the fountain can reach every district from one stationary map.
    const FVector Board(-1790, 0, 156);
    Box(EColor::Wood, Board, {12, 270, 122});
    for (double Y : {-108.0, 108.0})
    {
        Box(EColor::Steel, Board + FVector(0, Y, -84), {12, 12, 140});
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(RideNames); ++Index)
    {
        const FVector Tile = Board + FVector(-8, (Index % 3 - 1) * 86, (1 - Index / 3) * 37);
        RoundedBox(EColor::Teal, Tile, {5, 82, 33});
        auto* Label = NewObject<UTextRenderComponent>(this);
        Label->SetupAttachment(ParkRoot);
        Label->SetRelativeLocationAndRotation(Tile - FVector(3, 0, 0), FRotator(0, 180, 0));
        Label->SetFont(LoadObject<UFont>(nullptr, TEXT("/Game/Fonts/WorkshopChinese.WorkshopChinese")));
        Label->SetWorldSize(15);
        Label->SetHorizontalAlignment(EHTA_Center);
        Label->SetVerticalAlignment(EVRTA_TextCenter);
        Label->SetText(FText::FromString(RideNames[Index]));
        Label->SetCastShadow(false);
        Label->RegisterComponent();
        DirectoryLabels.Add(Label);
    }
    Box(EColor::Wood,Board+FVector(0,0,75),{13,264,32});
    ParadeDirectoryLabel = Sign(Board+FVector(-9,-87,76),TEXT("巡游大道"),FRotator(0,180,0),.42);
    TheatreDirectoryLabel = Sign(Board+FVector(-9,0,76),TEXT("演艺广场"),FRotator(0,180,0),.42);
    EastLakeDirectoryLabel = Sign(Board+FVector(-9,87,76),TEXT("湖畔栈道"),FRotator(0,180,0),.42);
    const FVector Entrance = Board+FVector(-11,0,-116);
    Box(EColor::Wood,Entrance+FVector(10,0,0),{12,118,34});
    EntranceDirectoryLabel = Sign(Entrance,TEXT("园区入口"),FRotator(0,180,0),.56);
    const FVector FountainPost(-1705,-290,0);
    RoundedBox(EColor::Concrete,FountainPost+FVector(0,0,30),{45,45,32});
    Tube(EColor::Steel,FountainPost+FVector(0,0,44),FountainPost+FVector(0,0,143),12);
    FountainWalkLabel = Sign(FountainPost+FVector(0,0,147),TEXT("喷泉步道"),FRotator(0,180,0),.79);
}

void AOutdoorParkMode::EnterParkWalk(FVector Position, double Yaw)
{
    Position.Z = (bWasXR ? 0 : 181)+FMath::Max(FlumeDockRiseAt(Position),CarouselWalkRiseAt(Position));
    ViewCamera->SetActorLocationAndRotation(Position,FRotator(0,Yaw,0));
    bAwayFromParkDirectory = true;
    bAimingParadeEntry = false;
    bAimingEastLakeEntry = false;
    bAimingTheatreEntry = false;
    bAimingParkEntrance = false;
    bAimingFountainWalk = false;
    if (ReturnLabel)
    {
        ReturnLabel->SetText(FText::FromString(TEXT("回广场")));
        PositionRideControls();
    }
}

void AOutdoorParkMode::SetView(int32 Index)
{
    StopParkRideAudio();
    StopCarousel();
    if (ChairTime >= 0)
    {
        UpdateFlightChairs(float(OutdoorParkLayout::FlightChairDuration)+.01f);
    }
    if (TowerTime >= 0)
    {
        MoveTower(0,OutdoorParkLayout::DropTowerOpenRestraint);
        PositionTowerGates(1);
        TowerTime = -1;
    }
    StopSwingRide();
    StopCoaster();
    if (FerrisTime >= 0)
    {
        FerrisTime = -1;
        FerrisDoorOpen = 1;
        SetFerrisPose(0);
    }
    if (bBumperDriving)
    {
        bBumperDriving = false;
        PositionBumperBoardGate();
        BumperTime = 0;
        BumperVelocity = FVector::ZeroVector;
        BumperSteeringAngle = 0;
        PositionBumperSteeringWheel();
        for (FVector& Offset : BumperRivalOffsets)
        {
            Offset = FVector::ZeroVector;
        }
        for (FVector& Velocity : BumperRivalVelocities)
        {
            Velocity = FVector::ZeroVector;
        }
        PositionBumperRivals();
        BumperCar->SetRelativeLocationAndRotation(BumperCenter+FVector(-370,0,37), FRotator::ZeroRotator);
    }
    FlumeTime = -1;
    bFlumeRiding = false;
    bFlumeDocked = false;
    FlumeGangway->SetRelativeRotation(FRotator::ZeroRotator);
    FlumeDockBoardSign->SetText(FText::FromString(TEXT("登船")));
    FlumeDockBoardSign->SetTextRenderColor(FColor(211,246,218));
    PositionFlumeSpray(-1);
    PositionFlumeWake(-1,false);
    ResetFlumeBoat();
    if (bEffectVisible)
    {
        ToggleEffect();
    }
    ResetConstellation();
    SelectedView = Index;
    if (Index != WalkupRide)
    {
        WalkupRide = INDEX_NONE;
        bFerrisWalkupBoarded = false;
        bBumperWalkupDriven = false;
        bPirateWalkupCompleted = false;
    }
    bAwayFromParkDirectory = false;
    bHeadAimArmed = false;
    InitialHeadDirection = FVector::ZeroVector;
    DwellTarget = INDEX_NONE;
    TargetSeconds = 0;
    FocusedView = FocusedStar = INDEX_NONE;
    bAimingReturn = false;
    if (ViewCamera)
    {
        const auto& View = Views[Index];
        FVector Eye = View.Eye;
        FRotator Rotation = (View.LookAt - View.Eye).Rotation();
        if (Index == 0 && CaptureDirectory.IsEmpty())
        {
            Eye = OutdoorParkLayout::PlazaArrival+FVector(0,0,181);
            Rotation = FRotator::ZeroRotator;
        }
        if (UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled())
        {
            FRotator TrackedRotation;
            FVector TrackedPosition;
            UHeadMountedDisplayFunctionLibrary::GetOrientationAndPosition(TrackedRotation, TrackedPosition);
            ControlEyeHeight = TrackedPosition.Z >= 70 && TrackedPosition.Z <= 220 ? TrackedPosition.Z : 165;
            Rotation.Pitch = 0;
            if (Index == 0)
            {
                Eye = OutdoorParkLayout::PlazaArrival;
                Rotation.Yaw = 0;
            }
            else
            {
                Eye.Z -= 155;
            }
        }
        ViewCamera->SetActorLocationAndRotation(Eye, Rotation);
        if (ReturnLabel)
        {
            PositionRideControls();
            bRideControlsCompact = false;
            RideControlsSeconds = 0;
            ReturnLabel->SetVisibility(true,true);
            ReturnLabel->SetText(FText::FromString(Index == 0 ? TEXT("回到家中")
                : WalkupRide != INDEX_NONE ? TEXT("出口") : TEXT("回广场")));
            SetRideHintAvailable(Index == 1 || Index == 2 || Index == 3 || Index == 4 || Index == 7 || Index == 8 || Index == 9 || Index == 5 || Index == 6);
            RideHint->SetText(FText::FromString(Index == 5 ? TEXT("启动木马") : Index == 6 ? TEXT("乘坐飞椅") : Index == 9 ? TEXT("登上座椅") : Index == 2 ? TEXT("登上座舱") : Index == 3 ? TEXT("放船") : Index == 4 ? TEXT("驾驶") : TEXT("乘坐")));
        }
    }
}

void AOutdoorParkMode::UpdateAim()
{
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC || !ViewCamera)
    {
        return;
    }
    FVector Origin;
    FRotator Rotation;
    PC->GetPlayerViewPoint(Origin, Rotation);
    FVector Direction = Rotation.Vector();
    bHeadAimOnly = bEmulator;
    if (bEmulator && bEmulatorHandAim)
    {
        const FVector HandRay = ViewCamera->GetActorTransform().TransformPosition(EmulatorHandPoint) - Origin;
        if (HandRay.SizeSquared() > 144 && (HandRay.GetSafeNormal() | Direction) > 0.4)
        {
            Direction = HandRay.GetSafeNormal();
            bHeadAimOnly = false;
        }
    }
    if (!bWasXR || bEmulator)
    {
        if (bEmulator)
        {
            float X, Y;
            if (PC->GetMousePosition(X, Y))
            {
                const FVector2D Position(X, Y);
                if (LastMouse.IsSet() && !Position.Equals(LastMouse.GetValue(), 0.7))
                {
                    bMouseAim = true;
                }
                LastMouse = Position;
            }
        }
        FVector MouseOrigin, MouseDirection;
        const bool bScreenAim = TouchAim.IsSet()
            ? PC->DeprojectScreenPositionToWorld(TouchAim->X, TouchAim->Y, MouseOrigin, MouseDirection)
            : (!bEmulator || bMouseAim) && PC->DeprojectMousePositionToWorld(MouseOrigin, MouseDirection);
        if (bScreenAim)
        {
            Origin = MouseOrigin;
            Direction = MouseDirection;
            bHeadAimOnly = false;
        }
    }
#if PLATFORM_ANDROID
    FEyeTrackerGazeData Gaze;
    if (bWasXR && !bEmulator && UEyeTrackerFunctionLibrary::GetGazeData(Gaze) && Gaze.ConfidenceValue > 0.5f
        && !Gaze.GazeOrigin.ContainsNaN() && !Gaze.GazeDirection.ContainsNaN() && !Gaze.GazeDirection.IsNearlyZero())
    {
        Origin = Gaze.GazeOrigin;
        Direction = Gaze.GazeDirection.GetSafeNormal();
    }
#endif
    if (AimDot)
    {
        AimDot->SetVisibility(bWasXR);
        if (bWasXR)
        {
            AimDot->SetWorldLocation(Origin + Direction * 90);
            AimDot->SetWorldScale3D(FVector(0.006));
        }
    }
    AimDirection = Direction;
    bAimingRideEntrance = false;
    FocusedView = INDEX_NONE;
    FocusedStar = INDEX_NONE;
    bAimingReturn = HitsControl(ReturnLabel, Origin, Direction, ReturnWidth);
    const auto FocusWalkShortcut = [&](UTextRenderComponent* Label)
    {
        const bool bHit = SelectedView == 0 && HitsRideEntrance(Label,Origin,Direction);
        if (Label)
        {
            Label->SetTextRenderColor(bHit ? FColor(255,196,68) : FColor(255,235,191));
        }
        return bHit;
    };
    bAimingParadeEntry = FocusWalkShortcut(ParadeDirectoryLabel);
    bAimingEastLakeEntry = FocusWalkShortcut(EastLakeDirectoryLabel);
    bAimingTheatreEntry = FocusWalkShortcut(TheatreDirectoryLabel);
    bAimingParkEntrance = FocusWalkShortcut(EntranceDirectoryLabel);
    bAimingFountainWalk = FocusWalkShortcut(FountainWalkLabel);
    if (ParadeTheatreLabel)
    {
        bAimingParadeTheatre = SelectedView == 0 && ParadeTheatreTime < 0
            && HitsRideEntrance(ParadeTheatreLabel,Origin,Direction);
        ParadeTheatreLabel->SetTextRenderColor(bAimingParadeTheatre ? FColor(255,196,68) : FColor(255,235,191));
    }
    if (ParadeFloatLabel)
    {
        bAimingParadeFloats = SelectedView == 0 && ParadeFloatProgress < 0
            && HitsRideEntrance(ParadeFloatLabel,Origin,Direction);
        ParadeFloatLabel->SetTextRenderColor(bAimingParadeFloats ? FColor(255,196,68) : FColor(255,235,191));
    }
    bAimingFlumeBoard = false;
    const bool bFlumeBoarding = FlumeTime < 0 && !bFlumeRiding;
    const FColor FlumeBoardColor = bFlumeBoarding ? FColor(255,235,191) : FColor(149,176,166);
    for (auto* Label : {FlumeBoardSign.Get(), FlumeDockBoardSign.Get()})
    {
        if (Label)
        {
            const bool bHit = bFlumeBoarding && (SelectedView == 0 || SelectedView == 3)
                && HitsRideEntrance(Label, Origin, Direction);
            const FColor Idle = Label == FlumeDockBoardSign && (bFlumeBoarding || bFlumeDocked)
                ? FColor(211,246,218) : FlumeBoardColor;
            Label->SetTextRenderColor(bHit ? FColor(255,196,68) : Idle);
            bAimingFlumeBoard |= bHit;
        }
    }
    bAimingBumperBoard = (SelectedView == 0 || SelectedView == 4) && !bBumperDriving
        && HitsRideEntrance(BumperBoardSign,Origin,Direction);
    if (BumperBoardSign)
    {
        BumperBoardSign->SetTextRenderColor(bAimingBumperBoard ? FColor(255,196,68) : FColor(255,235,191));
    }
    CarouselBoardDeck = INDEX_NONE;
    for (int32 Deck = 0; Deck < UE_ARRAY_COUNT(CarouselBoardSigns); ++Deck)
    {
        if (auto* Label = CarouselBoardSigns[Deck].Get())
        {
            const bool bHit = (SelectedView == 0 || SelectedView == 5) && CarouselTime < 0
                && HitsRideEntrance(Label,Origin,Direction);
            Label->SetTextRenderColor(bHit ? FColor(255,196,68) : FColor(255,235,191));
            if (bHit)
            {
                CarouselBoardDeck = Deck;
            }
        }
    }
    if (CarouselUpperGateSign)
    {
        const bool bUpperGate = SelectedView == 0 && CarouselTime < 0
            && HitsRideEntrance(CarouselUpperGateSign,Origin,Direction);
        CarouselUpperGateSign->SetTextRenderColor(bUpperGate ? FColor(255,196,68) : FColor(255,235,191));
        if (bUpperGate)
        {
            CarouselBoardDeck = 1;
        }
    }
    const bool bSwingFocused = SwingTarget && SwingTarget->IsVisible()
        && ((SwingTarget->GetComponentLocation() - Origin).GetSafeNormal() | Direction) > 0.996;
    if (SwingTarget && bSwingFocused != bAimSwingTarget)
    {
        if (auto* Tint = Cast<UMaterialInstanceDynamic>(SwingTarget->GetMaterial(0)))
        {
            Tint->SetVectorParameterValue(TEXT("Tint"),bSwingFocused ? SwingTargetFocused : SwingTargetIdle);
        }
    }
    bAimSwingTarget = bSwingFocused;
    const bool bStationAction = (SelectedView != 5 || CarouselTime < 0)
        && (SelectedView != 6 || ChairTime < 0)
        && (SelectedView != 9 || TowerTime < 0 || CanReleaseTower());
    const bool bAimRideButton = HitsControl(RideHint, Origin, Direction, RideWidth);
    bool bAimPirateSign = false;
    if (SelectedView == 7)
    {
        if (auto* Label = RideEntranceLabels[7].Get())
        {
            bAimPirateSign = ActiveSwing == INDEX_NONE && HitsRideEntrance(Label,Origin,Direction);
            Label->SetTextRenderColor(bAimPirateSign ? FColor(255,196,68) : FColor(255,235,191));
        }
    }
    bAimSwingBoard = bStationAction && (SelectedView != 2 || FerrisTime < 0) && ActiveSwing == INDEX_NONE
        && !bCoasterActive && FlumeTime < 0 && !bFlumeRiding && !bBumperDriving && (bAimRideButton || bAimPirateSign);
    const auto UpdateControlTint = [](UStaticMeshComponent* Backing, bool bPrimary, bool bFocused)
    {
        if (auto* Material = Backing ? Cast<UMaterialInstanceDynamic>(Backing->GetMaterial(0)) : nullptr)
        {
            Material->SetVectorParameterValue(TEXT("Tint"),RideControlColor(bPrimary,bFocused));
        }
    };
    UpdateControlTint(RideBacking,true,bAimSwingBoard);
    UpdateControlTint(ReturnBacking,false,bAimingReturn);
    if (RideHint && RideHint->IsVisible())
    {
        RideHint->SetTextRenderColor(bAimSwingBoard ? FColor(255,245,213) : FColor::White);
    }
    if (ReturnLabel)
    {
        ReturnLabel->SetTextRenderColor(bAimingReturn ? FColor(255,245,213) : FColor(203,226,229));
    }
    double Best = 0.996;
    if (SelectedView == 0)
    {
        for (int32 Index = 1; Index < UE_ARRAY_COUNT(RideEntranceLabels); ++Index)
        {
            if (auto* Label = RideEntranceLabels[Index].Get())
            {
                const bool bHit = HitsRideEntrance(Label, Origin, Direction);
                Label->SetTextRenderColor(bHit ? FColor(255, 196, 68) : FColor(255, 235, 191));
                if (bHit)
                {
                    FocusedView = Index;
                    bAimingRideEntrance = true;
                }
            }
        }
        for (int32 Index = 0; Index < DirectoryLabels.Num(); ++Index)
        {
            auto* Label = DirectoryLabels[Index].Get();
            const FVector Center = Label->GetComponentLocation();
            bool bHit = false;
            if (Direction.X > UE_SMALL_NUMBER)
            {
                const double Distance = (Center.X - Origin.X) / Direction.X;
                const FVector Offset = Origin + Direction * Distance - Center;
                bHit = Distance > 0 && Distance < 560 && FMath::Abs(Offset.Y) <= 41 && FMath::Abs(Offset.Z) <= 16.5;
            }
            Label->SetTextRenderColor(bHit ? FColor(255, 196, 68) : FColor::White);
            if (bHit)
            {
                FocusedView = Index + 1;
                bAimingRideEntrance = false;
            }
        }
    }
    else if (SelectedView == 2 && bEffectVisible)
    {
        Best = 0.999;
        for (int32 Index = 0; Index < ConstellationNodes.Num(); ++Index)
        {
            const double Score = (ConstellationNodes[Index] - Origin).GetSafeNormal() | Direction;
            if (Score > Best)
            {
                Best = Score;
                FocusedStar = Index;
            }
        }
    }
}

bool AOutdoorParkMode::HitsRideEntrance(const UTextRenderComponent* Label, FVector Origin, FVector Direction) const
{
    return Label && FVector::DistSquared(Origin, Label->GetComponentLocation()) <= FMath::Square(530.0)
        && HitsControl(Label, Origin, Direction, 198, 58);
}

void AOutdoorParkMode::ConfirmTouch(ETouchIndex::Type Finger, FVector Position)
{
    if (bEmulator && Finger == ETouchIndex::Touch1)
    {
        TouchAim = FVector2D(Position);
        Confirm();
        TouchAim.Reset();
    }
}

void AOutdoorParkMode::Confirm()
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (CaptureDirectory.IsEmpty() && Now - LastConfirmTime < 0.12)
    {
        return;
    }
    LastConfirmTime = Now;
    UpdateAim();
    if (bAimingReturn || bAimingParkEntrance || bAimingParadeEntry || bAimingEastLakeEntry || bAimingTheatreEntry
        || bAimingFountainWalk || bAimingParadeTheatre || bAimingParadeFloats || FocusedView != INDEX_NONE)
    {
        PlayParkConfirmation();
    }
    if (bAimingReturn)
    {
        GoBack();
    }
    else if (bAimingParkEntrance)
    {
        EnterParkWalk(OutdoorParkLayout::EntryArrival,0);
    }
    else if (bAimingFountainWalk)
    {
        const FVector Approach = OutdoorParkLayout::PlazaFountainApproach;
        EnterParkWalk(Approach,(-Approach).Rotation().Yaw);
    }
    else if (bAimingParadeEntry)
    {
        EnterParkWalk(OutdoorParkLayout::ParadePoint(96),-90);
    }
    else if (bAimingEastLakeEntry)
    {
        const FVector Ground = OutdoorParkLayout::EastLakeTowerPath[4];
        EnterParkWalk(Ground,(OutdoorParkLayout::EastLakeCenter-Ground).Rotation().Yaw);
    }
    else if (bAimingTheatreEntry)
    {
        const int32 Stage = OutdoorParkLayout::ParadeTheatreSection;
        const FVector Plaza = OutdoorParkLayout::ParadePoint(Stage);
        const FVector Along = (OutdoorParkLayout::ParadePoint(Stage+1)-OutdoorParkLayout::ParadePoint(Stage-1)).GetSafeNormal2D();
        const FVector Out = FVector::CrossProduct(Along,FVector::UpVector);
        EnterParkWalk(Plaza+Out*655-Along*535,Out.Rotation().Yaw);
    }
    else if (bAimingParadeTheatre)
    {
        StartParadeTheatre();
    }
    else if (bAimingParadeFloats)
    {
        StartParadeFloats();
    }
    else if (bAimingFlumeBoard)
    {
        if (SelectedView == 0)
        {
            WalkupRide = 3;
            WalkupReturnPose = ViewCamera->GetActorTransform();
            SetView(3);
        }
        StartFlume(true);
    }
    else if (bAimingBumperBoard && BumperCar)
    {
        if (SelectedView == 0)
        {
            WalkupRide = 4;
            WalkupReturnPose = ViewCamera->GetActorTransform();
            SetView(4);
        }
        StartBumperDrive();
    }
    else if (CarouselBoardDeck != INDEX_NONE)
    {
        const int32 Horse = CarouselBoardDeck == 0 ? CarouselLowerHorse : CarouselUpperHorse;
        if (SelectedView == 0)
        {
            WalkupRide = 5;
            WalkupReturnPose = ViewCamera->GetActorTransform();
            SetView(5);
        }
        StartCarousel(Horse);
    }
    else if (FocusedView != INDEX_NONE)
    {
        if (bAimingRideEntrance)
        {
            WalkupRide = FocusedView;
            WalkupReturnPose = ViewCamera->GetActorTransform();
        }
        SetView(FocusedView);
        if (WalkupRide == 2)
        {
            StartFerrisRide();
        }
        else if (WalkupRide == 3)
        {
            StartFlume(false);
        }
        else if (WalkupRide == 6)
        {
            StartFlightChairs();
        }
        else if (WalkupRide == 7 || WalkupRide == 8)
        {
            StartSwingRide();
        }
        else if (WalkupRide == 9)
        {
            StartTower();
        }
    }
    else if (SelectedView == 7 || SelectedView == 8)
    {
        ConfirmSwingRide();
    }
    else if (SelectedView == 1)
    {
        if (bAimSwingBoard && !bCoasterActive)
        {
            if (bCoasterSeated)
            {
                StartCoaster();
            }
            else
            {
                SeatCoaster();
            }
        }
        else if (bCoasterActive && !bEffectVisible && CoasterDistance > CoasterDistances.Last()*.10
            && CoasterDistance < CoasterDistances.Last()-CoasterBrakeDistance)
        {
            ToggleEffect();
            if (RideHint)
            {
                RideHint->SetText(FText::FromString(TEXT("星轨已点亮")));
            }
        }
    }
    else if (SelectedView == 2)
    {
        if (bAimSwingBoard && FerrisTime < 0)
        {
            StartFerrisRide();
        }
        else if (FocusedStar != INDEX_NONE)
        {
            ConnectStar(FocusedStar);
        }
    }
    else if (SelectedView == 3)
    {
        if (bAimSwingBoard && FlumeTime < 0)
        {
            StartFlume(false);
        }
    }
    else if (SelectedView == 4)
    {
        if (bAimSwingBoard && !bBumperDriving && BumperCar)
        {
            StartBumperDrive();
        }
    }
    else if (SelectedView == 5)
    {
        if (bAimSwingBoard && CarouselTime < 0)
        {
            StartCarousel();
        }
    }
    else if (SelectedView == 6)
    {
        if (bAimSwingBoard && ChairTime < 0)
        {
            StartFlightChairs();
        }
    }
    else if (SelectedView == 9)
    {
        if (bAimSwingBoard && TowerTime < 0)
        {
            StartTower();
        }
        else if (bAimSwingBoard && CanReleaseTower())
        {
            UpdateTower(float(OutdoorParkLayout::DropTowerReleaseTime-TowerTime)+.001f);
        }
    }
    else if (SelectedView != 0)
    {
        ToggleEffect();
    }
}

void AOutdoorParkMode::GoBack()
{
    if (bFlumeDocked)
    {
        SetView(0);
        EnterParkWalk(FlumeDockLanding,180);
        return;
    }
    if (SelectedView == 0 && bAwayFromParkDirectory)
    {
        SetView(0);
        return;
    }
    if (ActiveSwing != INDEX_NONE || bCoasterSeated || FerrisTime >= 0 || bBumperDriving || bFlightChairSeated
        || bFlumeRiding || (CarouselMountedHorse != INDEX_NONE && WalkupRide != SelectedView) || TowerTime >= 0)
    {
        SetView(SelectedView);
    }
    else if (SelectedView == WalkupRide)
    {
        FTransform Destination = WalkupReturnPose;
        if (bFerrisWalkupBoarded)
        {
            const FVector Exit = FVector(FerrisHub.X, FerrisHub.Y, Destination.GetLocation().Z)
                + OutdoorParkLayout::FerrisExitPath[0];
            Destination = FTransform(FRotator(0,180,0), Exit);
        }
        else if (bBumperWalkupDriven)
        {
            const FVector Ground(BumperCenter.X,BumperCenter.Y,Destination.GetLocation().Z);
            Destination = FTransform(FRotator(0,180,0),Ground + OutdoorParkLayout::BumperExitPath[0]);
        }
        else if (bPirateWalkupCompleted)
        {
            const auto& Exit = OutdoorParkLayout::PirateExitPath;
            const FVector Ground(Exit[0].X,Exit[0].Y,Destination.GetLocation().Z);
            Destination = FTransform((Exit[1]-Exit[0]).Rotation(),Ground);
        }
        SetView(0);
        ViewCamera->SetActorTransform(Destination);
        bAwayFromParkDirectory = true;
        if (ReturnLabel)
        {
            ReturnLabel->SetText(FText::FromString(TEXT("回广场")));
            PositionRideControls();
        }
    }
    else if (SelectedView != 0)
    {
        SetView(0);
    }
    else
    {
        UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Maps/Workshop")));
    }
}

void AOutdoorParkMode::ApplySwingPose(int32 Ride, double Angle, double SpinAngle)
{
    const FSwingRide& Rig = SwingRides[Ride];
    const FQuat Swing(FVector::ForwardVector, FMath::DegreesToRadians(Angle));
    const FQuat Spin(FVector::UpVector, FMath::DegreesToRadians(SpinAngle));
    TSet<UInstancedStaticMeshComponent*> Changed;
    const int32 RestraintCount = Ride == 1 ? PendulumRestraints.Num() : 0;
    int32 RestraintIndex = 0;
    for (int32 Index = 0; Index < Rig.Parts.Num(); ++Index)
    {
        const FRidePart& Part = Rig.Parts[Index];
        FTransform Pose = Part.Rest;
        if (RestraintIndex < RestraintCount)
        {
            const FRideRestraint& Bar = PendulumRestraints[RestraintIndex];
            if (Index >= Bar.FirstPart && Index < Bar.EndPart)
            {
                const FQuat Raise(Bar.Axis,FMath::DegreesToRadians(-PendulumRestraintAngle));
                Pose.SetLocation(Bar.Hinge+Raise.RotateVector(Pose.GetLocation()-Bar.Hinge));
                Pose.SetRotation(Raise*Pose.GetRotation());
                if (Index+1 == Bar.EndPart)
                {
                    ++RestraintIndex;
                }
            }
        }
        if (Index >= Rig.FirstGondolaPart)
        {
            Pose.SetLocation(Rig.GondolaCenter + Spin.RotateVector(Pose.GetLocation() - Rig.GondolaCenter));
            Pose.SetRotation(Spin * Pose.GetRotation());
        }
        Pose.SetLocation(Rig.Pivot + Swing.RotateVector(Pose.GetLocation() - Rig.Pivot));
        Pose.SetRotation(Swing * Pose.GetRotation());
        Part.Mesh->UpdateInstanceTransform(Part.Instance, Pose, false, false, true);
        Changed.Add(Part.Mesh);
    }
    for (UInstancedStaticMeshComponent* Mesh : Changed)
    {
        Mesh->MarkRenderStateDirty();
    }
    if (Ride == 0 && PirateHull)
    {
        PirateHull->SetRelativeLocationAndRotation(Rig.Pivot - Swing.RotateVector(Rig.Pivot), Swing);
    }
}

void AOutdoorParkMode::StartSwingRide()
{
    ActiveSwing = SelectedView - 7;
    SwingElapsed = 0;
    SwingAudioSource = ParkRoot->GetComponentTransform().TransformPosition(SwingRides[ActiveSwing].GondolaCenter);
    SwingAudioSpeed = 0;
    SwingScore = 0;
    LastSwingGate = INDEX_NONE;
    if (!SwingTarget)
    {
        SwingTarget = NewObject<UProceduralMeshComponent>(this);
        SwingTarget->SetupAttachment(ParkRoot);
        SwingTarget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        SwingTarget->SetCastShadow(false);
        const auto MakeArcSections = [this](int32 Section, double Depth, double Border)
        {
            TArray<FVector> Points;
            TArray<int32> Triangles;
            constexpr int32 ArcSteps = 5;
            for (int32 Quadrant = 0; Quadrant < 4; ++Quadrant)
            {
                const int32 Start = Points.Num();
                for (int32 Step = 0; Step <= ArcSteps; ++Step)
                {
                    const double Mark = FMath::Lerp(23.0-Border*5,67.0+Border*5,double(Step)/ArcSteps);
                    const double Angle = FMath::DegreesToRadians(Quadrant*90.0+Mark);
                    const FVector Ray(0,FMath::Cos(Angle),FMath::Sin(Angle));
                    const FVector Offset(Depth,0,0);
                    Points.Append({Offset+Ray*(10.25-Border),Offset+Ray*(12.1+Border)});
                    if (Step > 0)
                    {
                        const int32 A = Start+(Step-1)*2;
                        Triangles.Append({A,A+1,A+2,A+1,A+3,A+2});
                    }
                }
            }
            if (Border > 0)
            {
                const int32 Start = Points.Num();
                Points.Append({{Depth,0,6.8},{Depth,4.9,0},{Depth,0,-6.8},{Depth,-4.9,0}});
                Triangles.Append({Start,Start+2,Start+1,Start,Start+3,Start+2});
            }
            SwingTarget->CreateMeshSection_LinearColor(Section,Points,Triangles,{},{},{},{},false);
        };
        MakeArcSections(0,0,0);
        SwingTarget->CreateMeshSection_LinearColor(1,
            {{0,0,5.5},{0,3.8,0},{0,0,-5.5},{0,-3.8,0}},{0,2,1,0,3,2},{},{},{},{},false);
        MakeArcSections(2,.3,.72);
        if (LightSurface)
        {
            auto* Outline = UMaterialInstanceDynamic::Create(LightSurface,SwingTarget);
            Outline->SetVectorParameterValue(TEXT("Tint"),SwingTargetIdle);
            SwingTarget->SetMaterial(0,Outline);
            auto* Center = UMaterialInstanceDynamic::Create(LightSurface,SwingTarget);
            Center->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.66f,.98f,1.04f));
            SwingTarget->SetMaterial(1,Center);
            auto* Border = UMaterialInstanceDynamic::Create(LightSurface,SwingTarget);
            Border->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.018f,.075f,.096f));
            SwingTarget->SetMaterial(2,Border);
        }
        SwingTarget->RegisterComponent();
    }
    UpdateSwingRide(0);
}

void AOutdoorParkMode::StopSwingRide()
{
    if (ActiveSwing != INDEX_NONE)
    {
        if (ActiveSwing == 0)
        {
            SetPirateLapBars(76);
        }
        else
        {
            SetPendulumRestraintAngle(74);
        }
        ApplySwingPose(ActiveSwing,0);
        ActiveSwing = INDEX_NONE;
    }
    SwingGate = INDEX_NONE;
    bSwingBraking = false;
    if (SwingTarget)
    {
        SwingTarget->SetVisibility(false);
    }
}

void AOutdoorParkMode::UpdateSwingRide(float DeltaSeconds)
{
    if (ActiveSwing == INDEX_NONE)
    {
        return;
    }
    const double Previous = SwingElapsed;
    SwingElapsed += DeltaSeconds;
    const double Period = ActiveSwing == 0 ? 7.2 : 8.4;
    if (SwingElapsed < 20 && FMath::FloorToInt((Previous+Period*.25)/(Period*.5))
        != FMath::FloorToInt((SwingElapsed+Period*.25)/(Period*.5)))
    {
        PlayParkCue(TEXT("ParkSwing"),SwingRides[ActiveSwing].Pivot,.68f,ActiveSwing == 0 ? 1.f : .83f);
    }
    const double Phase = SwingElapsed / Period;
    constexpr double ActiveSeconds = 20.0;
    constexpr double BrakeSeconds = 4.0;
    if (SwingElapsed >= ActiveSeconds + BrakeSeconds)
    {
        const int32 Result = SwingScore;
        if (ActiveSwing == 0)
        {
            PlayParkCue(TEXT("ParkPirateGangwayDeploy"),PirateGangwayDeployed[0],.72f);
            bPirateWalkupCompleted |= WalkupRide == 7;
        }
        SetView(SelectedView);
        if (RideHint)
        {
            RideHint->SetText(FText::FromString(FString::Printf(TEXT("收下 %d 道光 · 再玩一次"), Result)));
        }
        return;
    }
    bSwingBraking = SwingElapsed >= ActiveSeconds;
    const double Envelope = FMath::SmoothStep(0.0, 3.7, SwingElapsed)
        * (1.0 - FMath::SmoothStep(ActiveSeconds, ActiveSeconds + BrakeSeconds, SwingElapsed));
    const double Wave = FMath::Sin(Phase * UE_DOUBLE_TWO_PI);
    const double MaxAngle = ActiveSwing == 0 ? 25.0 : OutdoorParkLayout::GiantPendulumSwingAngle;
    const double Dispatch = FMath::SmoothStep(.88,1.18,SwingElapsed);
    const double Unlocked = 1-FMath::SmoothStep(0.0,.88,SwingElapsed);
    if (ActiveSwing == 0 && PirateLapBarAngle > 0)
    {
        SetPirateLapBars(76*Unlocked);
    }
    else if (ActiveSwing == 1 && PendulumRestraintAngle > 0)
    {
        SetPendulumRestraintAngle(74*Unlocked);
    }
    const double Angle = MaxAngle * Wave * Envelope * Dispatch;
    const double SpinAngle = ActiveSwing == 1
        ? 360*Dispatch*FMath::SmoothStep(0.0,ActiveSeconds+BrakeSeconds,SwingElapsed) : 0;
    ApplySwingPose(ActiveSwing, Angle, SpinAngle);
    const FSwingRide& Rig = SwingRides[ActiveSwing];
    const FQuat Swing(FVector::ForwardVector, FMath::DegreesToRadians(Angle));
    const FQuat Spin(FVector::UpVector, FMath::DegreesToRadians(SpinAngle));
    const FVector Gondola = Rig.Pivot + Swing.RotateVector(Rig.GondolaCenter - Rig.Pivot);
    const FVector Source = ParkRoot->GetComponentTransform().TransformPosition(Gondola);
    if (DeltaSeconds > UE_SMALL_NUMBER)
    {
        SwingAudioSpeed = FVector::Distance(Source,SwingAudioSource) / DeltaSeconds;
    }
    SwingAudioSource = Source;
    constexpr double GangwayStartsAt = .88*.48;
    if (ActiveSwing == 0 && Previous < GangwayStartsAt && SwingElapsed >= GangwayStartsAt)
    {
        PlayParkCue(TEXT("ParkPirateGangwayStow"),PirateGangwayDeployed[0],.64f);
    }
    if (Previous < .88 && SwingElapsed >= .88)
    {
        PlayParkCue(ActiveSwing == 0 ? TEXT("ParkPirateBar") : TEXT("ParkLatch"),Rig.SeatEye,.58f);
    }
    const FVector SeatEye = Rig.GondolaCenter + Spin.RotateVector(Rig.SeatEye - Rig.GondolaCenter);
    const FVector Eye = Rig.Pivot + Swing.RotateVector(SeatEye - Rig.Pivot);
    const FRotator Heading(0, ActiveSwing == 0 ? 90 : 180 + SpinAngle, 0);
    // Keep the horizon fixed. HMD tracking contributes the player's natural head movement.
    ViewCamera->SetActorLocationAndRotation(Eye - FVector(0,0,bWasXR ? 155 : 0), Heading);
    PositionRideControls();
    if (RideHint && ReturnLabel)
    {
        ReturnLabel->SetText(FText::FromString(TEXT("返回站台")));
        RideHint->SetText(FText::FromString(bSwingBraking
            ? FString::Printf(TEXT("本轮收光  %d"), SwingScore)
            : FString::Printf(TEXT("捏合收光  %d"), SwingScore)));
    }
    const int32 Gate = FMath::FloorToInt(Phase * 2.0);
    const bool bWindow = SwingElapsed > 1.1 && FMath::Abs(Wave) > (ActiveSwing == 0 ? 0.76 : 0.85);
    SwingGate = !bSwingBraking && bWindow && Gate != LastSwingGate ? Gate : INDEX_NONE;
    SwingTarget->SetVisibility(SwingGate != INDEX_NONE);
    if (SwingGate != INDEX_NONE)
    {
        const double Side = ActiveSwing == 0 ? -1.0 : -FMath::Sign(Wave);
        SwingTarget->SetWorldLocationAndRotation(Eye+Heading.RotateVector(FVector(305,105*Side,47)),Heading);
    }
}

void AOutdoorParkMode::ConfirmSwingRide()
{
    if (ActiveSwing == INDEX_NONE)
    {
        if (bAimSwingBoard || !CaptureDirectory.IsEmpty())
        {
            StartSwingRide();
        }
        return;
    }
    if (bAimSwingTarget && SwingGate != INDEX_NONE)
    {
        LastSwingGate = SwingGate;
        SwingGate = INDEX_NONE;
        SwingTarget->SetVisibility(false);
        ++SwingScore;
        if (USoundBase* Chime = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Park/ParkSwingCollect.ParkSwingCollect")))
        {
            UGameplayStatics::PlaySound2D(this,Chime,.65f,1.f+.065f*FMath::Min(SwingScore,5));
            if (!CaptureDirectory.IsEmpty())
            {
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARK SOUND CUE ParkSwingCollect"));
            }
        }
    }
}

void AOutdoorParkMode::ToggleEffect()
{
    bEffectVisible = !bEffectVisible;
    for (const auto& Entry : Batches)
    {
        if (Entry.Key >= XRLayer)
        {
            const int32 District = (Entry.Key - XRLayer) / DistrictBatchSize;
            Entry.Value->SetVisibility(bEffectVisible && District == SelectedView);
        }
    }
}

void AOutdoorParkMode::ResetConstellation()
{
    ConnectedStars.Reset();
    for (UStaticMeshComponent* Line : ConstellationLines)
    {
        Line->DestroyComponent();
    }
    ConstellationLines.Reset();
}

void AOutdoorParkMode::ConnectStar(int32 Star)
{
    if (!ConstellationNodes.IsValidIndex(Star) || ConnectedStars.Contains(Star))
    {
        return;
    }
    const auto Link = [this](int32 A, int32 B)
    {
        const FVector From = ConstellationNodes[A];
        const FVector To = ConstellationNodes[B];
        auto* Line = NewObject<UStaticMeshComponent>(this);
        Line->SetupAttachment(ParkRoot);
        Line->SetStaticMesh(Forms[int32(EForm::Cube)]);
        Line->SetRelativeLocationAndRotation((From + To) / 2, (To - From).Rotation());
        Line->SetRelativeScale3D(FVector((To - From).Size(), 7, 7) / 100.0);
        Line->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Line->SetCastShadow(false);
        if (LightSurface)
        {
            auto* Tint = UMaterialInstanceDynamic::Create(LightSurface, Line);
            Tint->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.85f, 0.58f, 0.18f));
            Line->SetMaterial(0, Tint);
        }
        Line->RegisterComponent();
        ConstellationLines.Add(Line);
    };
    if (ConnectedStars.Num())
    {
        Link(ConnectedStars.Last(), Star);
    }
    ConnectedStars.Add(Star);
    const bool bComplete = ConnectedStars.Num() == ConstellationNodes.Num();
    if (bComplete)
    {
        Link(Star, ConnectedStars[0]);
        FerrisTime = FMath::Max(FerrisTime, FerrisRiseSeconds + FerrisSummitSeconds - 3.5);
    }
    if (RideHint)
    {
        RideHint->SetText(FText::FromString(bComplete ? TEXT("星光连线完成")
            : FString::Printf(TEXT("捏合连星  %d / 3"), ConnectedStars.Num())));
    }
    if (USoundBase* Bell = LoadObject<USoundBase>(nullptr, bComplete ? TEXT("/Game/Audio/Clear.Clear") : TEXT("/Game/Audio/Bell.Bell")))
    {
        UGameplayStatics::PlaySound2D(this, Bell, 0.72f, 1.0f + 0.12f * ConnectedStars.Num());
    }
}

void AOutdoorParkMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC || !ViewCamera)
    {
        return;
    }
    if (PC->GetViewTarget() != ViewCamera)
    {
        PC->SetViewTarget(ViewCamera);
        PC->bShowMouseCursor = !UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled();
        EnableInput(PC);
        const FKey Keys[] = {EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four,
            EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Keys); ++Index)
        {
            FInputKeyBinding Binding(FInputChord(Keys[Index]), IE_Pressed);
            Binding.KeyDelegate.GetDelegateForManualSet().BindLambda([this, Index] { SetView(Index); });
            InputComponent->KeyBindings.Add(MoveTemp(Binding));
        }
        if (auto* Enhanced = Cast<UEnhancedInputComponent>(InputComponent))
        {
            for (const TCHAR* Name : {TEXT("HandConfirmToy"), TEXT("GrabToy")})
            {
                const FString Path = FString::Printf(TEXT("/Game/Input/IA_%s.IA_%s"), Name, Name);
                if (const auto* Action = LoadObject<UInputAction>(nullptr, *Path))
                {
                    Enhanced->BindAction(Action, ETriggerEvent::Started, this, &AOutdoorParkMode::Confirm);
                }
            }
        }
        InputComponent->BindKey(EKeys::Gamepad_FaceButton_Bottom, IE_Pressed, this, &AOutdoorParkMode::Confirm);
        InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AOutdoorParkMode::Confirm);
        InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AOutdoorParkMode::Confirm);
        InputComponent->BindTouch(IE_Pressed, this, &AOutdoorParkMode::ConfirmTouch);
        InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AOutdoorParkMode::GoBack);
    }
    const bool bXR = UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled();
    if (bXR != bWasXR)
    {
        bWasXR = bXR;
        PC->bShowMouseCursor = !bXR;
        SetView(SelectedView);
#if PLATFORM_ANDROID
        const FString Permission = TEXT("com.picovr.permission.EYE_TRACKING");
        if (bXR && !UAndroidPermissionFunctionLibrary::CheckPermission(Permission))
        {
            UAndroidPermissionFunctionLibrary::AcquirePermissions({Permission});
        }
#endif
    }
    UpdateParkWalking(PC, DeltaSeconds);
    UpdateRideControls(PC,DeltaSeconds);
    const bool bConfirmPinch = UpdateParkHands();
    UpdateAim();
    if (bConfirmPinch)
    {
        Confirm();
    }
    if (bEmulator && bWasXR && bHeadAimOnly)
    {
        FVector Eye;
        // Aim only arms from a player's head motion, even inside a moving ride.
        FRotator TrackedHead;
        UHeadMountedDisplayFunctionLibrary::GetOrientationAndPosition(TrackedHead,Eye);
        const FVector Direction = TrackedHead.Vector();
        if (InitialHeadDirection.IsNearlyZero())
        {
            InitialHeadDirection = Direction;
        }
        bHeadAimArmed |= (InitialHeadDirection | Direction) < 0.998;
        // A neutral simulator head pose can point directly at a ride tile after opening the directory.
        const bool bNeutralDirectoryAim = SelectedView == 0 && !bAwayFromParkDirectory
            && FocusedView != INDEX_NONE && !bAimingRideEntrance
            && (Direction | FVector::ForwardVector) >= FMath::Cos(FMath::DegreesToRadians(3.0));
        const int32 Target = bAimingReturn ? 0 : FocusedView != INDEX_NONE && !bNeutralDirectoryAim ? FocusedView
            : FocusedStar != INDEX_NONE ? 10 + FocusedStar : bAimSwingBoard ? 20
            : bAimingFlumeBoard ? 21 : bAimingBumperBoard ? 22
            : CarouselBoardDeck != INDEX_NONE ? 23 + CarouselBoardDeck : bAimingParadeEntry ? 25
            : bAimingParadeTheatre ? 26 : bAimingEastLakeEntry ? 27 : bAimingParadeFloats ? 28
            : bAimingTheatreEntry ? 29 : bAimSwingTarget ? SwingDwellTarget
            : bAimingParkEntrance ? EntryDwellTarget
            : bAimingFountainWalk ? FountainWalkDwellTarget : INDEX_NONE;
        if (Target != DwellTarget)
        {
            TargetSeconds = 0;
            DwellTarget = Target;
        }
        if (bHeadAimArmed && Target != INDEX_NONE)
        {
            TargetSeconds += FMath::Min(DeltaSeconds, 0.1f);
            // The light is visible only around a swing peak.
            if (TargetSeconds >= (Target == SwingDwellTarget ? .45f : 1.2f))
            {
                Confirm();
                bHeadAimArmed = false;
                InitialHeadDirection = FVector::ZeroVector;
                TargetSeconds = 0;
            }
        }
    }
    else
    {
        TargetSeconds = 0;
    }
    if (ParadeTheatreTime >= 0)
    {
        UpdateParadeTheatre(DeltaSeconds);
    }
    UpdateParadeFloats(DeltaSeconds);
    UpdateParadeLighting(DeltaSeconds);
    UpdateBumperCar(DeltaSeconds);
    UpdateFerrisWheel(DeltaSeconds);
    UpdateFlume(DeltaSeconds);
    UpdateFlightChairs(DeltaSeconds);
    UpdateCarousel(DeltaSeconds);
    UpdateTower(DeltaSeconds);
    UpdateSwingRide(DeltaSeconds);
    UpdateCoaster(DeltaSeconds);
    UpdateParkRideAudio(DeltaSeconds);
    UpdateEastLakeReflection(DeltaSeconds);
    if (!CaptureDirectory.IsEmpty() && GetWorld()->GetTimeSeconds() >= NextCaptureAt)
    {
#if WITH_EDITOR
        if (FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureCoasterLandscape")))
        {
            const double Fractions[] = {.095,.295,.486,.614,.796,.831,.941};
            if (CaptureIndex >= UE_ARRAY_COUNT(Fractions))
            {
                FPlatformMisc::RequestExit(false);
                return;
            }
            if (!bCoasterActive)
            {
                SetView(1);
                SeatCoaster();
                StartCoaster();
                SetCoasterGateAngle(0);
                SetCoasterRestraintAngle(0);
            }
            CoasterDistance = CoasterDistances.Last()*Fractions[CaptureIndex];
            UpdateCoaster(0);
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE COASTER LANDSCAPE %d %s"),CaptureIndex,
                *ViewCamera->GetActorLocation().ToCompactString());
            const FString Path = CaptureDirectory / FString::Printf(TEXT("course-%02d.png"),CaptureIndex++);
            FScreenshotRequest::RequestScreenshot(Path,false,false);
            NextCaptureAt = GetWorld()->GetTimeSeconds()+.7;
            return;
        }
#endif
        if (FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureFlumeSplash")))
        {
            constexpr float Phases[] = {.12f,.30f,.58f,1.02f,2.25f};
            if (CaptureIndex >= UE_ARRAY_COUNT(Phases))
            {
                FPlatformMisc::RequestExit(false);
                return;
            }
            SetView(3);
            StartFlume(true);
            const float Impact = Phases[CaptureIndex];
            UpdateFlume(float(FlumeCruiseSeconds+FlumeLiftSeconds+FlumeTurnSeconds+FlumeDropSeconds)+Impact);
            FollowFlumeBoat(0);
            PositionFlumeSpray(Impact);
            const FString Path = CaptureDirectory / FString::Printf(TEXT("splash-%d.png"),CaptureIndex++);
            FScreenshotRequest::RequestScreenshot(Path,false,false);
            NextCaptureAt = GetWorld()->GetTimeSeconds()+.65;
            return;
        }
        if (FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureFlumeDock")))
        {
            if (CaptureIndex >= 4)
            {
                FPlatformMisc::RequestExit(false);
                return;
            }
            SetView(3);
            if (CaptureIndex < 2)
            {
                if (CaptureIndex == 1)
                {
                    StartFlume(true);
                    UpdateFlume(float(FlumeDepartureSeconds*.75));
                }
                const FVector Focus = FlumeGangway->GetComponentLocation()+FVector(35,20,16);
                const FVector Eye = FlumeGangway->GetComponentLocation()+FVector(-188,-130,121);
                ViewCamera->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
            }
            else
            {
                StartFlume(true);
                UpdateFlume(float(FlumeCruiseSeconds+FlumeLiftSeconds+FlumeTurnSeconds+FlumeDropSeconds
                    +FlumeReturnSeconds+FlumeDockingSeconds+.1));
                if (CaptureIndex == 3)
                {
                    GoBack();
                }
            }
            const FString Path = CaptureDirectory / FString::Printf(TEXT("dock-%d.png"),CaptureIndex++);
            FScreenshotRequest::RequestScreenshot(Path,false,false);
            NextCaptureAt = GetWorld()->GetTimeSeconds()+.65;
            return;
        }
        if (FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureCoasterArrival")))
        {
            if (CaptureIndex >= 3)
            {
                FPlatformMisc::RequestExit(false);
                return;
            }
            SetView(1);
            SeatCoaster();
            StartCoaster();
            SetCoasterGateAngle(0);
            SetCoasterRestraintAngle(0);
            const double Length = CoasterDistances.Last();
            CoasterDistance = Length-(CaptureIndex == 0 ? 1550 : CaptureIndex == 1 ? 440 : .1);
            UpdateCoaster(CaptureIndex == 2 ? .1f : 0);
            if (CaptureIndex == 0)
            {
                const auto Frame = SampleCoaster(CoasterDistance+CoasterCars[UE_ARRAY_COUNT(CoasterCars)-1].StartDistance);
                const FVector Eye = Frame.TransformPosition(FVector(-80,-193,184));
                const FVector Focus = Frame.TransformPosition(FVector(370,0,24));
                ViewCamera->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
            }
            else if (CaptureIndex == 2)
            {
                UpdateCoaster(.7f);
                const FVector Target = CoasterDispatchSign->GetComponentLocation()-FVector(0,8,-5);
                const FVector Eye = Target+FVector(-292,-103,-97);
                ViewCamera->SetActorLocationAndRotation(Eye,(Target-Eye).Rotation());
            }
            const FString Path = CaptureDirectory / FString::Printf(TEXT("arrival-%d.png"),CaptureIndex++);
            FScreenshotRequest::RequestScreenshot(Path,false,false);
            NextCaptureAt = GetWorld()->GetTimeSeconds()+.5;
            return;
        }
        if (FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureCoasterDispatch")))
        {
            if (CaptureIndex >= 3)
            {
                FPlatformMisc::RequestExit(false);
                return;
            }
            if (CaptureIndex == 0)
            {
                SetView(1);
            }
            else if (CaptureIndex == 1)
            {
                SeatCoaster();
                StartCoaster();
                UpdateCoaster(.30f);
            }
            else
            {
                UpdateCoaster(2.5f);
            }
            const FVector Target = CoasterDispatchSign->GetComponentLocation()-FVector(0,40,2);
            const FVector Eye = Target+FVector(-296,-16,-58);
            ViewCamera->SetActorLocationAndRotation(Eye,(Target-Eye).Rotation());
            const FString Path = CaptureDirectory / FString::Printf(TEXT("dispatch-%d.png"),CaptureIndex++);
            FScreenshotRequest::RequestScreenshot(Path,false,false);
            NextCaptureAt = GetWorld()->GetTimeSeconds()+.4;
            return;
        }
        if (FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureFerrisStationDetail")))
        {
            const FVector Ground(FerrisHub.X,FerrisHub.Y,0);
            const FView Shots[] = {
                {Ground+FVector(-1375,-235,188),Ground+FVector(-120,-42,305)},
                {Ground+FVector(-815,-250,197),Ground+FVector(-143,6,206)},
                {Ground+FVector(-724,456,186),Ground+FVector(-192,192,172)},
                {Ground+FVector(-1140,85,210),Ground+FVector(-650,453,433)}
            };
            if (CaptureIndex >= UE_ARRAY_COUNT(Shots))
            {
                FPlatformMisc::RequestExit(false);
                return;
            }
            SetView(2);
            if (CaptureIndex == 2)
            {
                StartFerrisRide();
                UpdateFerrisWheel(1.5f);
            }
            const FView& Shot = Shots[CaptureIndex];
            ViewCamera->SetActorLocationAndRotation(Shot.Eye,(Shot.LookAt-Shot.Eye).Rotation());
            const FString Path = CaptureDirectory / FString::Printf(TEXT("station-%02d.png"),CaptureIndex++);
            FScreenshotRequest::RequestScreenshot(Path,false,false);
            NextCaptureAt = GetWorld()->GetTimeSeconds()+.7;
            return;
        }
        if (FParse::Param(FCommandLine::Get(),TEXT("ParkCapturePlazaWayfinding")))
        {
            const FView Scenes[] = {
                {OutdoorParkLayout::PlazaArrival+FVector(0,0,181),{-1680,-154,156}},
                {{-1480,-1150,181},{-1800,-2260,183}},
                {OutdoorParkLayout::PlazaFountainApproach+FVector(0,0,181),{80,0,125}},
                {{5890,1140,181},{6065,460,185}}
            };
            if (CaptureIndex >= UE_ARRAY_COUNT(Scenes))
            {
                FPlatformMisc::RequestExit(false);
                return;
            }
            SetView(0);
            const FView& View = Scenes[CaptureIndex];
            ViewCamera->SetActorLocationAndRotation(View.Eye,(View.LookAt-View.Eye).Rotation());
            const FString Path = CaptureDirectory / FString::Printf(TEXT("wayfinding-%02d.png"),CaptureIndex++);
            FScreenshotRequest::RequestScreenshot(Path,false,false);
            NextCaptureAt = GetWorld()->GetTimeSeconds()+.7;
            return;
        }
        if (FParse::Param(FCommandLine::Get(),TEXT("ParkCapturePlazaStone")))
        {
            const FView PlazaViews[] = {
                {{-1100,-790,194},{390,440,225}},
                {{-830,-215,182},{280,35,223}},
                {{-2320,140,181},{-850,-70,80}},
                {{1450,980,185},{1735,1420,18}},
                {{910,1200,181},{1200,1630,21}}
            };
            if (CaptureIndex >= UE_ARRAY_COUNT(PlazaViews))
            {
                FPlatformMisc::RequestExit(false);
                return;
            }
            SetView(0);
            const FView& View = PlazaViews[CaptureIndex];
            ViewCamera->SetActorLocationAndRotation(View.Eye,(View.LookAt-View.Eye).Rotation());
            const FString Path = CaptureDirectory / FString::Printf(TEXT("plaza-%02d.png"),CaptureIndex++);
            FScreenshotRequest::RequestScreenshot(Path,false,false);
            NextCaptureAt = GetWorld()->GetTimeSeconds()+.7;
            return;
        }
        if (FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureEastGardens")))
        {
            using namespace OutdoorParkLayout;
            const FVector Tower = DropTowerSeatEye+FVector(0,0,DropTowerHeight);
            const FView GardenViews[] = {
                {Tower,Tower+FVector(-1600,-120,-390)},
                {{4480,0,181},{6720,170,261}},
                {{6320,1580,181},{7820,2580,250}},
                {EastLakeTowerPath[5]+FVector(0,0,181),EastLakeTowerPath[2]+FVector(0,0,268)},
                {EastLakeBoardwalk[2]+FVector(0,5,181),EastLakeTowerPath[4]+FVector(0,-565,296)},
                {EastLakeTowerPath[1]+FVector(0,0,181),EastLakeTowerPath[2]+FVector(0,0,205)},
                {EastLakeTowerPath[4]+FVector(0,0,181),FVector(10400,2960,160)},
                {EastLakeBoardwalk[2]+FVector(-90,-102,181),FVector(10400,2960,114)}
            };
            if (CaptureIndex >= UE_ARRAY_COUNT(GardenViews))
            {
                FPlatformMisc::RequestExit(false);
                return;
            }
            const FView& View = GardenViews[CaptureIndex];
            if (!ViewCamera->GetActorLocation().Equals(View.Eye))
            {
                ViewCamera->SetActorLocationAndRotation(View.Eye,(View.LookAt-View.Eye).Rotation());
                NextCaptureAt = GetWorld()->GetTimeSeconds()+.65;
                return;
            }
            const FString Path = CaptureDirectory / FString::Printf(TEXT("east-%02d.png"),CaptureIndex++);
            FScreenshotRequest::RequestScreenshot(Path,false,false);
            NextCaptureAt = GetWorld()->GetTimeSeconds()+.3;
            return;
        }
        if (FParse::Param(FCommandLine::Get(),TEXT("ParkCapturePendulumScenery")))
        {
            const float SeatViews[] = {3.0f,6.7f,10.7f,14.8f,18.6f};
            if (CaptureIndex >= UE_ARRAY_COUNT(SeatViews))
            {
                FPlatformMisc::RequestExit(false);
                return;
            }
            SetView(8);
            StartSwingRide();
            UpdateSwingRide(SeatViews[CaptureIndex]);
            const FString Path = CaptureDirectory / FString::Printf(TEXT("seat-%02d.png"),CaptureIndex++);
            FScreenshotRequest::RequestScreenshot(Path,false,false);
            NextCaptureAt = GetWorld()->GetTimeSeconds()+.7;
            return;
        }
        if (FParse::Param(FCommandLine::Get(),TEXT("ParkCapturePirateFinish")))
        {
            using namespace OutdoorParkLayout;
            const FView Shots[] = {
                {Views[7].Eye-PirateGround,Views[7].LookAt-PirateGround},
                {{-592,-307,228},{-188,-270,215}},
                {{-521,366,238},{-150,361,236}},
                {{-472,-32,274},{-108,-7,185}},
                {PirateExitPath[0]-PirateGround+FVector(0,0,181),PirateExitPath[2]-PirateGround+FVector(0,0,43)},
                {PirateExitPath[2]-PirateGround+FVector(0,0,181),PirateExitPath[4]-PirateGround+FVector(0,0,74)}
            };
            if (CaptureIndex >= UE_ARRAY_COUNT(Shots))
            {
                FPlatformMisc::RequestExit(false);
                return;
            }
            SetView(7);
            const FView& Shot = Shots[CaptureIndex];
            ViewCamera->SetActorLocationAndRotation(PirateGround+Shot.Eye,(Shot.LookAt-Shot.Eye).Rotation());
            const FString Path = CaptureDirectory / FString::Printf(TEXT("pirate-%02d.png"),CaptureIndex++);
            FScreenshotRequest::RequestScreenshot(Path,false,false);
            NextCaptureAt = GetWorld()->GetTimeSeconds()+.7;
            return;
        }
        if (FParse::Param(FCommandLine::Get(),TEXT("ParkCapturePendulumStructure")))
        {
            const FView Details[] = {
                {{-3400,-1010,181},{-85,0,1315}},
                {{-1490,1125,181},{-1490,365,223}},
                {{-829,30,180},{-257,5,245}},
                {{-815,252,147},{-580,98,111}},
                {{-460,1140,182},{0,0,1140}}
            };
            if (CaptureIndex >= UE_ARRAY_COUNT(Details))
            {
                FPlatformMisc::RequestExit(false);
                return;
            }
            SetView(8);
            const FView& Detail = Details[CaptureIndex];
            const FVector Eye = OutdoorParkLayout::GiantPendulumGround + Detail.Eye;
            FVector Target = OutdoorParkLayout::GiantPendulumGround + Detail.LookAt;
            if (CaptureIndex == UE_ARRAY_COUNT(Details)-1)
            {
                constexpr double SwingAngle = 40;
                SetPendulumRestraintAngle(0);
                ApplySwingPose(1,SwingAngle,29);
                const auto& Ride = SwingRides[1];
                const FQuat Swing(FVector::ForwardVector,FMath::DegreesToRadians(SwingAngle));
                Target = Ride.Pivot + Swing.RotateVector(Ride.GondolaCenter-Ride.Pivot);
            }
            ViewCamera->SetActorLocationAndRotation(Eye,(Target-Eye).Rotation());
            const FString Path = CaptureDirectory / FString::Printf(TEXT("structure-%02d.png"),CaptureIndex++);
            FScreenshotRequest::RequestScreenshot(Path,false,false);
            NextCaptureAt = GetWorld()->GetTimeSeconds()+.7;
            return;
        }
        if (FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureTowerStructure")))
        {
            const FView Details[] = {
                {{-4200,-870,183},{0,0,2710}},
                {{-1500,-329,181},{-800,-360,251}},
                {{-1840,-895,4610},{0,0,5620}},
                {{-560,-442,945},{0,0,762}}
            };
            if (CaptureIndex >= UE_ARRAY_COUNT(Details))
            {
                FPlatformMisc::RequestExit(false);
                return;
            }
            SetView(9);
            if (CaptureIndex == UE_ARRAY_COUNT(Details)-1)
            {
                MoveTower(570,0);
            }
            const FView& Detail = Details[CaptureIndex];
            ViewCamera->SetActorLocationAndRotation(OutdoorParkLayout::DropTowerGround+Detail.Eye,
                (Detail.LookAt-Detail.Eye).Rotation());
            const FString Path = CaptureDirectory / FString::Printf(TEXT("tower-%02d.png"),CaptureIndex++);
            FScreenshotRequest::RequestScreenshot(Path,false,false);
            NextCaptureAt = GetWorld()->GetTimeSeconds()+.7;
            return;
        }
        if (FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureGardenVerges")))
        {
            const FView Verges[] = {
                {{3410,82,181},{5600,357,147}},
                {{6462,1070,181},{6450,2750,168}},
                {{-6100,2260,181},{-6590,540,143}},
                {{9130,-2065,181},{7890,-1270,163}}
            };
            if (CaptureIndex >= UE_ARRAY_COUNT(Verges))
            {
                FPlatformMisc::RequestExit(false);
                return;
            }
            SetView(0);
            const FView& Verge = Verges[CaptureIndex];
            ViewCamera->SetActorLocationAndRotation(Verge.Eye,(Verge.LookAt-Verge.Eye).Rotation());
            const FString Path = CaptureDirectory / FString::Printf(TEXT("verge-%02d.png"),CaptureIndex++);
            FScreenshotRequest::RequestScreenshot(Path,false,false);
            NextCaptureAt = GetWorld()->GetTimeSeconds()+.7;
            return;
        }
        const bool bCheckAudio = FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureAudio"));
        const auto CheckRideLoop = [this,bCheckAudio](const TCHAR* Name, FVector Source)
        {
            if (!bCheckAudio)
            {
                return;
            }
            UpdateParkRideAudio(.1f);
            if (!ParkRideLoop || !ParkRideLoop->IsPlaying() || !ParkRideLoopName
                || FCString::Strcmp(Name,ParkRideLoopName) != 0
                || !ParkRideLoop->GetComponentLocation().Equals(Source,.1))
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARK SOUND LOOP FAILED %s"),Name);
                FPlatformMisc::RequestExitWithStatus(false,1);
            }
        };
        const FView WalkwayViews[] = {
            {{-1100,-790,194}, {390,440,225}},
            {{-17150,-140,179}, {-12000,-250,195}},
            {{4400,4770,181}, {9000,5910,230}},
            {{5910,1650,181}, {7800,2690,245}},
            {{-15800,390,181}, {-14670,1550,189}},
            {{-10850,-564,181}, {-10450,-1590,194}},
            {{-830,-215,182}, {280,35,223}},
            {{-830,-215,182}, {280,35,223}},
            {FerrisHub + FVector(-1670,-610,181-FerrisHub.Z),
                FerrisHub + FVector(-135,0,348-FerrisHub.Z)},
            {{OutdoorParkLayout::EntryGateX-2260,-560,184}, {OutdoorParkLayout::EntryGateX,0,440}},
            {{OutdoorParkLayout::EntryGateX-2610,230,180}, {OutdoorParkLayout::EntryGateX,0,320}},
            {Views[1].Eye + FVector(-450,-610,0), Views[1].Eye + FVector(540,-280,50)},
            {Views[1].Eye, Views[1].Eye + FVector(910,131,-10)},
            {{2960,8103,181}, {4910,9630,224}},
            {{5760,8284,181}, {6800,10090,240}},
            {{8160,8400,181}, {9500,7410,370}},
            {FerrisHub + FVector(-2990,-666,181-FerrisHub.Z), FerrisHub + FVector(-1230,-185,668-FerrisHub.Z)},
            {FerrisHub + FVector(-2260,-847,181-FerrisHub.Z), FerrisHub + FVector(-1240,-600,220-FerrisHub.Z)},
            {Views[2].Eye, Views[2].LookAt},
            {FerrisHub + FVector(-1280,691,181-FerrisHub.Z), FerrisHub + FVector(-2270,570,287-FerrisHub.Z)},
            {{-13400,9740,181},{-15200,10020,165}},
            {{-16980,8900,181},{-17380,7060,195}},
            {{-15380,4420,181},{-13780,3770,225}},
            {{-12710,8860,181},{-11065,9200,380}},
            {{-12425,9190,181},{-10680,9150,720}},
            {{-10860,12139,181},{-8630,12410,310}},
            {{-5255,10130,187},{-5070,9550,215}},
            {{-10750,11270,181},{-8800,9695,682}},
            {{-8350,12100,4800},{-8500,10400,180}},
            {BumperCenter + FVector(-2160,-650,181), BumperCenter + FVector(-300,60,342)},
            {BumperCenter + FVector(-1560,-912,181), BumperCenter + FVector(-575,-320,277)},
            {BumperCenter + FVector(-1080,149,181), BumperCenter + FVector(400,-59,219)},
            {BumperCenter + FVector(-1040,728,181), BumperCenter + FVector(-1780,720,181)},
            {{-12271,1687,181},{-11655,-1145,218}},
            {{-10974,-3390,181},{-11334,-5874,223}},
            {{-13050,-7720,181},{-10170,-7360,745}},
            {{-11610,-7960,181},{-10230,-7370,740}},
            {{-10665,-6110,190},{-9970,-7220,650}},
            {{-7940,-8930,181},{-5230,-8940,215}},
            {{-3100,-8565,181},{-1100,-9000,490}},
            {{2630,-8915,181},{6400,-9750,785}},
        };
        const auto ParadeView = [](int32 Section, double Back, double Out)
        {
            const FVector Center = OutdoorParkLayout::ParadePoint(Section);
            const FVector Tangent = (OutdoorParkLayout::ParadePoint(Section+1)-Center).GetSafeNormal2D();
            const FVector Radial = FVector::CrossProduct(Tangent,FVector::UpVector);
            return FView{Center - Tangent*Back + FVector(0,0,181),
                Center + Radial*Out + FVector(0,0,340)};
        };
        const FVector TheatreRoadCenter = OutdoorParkLayout::ParadePoint(OutdoorParkLayout::ParadeTheatreSection);
        const FVector TheatreTangent = (OutdoorParkLayout::ParadePoint(OutdoorParkLayout::ParadeTheatreSection+1)
            -OutdoorParkLayout::ParadePoint(OutdoorParkLayout::ParadeTheatreSection-1)).GetSafeNormal2D();
        const FVector TheatreNormal = FVector::CrossProduct(TheatreTangent,FVector::UpVector);
        const FView ParadeViews[] = {
            {FVector(-25070,0,181),FVector(-19210,0,380)},
            {ParadeView(OutdoorParkLayout::ParadeTheatreSection,60,2020).Eye + FVector(-480,-355,0),ParadeView(OutdoorParkLayout::ParadeTheatreSection,60,2020).LookAt},
            ParadeView(OutdoorParkLayout::ParadeWaterGardenSection,1060,1360),
            ParadeView(120,1250,170),
            {FVector(-13590,16330,181),FVector(-13540,12130,700)},
            {FVector(22700,6890,181),FVector(15820,4590,490)},
            ParadeView(23,770,400),
            {OutdoorParkLayout::EastOverlookAccess[1]+FVector(0,0,181),
                OutdoorParkLayout::EastOverlookCenter+OutdoorParkLayout::EastOverlookHeading*225+FVector(0,0,240)},
            {OutdoorParkLayout::MarketPoint(280,-1900,181),OutdoorParkLayout::MarketPoint(1410,-130,317)},
            {OutdoorParkLayout::MarketPoint(985,-495,181),OutdoorParkLayout::MarketPoint(1500,230,312)},
            {OutdoorParkLayout::GiantPendulumGround+FVector(-1610,-955,181),
                OutdoorParkLayout::GiantPendulumGround+FVector(0,0,890)},
            {OutdoorParkLayout::GiantPendulumGround+FVector(-735,248,181),
                OutdoorParkLayout::GiantPendulumGround+FVector(-25,24,249)},
            {OutdoorParkLayout::ThrillPromenade[4]+FVector(0,0,181),OutdoorParkLayout::ThrillOverlookCenter+FVector(0,0,255)},
            {OutdoorParkLayout::ThrillOverlookCenter+OutdoorParkLayout::ThrillOverlookAlong*306+FVector(0,0,181),
                OutdoorParkLayout::GiantPendulumGround+FVector(0,0,450)},
            {OutdoorParkLayout::PirateWalkup[2]+FVector(0,0,181),FVector(6740,-10290,355)},
            {OutdoorParkLayout::DropTowerGround+FVector(-4690,-1650,181),
                OutdoorParkLayout::DropTowerGround+FVector(0,0,2210)},
            {OutdoorParkLayout::DropTowerWalkup[3]+FVector(0,0,181),
                OutdoorParkLayout::DropTowerGround+FVector(0,0,288)},
            {OutdoorParkLayout::EastLakeTowerPath[4]+FVector(0,0,181),
                OutdoorParkLayout::EastLakeCenter+FVector(0,140,240)},
            {OutdoorParkLayout::EastLakeBoardwalk[2]+FVector(-86,-98,181),
                OutdoorParkLayout::EastLakeCenter+FVector(590,750,240)},
            {OutdoorParkLayout::EastLakeWheelPath[3]+FVector(0,0,181),
                OutdoorParkLayout::EastLakeCenter+FVector(1050,-1410,650)},
            {OutdoorParkLayout::DropTowerSeatEye+FVector(0,0,OutdoorParkLayout::DropTowerHeight),
                OutdoorParkLayout::EastLakeCenter},
            {TheatreRoadCenter+TheatreNormal*658+TheatreTangent*635+FVector(0,0,181),
                TheatreRoadCenter-TheatreTangent*650+FVector(0,0,285)},
            {TheatreRoadCenter+TheatreNormal*624-TheatreTangent*740+FVector(0,0,181),
                TheatreRoadCenter+TheatreTangent*570+FVector(0,0,325)}
        };
        const bool bParadeCapture = FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureParade"));
        const int32 ExtraViews = bParadeCapture ? UE_ARRAY_COUNT(ParadeViews)
            : FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureWalkways")) ? UE_ARRAY_COUNT(WalkwayViews) : 0;
        if (CaptureIndex >= UE_ARRAY_COUNT(Views) && CaptureIndex < UE_ARRAY_COUNT(Views) + ExtraViews)
        {
            const FView& View = (bParadeCapture ? ParadeViews : WalkwayViews)[CaptureIndex - UE_ARRAY_COUNT(Views)];
            if (!ViewCamera->GetActorLocation().Equals(View.Eye))
            {
                ViewCamera->SetActorLocationAndRotation(View.Eye, (View.LookAt - View.Eye).Rotation());
                if (bParadeCapture && CaptureIndex == UE_ARRAY_COUNT(Views)+1)
                {
                    StartParadeTheatre();
                }
                const int32 FirstFloatView = UE_ARRAY_COUNT(Views)+UE_ARRAY_COUNT(ParadeViews)-2;
                if (bParadeCapture && CaptureIndex >= FirstFloatView)
                {
                    StartParadeFloats();
                    const int32 Stage = OutdoorParkLayout::ParadeTheatreSection;
                    const double NearStage = ParadeRouteDistances[Stage]-ParadeRouteDistances[Stage-7];
                    ParadeFloatProgress = NearStage+(CaptureIndex == FirstFloatView ? -360 : 540);
                    UpdateParadeFloats(0);
                    UpdateParadeLighting(5);
                }
                NextCaptureAt = GetWorld()->GetTimeSeconds() + 0.6;
                return;
            }
            const FString Path = CaptureDirectory / FString::Printf(TEXT("park-%02d.png"), CaptureIndex++);
            FScreenshotRequest::RequestScreenshot(Path, false, false);
            NextCaptureAt = GetWorld()->GetTimeSeconds() + 0.6;
            return;
        }
        if (CaptureIndex > 9)
        {
            FPlatformMisc::RequestExit(false);
            return;
        }
        if (CaptureIndex == 0)
        {
            if (bCheckAudio)
            {
                const FTransform Original = ViewCamera->GetActorTransform();
                ViewCamera->SetActorLocation(FVector(-2080,0,181));
                UpdateParkFountainAudio();
                const bool bStarted = ParkFountainLoop && ParkFountainLoop->IsPlaying();
                ViewCamera->SetActorTransform(Original);
                UpdateParkFountainAudio();
                if (!ParkAmbience->IsPlaying() || ParkAmbienceVolume <= 0)
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARK AMBIENCE AUDIO FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARK AMBIENCE AUDIO SMOKE PASSED"));
                if (!bStarted || ParkFountainLoop)
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARK FOUNTAIN AUDIO FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARK FOUNTAIN AUDIO SMOKE PASSED"));
            }
            CheckParkHandPreview();
            if (ReturnLabel && RideHint)
            {
                const bool bOriginalHint = bRideHintAvailable;
                SetRideHintAvailable(true);
                UpdateRideControlVisibility(true,false,3.0);
                const bool bHidden = !ReturnLabel->IsVisible() && !RideHint->IsVisible()
                    && !ReturnBacking->IsVisible() && !RideBacking->IsVisible();
                UpdateRideControlVisibility(true,true,0);
                const bool bRevealed = ReturnLabel->IsVisible() && RideHint->IsVisible();
                UpdateRideControlVisibility(true,false,2.0);
                TowerTime = OutdoorParkLayout::DropTowerLiftEnd+.1;
                UpdateRideControlVisibility(true,false,0);
                const bool bPromptOnly = RideHint->IsVisible() && !ReturnLabel->IsVisible();
                TowerTime = -1;
                UpdateRideControlVisibility(false,false,0);
                SetRideHintAvailable(bOriginalHint);
                if (!bHidden || !bRevealed || !bPromptOnly || !ReturnLabel->IsVisible())
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARK RIDE MENU VISIBILITY FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARK RIDE MENU VISIBILITY SMOKE PASSED"));
            }
            const FVector OnAvenue(-10800,0,181);
            const FVector Next = OnAvenue - FVector(8,0,0);
            const FVector Outside(-10800,900,181);
            const FVector Fringe(-10800,600,181);
            for (int32 Approach = 0; Approach < 16; ++Approach)
            {
                const double Angle = Approach*UE_DOUBLE_TWO_PI/16;
                const FVector Radial(FMath::Cos(Angle),FMath::Sin(Angle),0);
                const FVector InnerWalk = Radial*790+FVector(0,0,181);
                const FVector Pool = Radial*588+FVector(0,0,181);
                if (!ConstrainToParkFootpaths(InnerWalk+Radial*300,InnerWalk).Equals(InnerWalk,.01)
                    || ConstrainToParkFootpaths(InnerWalk,Pool).Size2D() < OutdoorParkLayout::FountainWalkRadius-.01)
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE FOUNTAIN APPROACH FAILED %d"),Approach);
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE FOUNTAIN RIM WALK PASSED: 16 approaches"));
            const FTransform BeforeFountainShortcut = ViewCamera->GetActorTransform();
            const FVector StartingEye = OutdoorParkLayout::PlazaArrival+FVector(0,0,181);
            const FVector Shortcut = FountainWalkLabel ? FountainWalkLabel->GetComponentLocation() : StartingEye;
            ViewCamera->SetActorLocationAndRotation(StartingEye,(Shortcut-StartingEye).Rotation());
            PC->PlayerCameraManager->UpdateCamera(0);
            FVector2D ShortcutPixel;
            if (!FountainWalkLabel || !PC->ProjectWorldLocationToScreen(Shortcut,ShortcutPixel))
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PLAZA FOUNTAIN SHORTCUT OFF SCREEN"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            TouchAim = ShortcutPixel;
            Confirm();
            TouchAim.Reset();
            const FVector Arrived = OutdoorParkLayout::PlazaFountainApproach+FVector(0,0,181);
            const FVector RimStep = Arrived-Arrived.GetSafeNormal2D()*94;
            const bool bFountainReached = SelectedView == 0 && bAwayFromParkDirectory
                && ViewCamera->GetActorLocation().Equals(Arrived,.1)
                && ConstrainToParkFootpaths(Arrived,RimStep).Equals(RimStep,.1);
            if (bFountainReached)
            {
                GoBack();
            }
            if (!bFountainReached || bAwayFromParkDirectory || SelectedView != 0)
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PLAZA FOUNTAIN SHORTCUT FAILED"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            ViewCamera->SetActorTransform(BeforeFountainShortcut);
            PC->PlayerCameraManager->UpdateCamera(0);
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PLAZA FOUNTAIN SHORTCUT AND RETURN PASSED"));
            const FVector GateLane(OutdoorParkLayout::EntryGateX-610,0,181);
            const FVector AcrossQueue = GateLane + FVector(0,660,0);
            const FVector WalkingIn = GateLane + FVector(28,0,0);
            if (!ConstrainToParkFootpaths(OnAvenue, Next).Equals(Next)
                || ConstrainToParkFootpaths(Fringe, Outside).Equals(Outside)
                || !ConstrainToParkFootpaths(GateLane, WalkingIn).Equals(WalkingIn)
                || ConstrainToParkFootpaths(GateLane, AcrossQueue).Equals(AcrossQueue)
                || ParkFootpaths.Num() < 265)
            {
                UE_LOG(LogTemp, Error, TEXT("CHILDLIKE PARK WALK NETWORK SMOKE FAILED"));
                FPlatformMisc::RequestExitWithStatus(false, 1);
                return;
            }
            const auto& Promenade = OutdoorParkLayout::CoasterPromenade;
            const FVector EyeHeight(0,0,181);
            FVector Previous = FVector(320,8210,0) + EyeHeight;
            const auto WalkTo = [&](FVector Destination)
            {
                const FVector Start = Previous;
                const int32 Steps = FMath::Max(1, FMath::CeilToInt(FVector::Distance(Start, Destination) / 12));
                for (int32 Step = 1; Step <= Steps; ++Step)
                {
                    const FVector Requested = FMath::Lerp(Start, Destination, double(Step) / Steps);
                    if (!ConstrainToParkFootpaths(Previous, Requested).Equals(Requested, .01))
                    {
                        UE_LOG(LogTemp, Error, TEXT("CHILDLIKE PARK ROUTE BLOCKED at %s"), *Requested.ToString());
                        return false;
                    }
                    Previous = Requested;
                }
                return true;
            };
            double Length = 0;
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Promenade); ++Index)
            {
                if (!WalkTo(Promenade[Index] + EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                if (Index > 0)
                {
                    Length += FVector::Distance(Promenade[Index-1], Promenade[Index]);
                }
            }
            const FVector PromenadeEnd = Previous;
            Previous = OutdoorParkLayout::EntryArrival+EyeHeight;
            if (!WalkTo(FVector(-18500,0,181)) || !WalkTo(FVector(-2020,0,181)))
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE MAIN GATE WALK FAILED"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            Previous = PromenadeEnd;
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE MAIN GATE TO PLAZA WALK PASSED"));
            const FVector BeyondRail(5720,8495,181);
            if (ConstrainToParkFootpaths(FVector(5720,8330,181), BeyondRail).Equals(BeyondRail))
            {
                UE_LOG(LogTemp, Error, TEXT("CHILDLIKE COASTER PROMENADE RAIL FAILED"));
                FPlatformMisc::RequestExitWithStatus(false, 1);
                return;
            }
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE COASTER PROMENADE WALK PASSED: %.1f meters"), Length/100);

            const FVector FerrisGround(FerrisHub.X,FerrisHub.Y,181);
            for (const FVector& Point : OutdoorParkLayout::FerrisEntryPath)
            {
                if (!WalkTo(FerrisGround + Point))
                {
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
            }
            const auto* FerrisSign = RideEntranceLabels[2].Get();
            const FVector FerrisRay = FerrisSign
                ? (FerrisSign->GetComponentLocation() - Previous).GetSafeNormal() : FVector::ZeroVector;
            const FVector QueueLane = FerrisGround + FVector(-1850,-847,0);
            const FVector OverFence = FerrisGround + FVector(-1850,-742,0);
            if (!HitsRideEntrance(FerrisSign, Previous, FerrisRay)
                || ConstrainToParkFootpaths(QueueLane, OverFence).Equals(OverFence))
            {
                UE_LOG(LogTemp, Error, TEXT("CHILDLIKE FERRIS FORECOURT ENTRY FAILED"));
                FPlatformMisc::RequestExitWithStatus(false, 1);
                return;
            }
            Previous = FerrisGround + OutdoorParkLayout::FerrisExitPath[0];
            for (const FVector& Point : OutdoorParkLayout::FerrisExitPath)
            {
                if (!WalkTo(FerrisGround + Point))
                {
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
            }
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE FERRIS FORECOURT WALK PASSED"));
            const auto& Woodland = OutdoorParkLayout::WoodlandTrail;
            Previous = Woodland[0] + EyeHeight;
            double WoodlandLength = 0;
            for (int32 Index = 1; Index < UE_ARRAY_COUNT(Woodland); ++Index)
            {
                if (!WalkTo(Woodland[Index] + EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                WoodlandLength += FVector::Distance(Woodland[Index-1], Woodland[Index]);
            }
            const auto* BumperEntrance = RideEntranceLabels[4].Get();
            const FVector BumperRay = BumperEntrance
                ? (BumperEntrance->GetComponentLocation() - Previous).GetSafeNormal() : FVector::ZeroVector;
            if (!HitsRideEntrance(BumperEntrance, Previous, BumperRay))
            {
                UE_LOG(LogTemp, Error, TEXT("CHILDLIKE WOODLAND TRAIL DESTINATION FAILED"));
                FPlatformMisc::RequestExitWithStatus(false, 1);
                return;
            }
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE WOODLAND TRAIL PASSED: %.1f meters"), WoodlandLength/100);
            const FVector BumperGround = BumperCenter + EyeHeight;
            for (const FVector& Point : OutdoorParkLayout::BumperEntryPath)
            {
                if (!WalkTo(BumperGround + Point))
                {
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
            }
            const auto* DriveSign = BumperBoardSign.Get();
            const FVector DriveRay = DriveSign
                ? (DriveSign->GetComponentLocation()-Previous).GetSafeNormal() : FVector::ZeroVector;
            if (!HitsRideEntrance(DriveSign,Previous,DriveRay))
            {
                UE_LOG(LogTemp, Error, TEXT("CHILDLIKE BUMPER QUEUE FAILED"));
                FPlatformMisc::RequestExitWithStatus(false, 1);
                return;
            }
            Previous = BumperGround + OutdoorParkLayout::BumperExitPath[0];
            for (const FVector& Point : OutdoorParkLayout::BumperExitPath)
            {
                if (!WalkTo(BumperGround + Point))
                {
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
            }
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE BUMPER QUEUE AND EXIT WALK PASSED"));
            const auto& Family = OutdoorParkLayout::FamilyPromenade;
            Previous = Family[0] + EyeHeight;
            double FamilyLength = 0;
            for (int32 Index = 1; Index < UE_ARRAY_COUNT(Family); ++Index)
            {
                if (!WalkTo(Family[Index] + EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                FamilyLength += FVector::Distance(Family[Index-1],Family[Index]);
            }
            const auto* CarouselEntrance = RideEntranceLabels[5].Get();
            const FVector CarouselRay = CarouselEntrance
                ? (CarouselEntrance->GetComponentLocation()-Previous).GetSafeNormal() : FVector::ZeroVector;
            if (!HitsRideEntrance(CarouselEntrance,Previous,CarouselRay))
            {
                UE_LOG(LogTemp, Error, TEXT("CHILDLIKE FAMILY PROMENADE DESTINATION FAILED"));
                FPlatformMisc::RequestExitWithStatus(false, 1);
                return;
            }
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE FAMILY PROMENADE PASSED: %.1f meters"),FamilyLength/100);
            const auto WalkAvenue = [&](TConstArrayView<FVector> Axis, FVector Destination)
            {
                double AvenueLength = 0;
                for (const FVector& Point : Axis)
                {
                    AvenueLength += FVector::Distance(Previous,Point+EyeHeight);
                    if (!WalkTo(Point+EyeHeight))
                    {
                        return 0.0;
                    }
                }
                return FVector::DistSquared2D(Previous,Destination) < 1 ? AvenueLength : 0.0;
            };
            const double GardenLength = WalkAvenue(OutdoorParkLayout::GardenAvenue,Views[6].Eye);
            const double ThrillLength = WalkAvenue(OutdoorParkLayout::ThrillAvenue,OutdoorParkLayout::PirateWalkup[0]);
            if (GardenLength < 8500 || ThrillLength < 9500)
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE OUTER AVENUE FAILED: %.1f, %.1f meters"),GardenLength/100,ThrillLength/100);
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE OUTER AVENUE PASSED: %.1f + %.1f meters"),GardenLength/100,ThrillLength/100);
            using namespace OutdoorParkLayout;
            Previous = FlightChairWalkup[0]+EyeHeight;
            for (const FVector& Point : FlightChairWalkup)
            {
                if (!WalkTo(Point+EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            const auto* FlightGate = RideEntranceLabels[6].Get();
            if (!FlightGate || !HitsRideEntrance(FlightGate,Previous,
                (FlightGate->GetComponentLocation()-Previous).GetSafeNormal()))
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE FLIGHT CHAIR WALK-UP BOARDING FAILED"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE FLIGHT CHAIR WALK-UP BOARDING PASSED"));
            Previous = FlightChairGardenLoop[0]+EyeHeight;
            double RestLoopLength = 0;
            for (const FVector& Point : FlightChairGardenLoop)
            {
                RestLoopLength += FVector::Distance(Previous,Point+EyeHeight);
                if (!WalkTo(Point+EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            Previous = FlightChairShelterPath[0]+EyeHeight;
            for (const FVector& Point : FlightChairShelterPath)
            {
                if (!WalkTo(Point+EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE FLIGHT CHAIR GARDEN AND SHELTER PASSED: %.1f meters"),RestLoopLength/100);
            Previous = EastGardenLink[0]+EyeHeight;
            double EastGardenLength = 0;
            for (const FVector& Point : EastGardenLink)
            {
                EastGardenLength += FVector::Distance(Previous,Point+EyeHeight);
                if (!WalkTo(Point+EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            if (!WalkTo(DropTowerWalkup[1]+EyeHeight))
            {
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE EAST GARDEN LINK PASSED: %.1f meters"),EastGardenLength/100);
            Previous = ParadePoint(0)+EyeHeight;
            double CircuitLength = 0;
            for (int32 Section = 1; Section <= ParadeSections; ++Section)
            {
                const FVector NextPoint = ParadePoint(Section)+EyeHeight;
                CircuitLength += FVector::Distance(Previous,NextPoint);
                if (!WalkTo(NextPoint))
                {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            const TConstArrayView<FVector> Connectors[] = {ParadeWestLink,ParadeNorthLink,ParadeEastLink,ParadeSouthLink};
            const FVector ToExisting[] = {{EntryGateX-2270,0,0},WoodlandTrail[4],CoasterPromenade[11],ThrillAvenue[10]};
            double ApproachLength = 0;
            for (int32 Route = 0; Route < UE_ARRAY_COUNT(Connectors); ++Route)
            {
                const auto Link = Connectors[Route];
                Previous = Link[0]+EyeHeight;
                for (const FVector& Point : Link)
                {
                    ApproachLength += FVector::Distance(Previous,Point+EyeHeight);
                    if (!WalkTo(Point+EyeHeight))
                    {
                        FPlatformMisc::RequestExitWithStatus(false,1);
                        return;
                    }
                }
                if (!WalkTo(ToExisting[Route]+EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            Previous = ParadeEastLink[2]+EyeHeight;
            for (const FVector& Point : EastOverlookAccess)
            {
                if (!WalkTo(Point+EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            if (!WalkTo(ParadeEastLink[4]+EyeHeight)
                || ConstrainToParkFootpaths(EastOverlookCenter+EastOverlookNormal*175+EyeHeight,
                    EastOverlookCenter+EastOverlookNormal*280+EyeHeight)
                    .Equals(EastOverlookCenter+EastOverlookNormal*280+EyeHeight))
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE EAST OVERLOOK WALK OR RAIL FAILED"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE EAST OVERLOOK WALK PASSED"));
            Previous = ParadeMarketPath[0]+EyeHeight;
            for (const FVector& Point : ParadeMarketPath)
            {
                if (!WalkTo(Point+EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            Previous = MarketPoint(930,0)+EyeHeight;
            const FVector Arcade = MarketPoint(1285,0)+EyeHeight;
            if (!WalkTo(Arcade) || !WalkTo(MarketPoint(1285,730)+EyeHeight)
                || ConstrainToParkFootpaths(Previous,MarketPoint(1675,730)+EyeHeight)
                    .Equals(MarketPoint(1675,730)+EyeHeight))
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARADE MARKET ACCESS FAILED"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARADE MARKET WALK PASSED"));
            Previous = ThrillPromenade[0]+EyeHeight;
            for (const FVector& Point : PirateWalkup)
            {
                if (!WalkTo(Point+EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            const auto* PirateGate = RideEntranceLabels[7].Get();
            const FVector PirateRay = PirateGate
                ? (PirateGate->GetComponentLocation()-Previous).GetSafeNormal() : FVector::ZeroVector;
            if (!Views[7].Eye.Equals(Previous,.01) || !HitsRideEntrance(PirateGate,Previous,PirateRay))
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PIRATE WALK-UP BOARDING FAILED"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            const FTransform BeforePirateWalkup = ViewCamera->GetActorTransform();
            ViewCamera->SetActorLocationAndRotation(Previous,PirateRay.Rotation());
            PC->PlayerCameraManager->UpdateCamera(0);
            FVector2D PirateBoardPixel;
            if (!PC->ProjectWorldLocationToScreen(PirateGate->GetComponentLocation(),PirateBoardPixel))
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PIRATE WALK-UP SIGN OFF SCREEN"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            TouchAim = PirateBoardPixel;
            Confirm();
            TouchAim.Reset();
            if (SelectedView != 7 || ActiveSwing != 0 || WalkupRide != 7)
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PIRATE WALK-UP SIGN DID NOT BOARD"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            UpdateSwingRide(24.f);
            GoBack();
            const FVector ExitEye = PirateExitPath[0]+EyeHeight;
            if (SelectedView != 0 || ActiveSwing != INDEX_NONE || !bAwayFromParkDirectory
                || !ViewCamera->GetActorLocation().Equals(ExitEye,.05))
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PIRATE NORTH EXIT FAILED"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            Previous = ExitEye;
            for (const FVector& Point : PirateExitPath)
            {
                if (!WalkTo(Point+EyeHeight))
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PIRATE EXIT TO PROMENADE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PIRATE WALK-UP BOARDING AND NORTH EXIT PASSED"));
            SetView(0);
            ViewCamera->SetActorTransform(BeforePirateWalkup);
            Previous = ThrillPromenade[0]+EyeHeight;
            double ThrillPromenadeLength = 0;
            for (const FVector& Point : ThrillPromenade)
            {
                ThrillPromenadeLength += FVector::Dist2D(Previous,Point);
                if (!WalkTo(Point+EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            Previous = ThrillOverlookPath[0]+EyeHeight;
            for (const FVector& Point : ThrillOverlookPath)
            {
                if (!WalkTo(Point+EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            const FVector InsideRail = ThrillOverlookCenter+ThrillOverlookNormal*105+EyeHeight;
            const FVector BeyondDeck = ThrillOverlookCenter+ThrillOverlookNormal*296+EyeHeight;
            if (ConstrainToParkFootpaths(InsideRail,BeyondDeck).Equals(BeyondDeck))
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE THRILL OVERLOOK RAIL FAILED"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE THRILL PROMENADE WALK PASSED: %.1f meters; two ride entrances"),
                ThrillPromenadeLength/100);
            Previous = GiantPendulumQueue[0]+EyeHeight;
            for (const FVector& Point : GiantPendulumQueue)
            {
                if (!WalkTo(Point+EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            const auto* BoardingGate = RideEntranceLabels[8].Get();
            const FVector GateRay = BoardingGate
                ? (BoardingGate->GetComponentLocation()-Previous).GetSafeNormal() : FVector::ZeroVector;
            if (!HitsRideEntrance(BoardingGate,Previous,GateRay)
                || ConstrainToParkFootpaths(GiantPendulumGround+FVector(-1490,550,181),
                    GiantPendulumGround+FVector(-1336,550,181)).Equals(GiantPendulumGround+FVector(-1336,550,181)))
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PENDULUM QUEUE OR BOARDING FAILED"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PENDULUM WALK-UP BOARDING PASSED"));
            Previous = DropTowerWalkup[0]+EyeHeight;
            for (const FVector& Point : DropTowerWalkup)
            {
                if (!WalkTo(Point+EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            const auto* TowerGate = RideEntranceLabels[9].Get();
            const FVector TowerRay = TowerGate
                ? (TowerGate->GetComponentLocation()-Previous).GetSafeNormal() : FVector::ZeroVector;
            if (!HitsRideEntrance(TowerGate,Previous,TowerRay))
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE TOWER WALK-UP BOARDING FAILED"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE TOWER WALK-UP BOARDING PASSED"));
            Previous = FVector(7510,2445,181);
            double EastLakeLength = 0;
            for (const FVector& Point : EastLakeTowerPath)
            {
                EastLakeLength += FVector::Dist2D(Previous,Point);
                if (!WalkTo(Point+EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            if (!WalkTo(DropTowerWalkup[1]+EyeHeight))
            {
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            Previous = EastLakeWheelPath[0]+EyeHeight;
            for (const FVector& Point : EastLakeWheelPath)
            {
                EastLakeLength += FVector::Dist2D(Previous,Point);
                if (!WalkTo(Point+EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            for (int32 Index = 6; Index < UE_ARRAY_COUNT(ParadeEastLink); ++Index)
            {
                if (!WalkTo(ParadeEastLink[Index]+EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            Previous = EastLakeBoardwalk[0]+EyeHeight;
            for (const FVector& Point : EastLakeBoardwalk)
            {
                if (!WalkTo(Point+EyeHeight))
                {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            if (!WalkTo(EastLakeBoardwalk[2]+FVector(230,0,181))
                || ConstrainToParkFootpaths(Previous,Previous+FVector(0,182,0)).Equals(Previous+FVector(0,182,0)))
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE EAST LAKE DECK OR RAIL FAILED"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE EAST LAKE ACCESS PASSED: %.1f meters toward tower and wheel"),EastLakeLength/100);
            if (EastLakeReflection)
            {
                const FTransform Original = ViewCamera->GetActorTransform();
                const FVector ShoreEye = EastLakeBoardwalk[2]+EyeHeight;
                ViewCamera->SetActorLocationAndRotation(ShoreEye,(EastLakeCenter-ShoreEye).Rotation());
                UpdateEastLakeReflection(.2f);
                const bool bNearActive = EastLakeReflectionWeight > .95f && EastLakeCaptureCountdown > 0;
                ViewCamera->SetActorLocationAndRotation(ShoreEye,(-EastLakeCenter+ShoreEye).Rotation());
                UpdateEastLakeReflection(.2f);
                const bool bFacingAwayInactive = EastLakeReflectionWeight < .004f && EastLakeCaptureCountdown == 0;
                ViewCamera->SetActorLocationAndRotation(
                    ShoreEye+FVector(0,0,1200),(EastLakeCenter-ShoreEye).Rotation());
                UpdateEastLakeReflection(.2f);
                const bool bHighInactive = EastLakeReflectionWeight < .004f && EastLakeCaptureCountdown == 0;
                ViewCamera->SetActorTransform(Original);
                if (!bNearActive || !bFacingAwayInactive || !bHighInactive)
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE EAST LAKE REFLECTION CULL FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE EAST LAKE REFLECTION CULL PASSED"));
            }
            const FVector Roadside = ParadePoint(50)+EyeHeight;
            const FVector Along = (ParadePoint(51)-ParadePoint(49)).GetSafeNormal2D();
            const FVector Lawn = Roadside + FVector::CrossProduct(Along,FVector::UpVector)*610;
            if (CircuitLength < 155000 || ApproachLength < 45000
                || ConstrainToParkFootpaths(Roadside,Lawn).Equals(Lawn))
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARADE CIRCUIT FAILED: %.1f m, %.1f m"),
                    CircuitLength/100,ApproachLength/100);
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARADE CIRCUIT PASSED: %.1f m, four linked paths totaling %.1f m"),
                CircuitLength/100,ApproachLength/100);
            const FVector DirectoryEye = PlazaArrival+EyeHeight;
            const FTransform BeforeShortcut = ViewCamera->GetActorTransform();
            const auto CheckDirectory = [&](UTextRenderComponent* Label, FVector Destination)
            {
                const FVector Target = Label->GetComponentLocation();
                ViewCamera->SetActorLocationAndRotation(DirectoryEye,(Target-DirectoryEye).Rotation());
                PositionRideControls();
                PC->PlayerCameraManager->UpdateCamera(0);
                FVector2D Pixel;
                if (!PC->ProjectWorldLocationToScreen(Target,Pixel))
                {
                    return false;
                }
                TouchAim = Pixel;
                Confirm();
                TouchAim.Reset();
                const bool bArrived = bAwayFromParkDirectory
                    && ViewCamera->GetActorLocation().Equals(Destination+EyeHeight,.05);
                if (bAwayFromParkDirectory)
                {
                    GoBack();
                }
                ViewCamera->SetActorTransform(BeforeShortcut);
                return bArrived && !bAwayFromParkDirectory && SelectedView == 0;
            };
            if (!CheckDirectory(ParadeDirectoryLabel,ParadePoint(96))
                || !CheckDirectory(EastLakeDirectoryLabel,EastLakeTowerPath[4])
                || !CheckDirectory(EntranceDirectoryLabel,EntryArrival))
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARK DIRECTORY SHORTCUT SEPARATION FAILED"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARK DIRECTORY PARADE, EAST LAKE AND MAIN GATE CONFIRM PASSED"));
            const FVector TheatrePosition = ParadeTheatreLabel->GetComponentLocation();
            FVector TheatreEye = TheatrePosition + ParadeTheatreLabel->GetForwardVector()*290;
            TheatreEye.Z = EyeHeight.Z;
            const FVector TheatreRoad = ParadePoint(ParadeTheatreSection);
            const FVector TheatreOut = FVector::CrossProduct(
                (ParadePoint(ParadeTheatreSection+1)-ParadePoint(ParadeTheatreSection-1)).GetSafeNormal2D(),FVector::UpVector);
            const FVector TheatreCrossing = TheatreRoad+TheatreOut*610+EyeHeight;
            Previous = TheatreRoad+EyeHeight;
            if (!WalkTo(TheatreCrossing) || !WalkTo(TheatreEye))
            {
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            const FVector TheatreRay = (TheatrePosition-TheatreEye).GetSafeNormal();
            const FVector SwitchEye = ParadeFloatLabel->GetComponentLocation()+ParadeFloatLabel->GetForwardVector()*290;
            if (!HitsRideEntrance(ParadeFloatLabel,SwitchEye,(ParadeFloatLabel->GetComponentLocation()-SwitchEye).GetSafeNormal()))
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARADE FLOAT START TARGET FAILED"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            const FTransform BeforeFloats = ViewCamera->GetActorTransform();
            ViewCamera->SetActorLocation(TheatreRoad+TheatreOut*940+EyeHeight);
            StartParadeFloats();
            UpdateParadeLighting(5);
            const bool bDuskStarted = FMath::IsNearlyEqual(ParadeDusk,1.0)
                && FMath::IsNearlyEqual(ParkSun->Intensity,.96f,.001f)
                && !ParadeFloatLights.IsEmpty() && ParadeFloatLights[0]->Intensity > 1;
            if (!bDuskStarted)
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARADE DUSK FAILED: fade %.4f, sun %.4f, float light %.2f"),
                    ParadeDusk,ParkSun->Intensity,ParadeFloatLights.IsEmpty() ? -1.f : ParadeFloatLights[0]->Intensity);
            }
            const FVector StartPose = ParadeFloatRoots[0]->GetRelativeLocation();
            UpdateParadeFloats(18);
            const FTransform Lead = ParadeFloatRoots[0]->GetRelativeTransform();
            const FVector AcrossLead = Lead.GetRotation().GetRightVector();
            const bool bMoves = ParadeFloatRoots[0]->IsVisible() && ParadeFloatRoots[1]->IsVisible()
                && FVector::Dist2D(StartPose,Lead.GetLocation()) > 5000
                && BlocksParadeWalking(Lead.GetLocation()+AcrossLead*255,Lead.GetLocation());
            ViewCamera->SetActorLocation(ParadeFloatPose(ParadeFloatProgress+48).GetLocation()+EyeHeight);
            const double BeforeYield = ParadeFloatProgress;
            UpdateParadeFloats(.16f);
            const bool bYielded = FMath::IsNearlyEqual(BeforeYield,ParadeFloatProgress);
            ViewCamera->SetActorTransform(BeforeFloats);
            UpdateParadeFloats(600);
            UpdateParadeLighting(5);
            const bool bDayRestored = ParadeDusk == 0 && FMath::IsNearlyEqual(ParkSun->Intensity,2.95f)
                && !ParadeFloatLights.IsEmpty() && ParadeFloatLights[0]->Intensity == 0;
            if (!bMoves || !bYielded || !bDuskStarted || !bDayRestored || ParadeFloatProgress >= 0
                || ParadeFloatRoots[0]->IsVisible() || ParadeFloatRoots[1]->IsVisible())
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARADE FLOAT MOVEMENT OR CLOSE FAILED: move %d, yield %d, dusk %d, day %d, state %.2f, sun %.3f"),
                    bMoves,bYielded,bDuskStarted,bDayRestored,ParadeDusk,ParkSun->Intensity);
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARADE FLOATS PASSED: two vehicles, %.1f m circuit, yield and reset"),
                ParadeRouteDistances.Last()/100);
            StartParadeTheatre();
            UpdateParadeTheatre(3);
            const bool bLit = !ParadeTheatreLights.IsEmpty()
                && ParadeTheatreLights[0]->Intensity > 100 && ParadeTheatreTime >= 0;
            UpdateParadeTheatre(15);
            if (!HitsRideEntrance(ParadeTheatreLabel,TheatreEye,TheatreRay) || !bLit || ParadeTheatreTime >= 0
                || ParadeTheatreLights[0]->Intensity > 0)
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARADE THEATRE LIGHTS FAILED"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARADE THEATRE LIGHTS PASSED"));

            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE PARK WALK NETWORK SMOKE PASSED: %d sections"), ParkFootpaths.Num());
        }
        if (CaptureIndex != SelectedView)
        {
            SetView(CaptureIndex);
            if (CaptureIndex == 1 && ReturnLabel && RideHint)
            {
                const FVector Station = Views[1].Eye - FVector(-730, -228, 181);
                const FVector QueueEye = Station + FVector(60,-724,181);
                const FVector AlongQueue = QueueEye + FVector(19,0,0);
                const FVector OverRail = QueueEye + FVector(0,80,0);
                const FVector SignEye = Station + FVector(-864,-276,181);
                const auto* EntranceLabel = RideEntranceLabels[1].Get();
                const FVector SignCenter = EntranceLabel
                    ? EntranceLabel->GetComponentLocation() : FVector::ZeroVector;
                const FVector FromBehind = Station + FVector(-440,-279,181);
                const FVector FromFar = SignEye - FVector(610,0,0);
                if (!ConstrainToParkFootpaths(QueueEye, AlongQueue).Equals(AlongQueue)
                    || ConstrainToParkFootpaths(QueueEye, OverRail).Equals(OverRail)
                    || !HitsRideEntrance(EntranceLabel, SignEye, (SignCenter - SignEye).GetSafeNormal())
                    || HitsRideEntrance(EntranceLabel, FromBehind, (SignCenter - FromBehind).GetSafeNormal())
                    || HitsRideEntrance(EntranceLabel, FromFar, (SignCenter - FromFar).GetSafeNormal()))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE COASTER ENTRY SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                const FTransform Approach((SignCenter - SignEye).Rotation(), SignEye);
                WalkupRide = 1;
                WalkupReturnPose = Approach;
                GoBack();
                if (SelectedView != 0 || !bAwayFromParkDirectory
                    || !ViewCamera->GetActorTransform().Equals(Approach, .01))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE COASTER WALKWAY RETURN SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                SetView(1);
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE COASTER ENTRY SMOKE PASSED"));
                const FVector Eye = ViewCamera->GetActorLocation();
                const FVector RideCenter = RideHint->GetComponentLocation();
                const FVector Edge = RideCenter + RideHint->GetRightVector() * (RideWidth / 2 - 1);
                const FVector Gap = (RideCenter + ReturnLabel->GetComponentLocation()) * 0.5;
                if (!HitsControl(RideHint, Eye, (Edge - Eye).GetSafeNormal(), RideWidth)
                    || HitsControl(RideHint, Eye, (Gap - Eye).GetSafeNormal(), RideWidth)
                    || HitsControl(ReturnLabel, Eye, (Gap - Eye).GetSafeNormal(), ReturnWidth))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE PARK CONTROL HIT SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE PARK CONTROL HIT SMOKE PASSED"));
            }
            if (CaptureIndex == 1 && FParse::Param(FCommandLine::Get(), TEXT("ParkCaptureCoaster")))
            {
                const auto ShowsDispatch = [this](ECoasterDispatch Phase, int32 ActiveLamp)
                {
                    if (CoasterDispatch != Phase)
                    {
                        return false;
                    }
                    for (int32 Lamp = 0; Lamp < UE_ARRAY_COUNT(CoasterDispatchLamps); ++Lamp)
                    {
                        const auto* Lens = CoasterDispatchLamps[Lamp].Get();
                        if (!Lens || Lens->IsVisible() != (Lamp == ActiveLamp))
                        {
                            return false;
                        }
                    }
                    return true;
                };
                SeatCoaster();
                const FVector AtRest = ViewCamera->GetActorLocation();
                const FCoasterCar& Lead = CoasterCars[UE_ARRAY_COUNT(CoasterCars)-1];
                if (!bCoasterSeated || bCoasterActive || CoasterGateAngle != 75
                    || CoasterRestraintAngle != CoasterRestraintOpen || Lead.Restraints.Num() != 3
                    || !ShowsDispatch(ECoasterDispatch::Boarding,0))
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE COASTER BOARDING STATE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                GoBack();
                if (SelectedView != 1 || bCoasterSeated)
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE COASTER BOARDING CANCEL FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                SeatCoaster();
                StartCoaster();
                UpdateCoaster(.5f);
                if (bRideHintAvailable || !FMath::IsNearlyZero(CoasterDistance)
                    || CoasterRestraintAngle >= CoasterRestraintOpen
                    || CoasterRestraintAngle <= 0 || Lead.Restraints[0]->GetRelativeRotation().Pitch <= 0
                    || !ShowsDispatch(ECoasterDispatch::Checking,1)
                    || !CoasterDispatchSign || CoasterDispatchSign->Text.ToString() != TEXT("检查安全杠"))
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE COASTER STATION INTERLOCK FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                UpdateCoaster(4.5f);
                CheckRideLoop(TEXT("ParkLiftLoop"),Lead.Body->GetComponentLocation());
                if (!bCoasterActive || CoasterGateAngle != 0 || CoasterRestraintAngle != 0
                    || !ShowsDispatch(ECoasterDispatch::Running,2)
                    || CoasterDispatchSign->Text.ToString() != TEXT("列车运行中")
                    || !Lead.Body || !Lead.Body->GetStaticMesh() || CoasterDistances.Last() < 78000
                    || !CoasterBank.ContainsByPredicate([](double Bank) { return FMath::Abs(Bank) > 20; })
                    || FVector::DistSquared(AtRest,ViewCamera->GetActorLocation()) < 10000.0
                    || Lead.Body->GetRelativeTransform().Equals(Lead.RestFrame,.05))
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE COASTER MOTION SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                int32 Steps = 0;
                bool bSawStarHint = false;
                bool bLeftLift = false;
                bool bBrakedWithGatesClosed = false;
                bool bStoppedWithBarClosed = false;
                bool bBarOpeningWithGatesClosed = false;
                bool bGateOpeningAfterBar = false;
                while (bCoasterActive && Steps++ < 1000)
                {
                    UpdateCoaster(.1f);
                    if (bCoasterActive && !bLeftLift && Lead.StartDistance+CoasterDistance >= CoasterLiftEnd)
                    {
                        CheckRideLoop(TEXT("ParkRailLoop"),Lead.Body->GetComponentLocation());
                        bLeftLift = true;
                    }
                    bSawStarHint |= bCoasterActive && bRideHintAvailable && CoasterDistance > CoasterDistances.Last()*.10;
                    bBrakedWithGatesClosed |= ShowsDispatch(ECoasterDispatch::Braking,1)
                        && CoasterDispatchSign->Text.ToString() == TEXT("列车进站")
                        && CoasterSpeed > 0 && CoasterSpeed < 180 && CoasterGateAngle == 0 && CoasterRestraintAngle == 0;
                    if (ShowsDispatch(ECoasterDispatch::Unloading,0))
                    {
                        if (bCheckAudio)
                        {
                            UpdateParkRideAudio(.1f);
                        }
                        const bool bParked = CoasterSpeed == 0 && (!bCheckAudio || !ParkRideLoop)
                            && Lead.Body->GetRelativeTransform().Equals(Lead.RestFrame,.05)
                            && CoasterDispatchSign->Text.ToString() == TEXT("安全杠解锁");
                        bStoppedWithBarClosed |= bParked && CoasterRestraintAngle == 0 && CoasterGateAngle == 0;
                        bBarOpeningWithGatesClosed |= bParked && CoasterRestraintAngle > 0
                            && CoasterRestraintAngle < CoasterRestraintOpen && CoasterGateAngle == 0;
                        bGateOpeningAfterBar |= bParked && CoasterRestraintAngle == CoasterRestraintOpen
                            && CoasterGateAngle > 0 && CoasterGateAngle < 75;
                    }
                }
                if (!bBrakedWithGatesClosed || !bStoppedWithBarClosed || !bBarOpeningWithGatesClosed || !bGateOpeningAfterBar)
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE COASTER ARRIVAL INTERLOCK FAILED brake=%d stop=%d bar=%d gate=%d"),
                        bBrakedWithGatesClosed,bStoppedWithBarClosed,bBarOpeningWithGatesClosed,bGateOpeningAfterBar);
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE COASTER ARRIVAL BRAKE, STOP, BAR AND GATE PASSED"));
                if (!bLeftLift || !bSawStarHint || !bRideHintAvailable || bCoasterSeated || bCoasterActive || CoasterGateAngle != 75
                    || CoasterRestraintAngle != CoasterRestraintOpen
                    || !ShowsDispatch(ECoasterDispatch::Boarding,0)
                    || CoasterDispatchSign->Text.ToString() != TEXT("可以登车")
                    || !Lead.Body->GetRelativeTransform().Equals(Lead.RestFrame,.05))
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE COASTER RESET SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE COASTER TRAIN SMOKE PASSED: %.1f meters, %.1f seconds after boarding"),
                    CoasterDistances.Last()/100,5+Steps*.1);
                if (FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureCoasterPlatform")))
                {
                    SetView(1);
                }
                else
                {
                    SeatCoaster();
                    if (!FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureCoasterSeat")))
                    {
                        StartCoaster();
                        UpdateCoaster(8.0f);
                    }
                }
            }
            if (CaptureIndex == 2)
            {
                const FVector FerrisGround(FerrisHub.X, FerrisHub.Y, 181);
                WalkupReturnPose = FTransform(FerrisGround + OutdoorParkLayout::FerrisEntryPath[UE_ARRAY_COUNT(OutdoorParkLayout::FerrisEntryPath)-1]);
                WalkupRide = 2;
                const FRidePart& Cabin = FerrisCabins[FerrisBoardingCabin].Parts[0];
                StartFerrisRide();
                const FRidePart& DoorPanel = FerrisCabins[FerrisBoardingCabin].Parts[FerrisDoorStart];
                FTransform OpenPanel, ClosingPanel;
                const bool bOpen = DoorPanel.Mesh->GetInstanceTransform(DoorPanel.Instance,OpenPanel)
                    && FMath::IsNearlyEqual(FVector::Dist2D(OpenPanel.GetLocation(),DoorPanel.Rest.GetLocation()),FerrisDoorTravel,.05);
                const FVector LoadingEye = ViewCamera->GetActorLocation();
                if (ReturnLabel && RideHint)
                {
                    UpdateRideControlVisibility(true,false,3);
                    const bool bHidden = !ReturnLabel->IsVisible() && !RideHint->IsVisible();
                    UpdateRideControlVisibility(true,true,0);
                    const FVector ReturnCenter = ReturnLabel->GetComponentLocation();
                    const FVector ReturnRay = (ReturnCenter-ViewCamera->GetActorLocation()).GetSafeNormal();
                    if (!bHidden || !HitsControl(ReturnLabel,LoadingEye,ReturnRay,ReturnWidth)
                        || HitsControl(RideHint,LoadingEye,ReturnRay,RideWidth)
                        || ReturnCenter.Z-LoadingEye.Z < -22)
                    {
                        UE_LOG(LogTemp,Error,TEXT("CHILDLIKE FERRIS IN-CABIN RETURN CONTROL FAILED"));
                        FPlatformMisc::RequestExitWithStatus(false,1);
                        return;
                    }
                    UE_LOG(LogTemp,Display,TEXT("CHILDLIKE FERRIS IN-CABIN RETURN CONTROL PASSED"));
                }
                UpdateFerrisWheel(.75);
                if (!bOpen || !DoorPanel.Mesh->GetInstanceTransform(DoorPanel.Instance,ClosingPanel)
                    || !FMath::IsNearlyEqual(FVector::Dist2D(ClosingPanel.GetLocation(),DoorPanel.Rest.GetLocation()),FerrisDoorTravel*.5,.05)
                    || !ViewCamera->GetActorLocation().Equals(LoadingEye,.05)
                    || !FerrisPlatformStatus || FerrisPlatformStatus->Text.ToString() != TEXT("暂停登舱")
                    || !FerrisPlatformGates[0] || !FerrisPlatformGates[1]
                    || !FMath::IsNearlyEqual(FerrisPlatformGates[0]->GetRelativeRotation().Yaw,-45.,.05)
                    || !FMath::IsNearlyEqual(FerrisPlatformGates[1]->GetRelativeRotation().Yaw,45.,.05))
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE FERRIS SLIDING DOOR OR PLATFORM GATE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                constexpr float MidRise = (FerrisRiseSeconds + FerrisClosingSeconds) * .5;
                UpdateFerrisWheel(MidRise-.75f);
                if (!FerrisPlatformGates[0]->GetRelativeRotation().IsNearlyZero()
                    || !FerrisPlatformGates[1]->GetRelativeRotation().IsNearlyZero()
                    || bFerrisPlatformReady)
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE FERRIS PLATFORM MUST STAY CLOSED IN MOTION"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                CheckRideLoop(TEXT("ParkFerrisDriveLoop"),ViewCamera->GetActorLocation()+FVector(0,0,-95));
                UpdateFerrisWheel(FerrisRiseSeconds-MidRise);
                if (bCheckAudio)
                {
                    UpdateParkRideAudio(.1f);
                    if (ParkRideLoop)
                    {
                        UE_LOG(LogTemp,Error,TEXT("CHILDLIKE FERRIS LOOP DID NOT STOP AT SUMMIT"));
                        FPlatformMisc::RequestExitWithStatus(false,1);
                        return;
                    }
                }
                FTransform AtTop;
                if (!Cabin.Mesh->GetInstanceTransform(Cabin.Instance, AtTop)
                    || !AtTop.GetRotation().Equals(Cabin.Rest.GetRotation())
                    || AtTop.GetLocation().Z < Cabin.Rest.GetLocation().Z + 3000
                    || !ViewCamera->GetActorLocation().Equals(FerrisObservation.Eye, 0.1)
                    || !bEffectVisible)
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE FERRIS MOTION SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                ConnectStar(0);
                ConnectStar(0);
                ConnectStar(1);
                ConnectStar(2);
                if (ConnectedStars.Num() != 3 || ConstellationLines.Num() != 3)
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE CONSTELLATION SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                UpdateFerrisWheel(FerrisSummitSeconds + FerrisDescentSeconds);
                FTransform Restored;
                if (SelectedView != 2 || FerrisTime >= 0 || bEffectVisible
                    || !FMath::IsNearlyEqual(FerrisDoorOpen, 1.0)
                    || !FMath::IsNearlyEqual(FerrisPlatformGates[0]->GetRelativeRotation().Yaw,-90.,.05)
                    || FerrisPlatformStatus->Text.ToString() != TEXT("可以登舱")
                    || !Cabin.Mesh->GetInstanceTransform(Cabin.Instance, Restored) || !Restored.Equals(Cabin.Rest, 0.05))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE FERRIS RESET SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                GoBack();
                if (SelectedView != 0 || !bAwayFromParkDirectory
                    || !ViewCamera->GetActorLocation().Equals(FerrisGround + OutdoorParkLayout::FerrisExitPath[0], .01))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE FERRIS WALKUP EXIT FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                SetView(2);
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE FERRIS AND CONSTELLATION SMOKE PASSED"));
                const bool bCaptureInterior = FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureFerrisInterior"));
                if (bCaptureInterior || FParse::Param(FCommandLine::Get(), TEXT("ParkCaptureFerrisSeat")))
                {
                    FerrisTime = 0;
                    UpdateFerrisWheel(FerrisRiseSeconds);
                }
            }
            if (CaptureIndex == 3)
            {
                const FVector Lookout = ViewCamera->GetActorLocation();
                const FVector BoardRay = FlumeBoardSign
                    ? (FlumeBoardSign->GetComponentLocation() - Lookout).GetSafeNormal() : FVector::ZeroVector;
                if (!HitsRideEntrance(FlumeBoardSign, Lookout, BoardRay))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE FLUME BOARDING SIGN FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                const FVector Ramp = FlumeDockRampStart + FVector(100,0,181);
                const FVector Pier = FlumeDockRampStart + FVector(297,0,258);
                const auto* DockSign = FlumeDockBoardSign.Get();
                const FVector DockRay = DockSign
                    ? (DockSign->GetComponentLocation()-Pier).GetSafeNormal() : FVector::ZeroVector;
                if (FlumeDockRiseAt(Ramp) < 50 || !FMath::IsNearlyEqual(FlumeDockRiseAt(Pier),77)
                    || !ConstrainToParkFootpaths(Ramp,Pier).Equals(Pier)
                    || !HitsRideEntrance(DockSign,Pier,DockRay))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE FLUME DOCK ACCESS FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                const double SplashAt = FlumeCruiseSeconds + FlumeLiftSeconds + FlumeTurnSeconds + FlumeDropSeconds;
                const double Length = FlumeCruiseDistances.Last() + FVector::Distance(FlumeLiftStart,FlumeLiftEnd)
                    + FlumeTurnDistances.Last() + FVector::Distance(FlumeStart,FlumeSplash)
                    + FlumeReturnDistances.Last();
                StartFlume(false);
                UpdateFlume(float(FlumeDepartureSeconds*.5));
                const double Raised = FlumeGangway->GetRelativeRotation().Pitch;
                if (!FlumeBoat->GetRelativeLocation().Equals(FlumeCruise[0],.05)
                    || Raised <= 0 || Raised >= 82 || FlumeWake->IsVisible())
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE FLUME DEPARTURE GANGWAY FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                UpdateFlume(FlumeCruiseSeconds*.58-FlumeTime);
                CheckRideLoop(TEXT("ParkWaterLoop"),FlumeBoat->GetComponentLocation());
                const bool bCruised = FlumeWake && FlumeWake->IsVisible()
                    && FVector::Dist2D(FlumeBoat->GetRelativeLocation(), FlumeCruise[0]) > 4300
                    && FMath::Abs(FlumeBoat->GetRelativeLocation().Z - FlumeCruise[0].Z) < 20;
                UpdateFlume(FlumeCruiseSeconds*.42 + FlumeLiftSeconds*.61);
                CheckRideLoop(TEXT("ParkLiftLoop"),FlumeBoat->GetComponentLocation());
                const bool bLifted = FlumeWake && !FlumeWake->IsVisible()
                    && FlumeBoat->GetRelativeLocation().Z > FlumeLiftStart.Z + 675;
                UpdateFlume(SplashAt - FlumeTime + .25);
                CheckRideLoop(TEXT("ParkWaterLoop"),FlumeBoat->GetComponentLocation());
                const bool bDropsInFlight = FlumeSprayColors.ContainsByPredicate([](const FLinearColor& Color)
                {
                    return Color.G == 0 && Color.R > .12f;
                });
                const bool bSheetsInFlight = FlumeSprayColors.ContainsByPredicate([](const FLinearColor& Color)
                {
                    return Color.G == 1 && Color.R > .12f;
                });
                const bool bSplashed = FlumeMist && FlumeMist->IsVisible() && FlumeFoam && FlumeFoam->IsVisible()
                    && FlumeDrops && FlumeDrops->IsVisible() && bDropsInFlight && bSheetsInFlight && FlumeWake->IsVisible()
                    && FlumeBoat->GetRelativeLocation().X < FlumeStart.X - 1800;
                UpdateFlume(FlumeReturnSeconds + 1);
                if (!bCruised || !bLifted || !bSplashed || FlumeTime >= 0 || FlumeMist->IsVisible() || FlumeFoam->IsVisible()
                    || FlumeDrops->IsVisible() || FlumeWake->IsVisible()
                    || !FlumeBoat->GetRelativeLocation().Equals(FlumeCruise[0], 0.05)
                    || FVector::Distance(FlumeCruise[0],FlumeReturn.Last()) > .05 || Length < 23500)
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE FLUME COURSE SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE FLUME TRANSLUCENT SHEETS AND DROPLETS PASSED"));
                const FVector AtShore = ViewCamera->GetActorLocation();
                StartFlume(true);
                UpdateFlume(FlumeCruiseSeconds + FlumeLiftSeconds*.82);
                const FVector InBoat = ViewCamera->GetActorLocation();
                if (!bFlumeRiding || AtShore.Z + 805 > InBoat.Z
                    || FVector::DistSquared2D(InBoat, FlumeBoat->GetComponentLocation()) > FMath::Square(80.0))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE FLUME RIDER CAMERA FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                UpdateFlume(SplashAt-FlumeTime+FlumeReturnSeconds+FlumeDockingSeconds*.4);
                if (bFlumeDocked || FlumeGangway->GetRelativeRotation().IsNearlyZero()
                    || !FlumeBoat->GetRelativeLocation().Equals(FlumeCruise[0],.05))
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE FLUME BERTH INTERLOCK FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                UpdateFlume(float(FlumeDockingSeconds));
                if (bCheckAudio)
                {
                    UpdateParkRideAudio(.1f);
                }
                if (!bFlumeRiding || !bFlumeDocked || SelectedView != 3 || FlumeTime >= 0
                    || !FlumeGangway->GetRelativeRotation().IsNearlyZero()
                    || FVector::DistSquared2D(ViewCamera->GetActorLocation(),FlumeBoat->GetComponentLocation()) > FMath::Square(80.0)
                    || !ReturnLabel || ReturnLabel->Text.ToString() != TEXT("下船") || (bCheckAudio && ParkRideLoop))
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE FLUME RIDER DOCKING FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                PC->PlayerCameraManager->UpdateCamera(0);
                FVector2D DisembarkPixel;
                if (PC->ProjectWorldLocationToScreen(ReturnLabel->GetComponentLocation(),DisembarkPixel))
                {
                    TouchAim = DisembarkPixel;
                    Confirm();
                    TouchAim.Reset();
                }
                const FVector Disembarked = FlumeDockLanding+FVector(0,0,181+FlumeDockRiseAt(FlumeDockLanding));
                const FVector DeckFoot = FlumeDockRampStart-FVector(92,0,0)+FVector(0,0,181);
                if (SelectedView != 0 || bFlumeRiding || bFlumeDocked || !bAwayFromParkDirectory
                    || !ViewCamera->GetActorLocation().Equals(Disembarked,.05)
                    || !ConstrainToParkFootpaths(Disembarked,DeckFoot).Equals(DeckFoot,.05))
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE FLUME DISEMBARK TO BOARDWALK FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE FLUME GANGWAY, BERTH AND DISEMBARK PASSED"));
                SetView(3);
                double CruiseCaptureSeconds = -1;
                if (FParse::Value(FCommandLine::Get(),TEXT("ParkCaptureFlumeCruise="),CruiseCaptureSeconds))
                {
                    StartFlume(true);
                    const float Time = float(FMath::Clamp(CruiseCaptureSeconds,0.0,FlumeCruiseSeconds-.1));
                    UpdateFlume(Time);
                    FollowFlumeBoat(0);
                }
                else if (FParse::Param(FCommandLine::Get(), TEXT("ParkCaptureFlumeSeat")))
                {
                    StartFlume(true);
                    UpdateFlume(FlumeCruiseSeconds + FlumeLiftSeconds + FlumeTurnSeconds - .35);
                }
                else
                {
                    StartFlume(false);
                    UpdateFlume(SplashAt + .29);
                }
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE FLUME COURSE AND RIDER SMOKE PASSED: %.1f meters, %.1f seconds"),
                    Length/100,SplashAt+FlumeReturnSeconds+FlumeDockingSeconds);
            }
            if (CaptureIndex == 4)
            {
                using namespace OutdoorParkLayout;
                if (!BumperCar || !BumperSteeringWheel || !BumperBoardGate || BumperRivals.Num() < 4)
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE BUMPER CARS MISSING"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                WalkupRide = 4;
                WalkupReturnPose = FTransform(BumperCenter + FVector(-1020,-86,181));
                const FVector OpenGate = BumperBoardGate->GetRelativeLocation();
                StartBumperDrive();
                const FVector ClosedGate = BumperBoardGate->GetRelativeLocation()-BumperCenter;
                const bool bGateClosedAtWall = FMath::IsNearlyZero(ClosedGate.Y,.05)
                    && FMath::IsNearlyEqual(ClosedGate.X+BumperRailHalfDepth,-BumperWallX,.05);
                const double Wall = BumperWallX-BumperRimRadius-BumperRimHalfSpan;
                BumperCar->SetRelativeLocation(BumperCenter + FVector(Wall-1,797,37));
                BumperVelocity = FVector(221,0,0);
                UpdateBumperCar(.04);
                CheckRideLoop(TEXT("ParkBumperDriveLoop"),BumperCar->GetComponentLocation());
                const double Rebound = BumperCar->GetRelativeLocation().X-BumperCenter.X;
                const bool bRebounded = Rebound <= Wall+.05 && Rebound > Wall-10 && BumperVelocity.X < 0;
                const FVector Rival = BumperRivals[0]->GetRelativeLocation();
                BumperCar->SetRelativeLocation(Rival - FVector(137,0,0));
                BumperVelocity = FVector(225,0,0);
                UpdateBumperCar(.04);
                const bool bBump = BumperRivalOffsets[0].Size2D() > 2 && BumperRivalVelocities[0].Size2D() > 25
                    && BumperVelocity.X < 170;
                BumperCar->SetRelativeLocation(BumperCenter+FVector(-450,-400,37));
                BumperVelocity = FVector(225,0,0);
                AimDirection = FRotator(-34,35,0).Vector();
                const double BrakeStartedAt = BumperTime;
                UpdateBumperCar(.11f);
                const bool bBraked = BumperVelocity.Size2D() < 100
                    && FMath::IsNearlyZero(BumperCar->GetRelativeRotation().Yaw)
                    && FMath::IsNearlyEqual(BumperTime-BrakeStartedAt,.11,.001);
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE BUMPER TEST rebound=%d rival=%d brake=%d remaining=%.1f"),
                    bRebounded,bBump,bBraked,BumperVelocity.Size2D());
                AimDirection = FRotator(0,37,0).Vector();
                UpdateBumperCar(.10f);
                const bool bSteered = BumperCar->GetRelativeRotation().Yaw > 2
                    && BumperSteeringAngle > 20
                    && FMath::Abs(BumperSteeringWheel->GetRelativeRotation().Roll) > 20;
                bool bReachableCockpit = true;
                if (ReturnLabel && RideHint)
                {
                    UpdateRideControlVisibility(true,false,3);
                    bReachableCockpit = !ReturnLabel->IsVisible() && !RideHint->IsVisible();
                    UpdateRideControlVisibility(true,true,0);
                    const FVector Eye = ViewCamera->GetActorLocation();
                    const FVector Target = ReturnLabel->GetComponentLocation();
                    bReachableCockpit &= HitsControl(ReturnLabel,Eye,(Target-Eye).GetSafeNormal(),ReturnWidth)
                        && RideHint->IsVisible()
                        && FVector::DistSquared(Target,Eye) < FMath::Square(47.0);
                    const UFont* Font = RideHint->Font;
                    const FString Hint = RideHint->Text.ToString();
                    for (const TCHAR Glyph : Hint)
                    {
                        bReachableCockpit &= Glyph == TEXT(' ')
                            || (Font && Font->RemapChar(Glyph) != Font->RemapChar(TEXT('\uFFFF')));
                    }
                }
                BumperCar->SetRelativeLocationAndRotation(BumperCenter+FVector(-Wall+1,0,BumperDrivingFloorZ),
                    FRotator(0,180,0));
                AimDirection = -FVector::ForwardVector;
                BumperVelocity = FVector(-221,0,0);
                UpdateBumperCar(.04f);
                const bool bGateRebound = BumperCar->GetRelativeLocation().X >= BumperCenter.X-Wall-.05
                    && BumperVelocity.X > 0;
                GoBack();
                if (!bGateClosedAtWall || !bGateRebound
                    || !BumperBoardGate->GetRelativeLocation().Equals(OpenGate,.05)
                    || (bCheckAudio && ParkRideLoop) || !bRebounded || !bBump || !bBraked || bBumperDriving || SelectedView != 4
                    || !bSteered || !bReachableCockpit || !FMath::IsNearlyZero(BumperSteeringAngle)
                    || !BumperCar->GetRelativeLocation().Equals(BumperCenter + FVector(-370,0,37),.05))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE BUMPER DRIVE SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE BUMPER BOARDING GATE AND CONTACT PASSED"));
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE BUMPER STEERABLE WHEEL AND COCKPIT CONTROLS PASSED"));
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE BUMPER RELATIVE IMPACT AND LOOK-DOWN BRAKE PASSED"));
                GoBack();
                const FVector Exit = BumperCenter + FVector(0,0,181) + OutdoorParkLayout::BumperExitPath[0];
                if (SelectedView != 0 || !ViewCamera->GetActorLocation().Equals(Exit,.05))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE BUMPER DRIVE EXIT FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                SetView(4);
                const bool bCaptureGate = FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureBumperGate"));
                if (bCaptureGate || FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureBumperSeat")))
                {
                    StartBumperDrive();
                    if (bCaptureGate)
                    {
                        BumperCar->SetRelativeRotation(FRotator(0,180,0));
                        AimDirection = -FVector::ForwardVector;
                        UpdateBumperCar(0);
                    }
                }
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE BUMPER DRIVE AND REBOUND SMOKE PASSED"));
            }
            if (CaptureIndex == 5)
            {
                const FTransform AtGate = ViewCamera->GetActorTransform();
                for (int32 Deck = 0; Deck < UE_ARRAY_COUNT(CarouselBoardSigns); ++Deck)
                {
                    const auto* Board = CarouselBoardSigns[Deck].Get();
                    const FVector Origin = AtGate.GetLocation();
                    const FVector Ray = Board ? (Board->GetComponentLocation()-Origin).GetSafeNormal() : FVector::ZeroVector;
                    if (!HitsRideEntrance(Board,Origin,Ray))
                    {
                        UE_LOG(LogTemp, Error, TEXT("CHILDLIKE CAROUSEL BOARDING SIGN FAILED, DECK %d"),Deck+1);
                        FPlatformMisc::RequestExitWithStatus(false, 1);
                        return;
                    }
                }
                const FVector Stair = CarouselDrive->GetComponentLocation() + FVector(175,1119,181);
                const FVector Landing = CarouselDrive->GetComponentLocation() + FVector(531,620,791);
                const auto* UpperGate = CarouselUpperGateSign.Get();
                const FVector UpperRay = UpperGate
                    ? (UpperGate->GetComponentLocation()-Landing).GetSafeNormal() : FVector::ZeroVector;
                if (CarouselWalkRiseAt(Stair) < 120 || CarouselWalkRiseAt(Stair) > 151
                    || !FMath::IsNearlyEqual(CarouselWalkRiseAt(Landing),610)
                    || !HitsRideEntrance(UpperGate,Landing,UpperRay))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE CAROUSEL STAIRS FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                if (CarouselHorses.Num() != 22 || !CarouselBoardingGates[0] || !CarouselBoardingGates[2]
                    || !CarouselBoardingStatus[0] || !CarouselBoardingStatus[1])
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE CAROUSEL MOUNTS MISSING"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                StartCarousel();
                UpdateCarousel(float(CarouselLoadingSeconds*.55));
                const bool bProtectedLoading = CarouselDrive->GetRelativeRotation().IsNearlyZero()
                    && !CarouselBoardingGates[0]->GetRelativeRotation().IsNearlyZero()
                    && CarouselBoardingStatus[0]->Text.ToString() == TEXT("暂停乘坐")
                    && CarouselBoardingStatus[1]->Text.ToString() == TEXT("暂停乘坐");
                UpdateCarousel(10);
                CheckRideLoop(TEXT("ParkCarouselDriveLoop"),CarouselDrive->GetComponentLocation());
                const bool bTurned = bProtectedLoading && FMath::Abs(CarouselDrive->GetRelativeRotation().Yaw) > 50
                    && CarouselBoardingGates[0]->GetRelativeRotation().IsNearlyZero()
                    && FMath::IsNearlyEqual(CarouselBoardingGates[2]->GetRelativeRotation().Yaw,-90)
                    && ViewCamera->GetActorTransform().Equals(AtGate,.05);
                UpdateCarousel(float(CarouselDuration));
                if (bCheckAudio)
                {
                    UpdateParkRideAudio(.1f);
                    if (ParkRideLoop || ParkRideLoopName)
                    {
                        UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARK CAROUSEL LOOP DID NOT STOP"));
                        FPlatformMisc::RequestExitWithStatus(false,1);
                        return;
                    }
                    UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARK CAROUSEL AUDIO LIFECYCLE PASSED"));
                }
                double LowerEye = 0;
                for (int32 Horse : {CarouselLowerHorse,CarouselUpperHorse})
                {
                    StartCarousel(Horse);
                    const FVector Seated = ViewCamera->GetActorLocation();
                    const USceneComponent* Mount = CarouselHorses[Horse].Get();
                    UpdateCarousel(float(CarouselLoadingSeconds)+10.0f);
                    const FVector RiderEye = ViewCamera->GetActorLocation();
                    const bool bReturnReachable = !ReturnLabel || HitsControl(ReturnLabel,RiderEye,
                        (ReturnLabel->GetComponentLocation()-RiderEye).GetSafeNormal(),ReturnWidth);
                    if (!bTurned || CarouselMountedHorse != Horse
                        || !bReturnReachable
                        || FMath::Abs(Mount->GetRelativeLocation().Z - CarouselRestHeights[Horse]) < 6
                        || FVector::DistSquared2D(Seated,ViewCamera->GetActorLocation()) < FMath::Square(340.0))
                    {
                        UE_LOG(LogTemp, Error, TEXT("CHILDLIKE CAROUSEL RIDER POSE FAILED"));
                        FPlatformMisc::RequestExitWithStatus(false, 1);
                        return;
                    }
                    if (Horse == CarouselLowerHorse)
                    {
                        LowerEye = Seated.Z;
                        GoBack();
                    }
                    else if (Seated.Z-LowerEye < 480)
                    {
                        UE_LOG(LogTemp, Error, TEXT("CHILDLIKE CAROUSEL UPPER DECK FAILED"));
                        FPlatformMisc::RequestExitWithStatus(false, 1);
                        return;
                    }
                    else
                    {
                        UpdateCarousel(float(CarouselDuration));
                    }
                    if (!ViewCamera->GetActorTransform().Equals(AtGate,.05) || CarouselTime >= 0
                        || !CarouselDrive->GetRelativeRotation().IsNearlyZero()
                        || !bCarouselBoarding
                        || !FMath::IsNearlyEqual(Mount->GetRelativeLocation().Z,CarouselRestHeights[Horse]))
                    {
                        UE_LOG(LogTemp, Error, TEXT("CHILDLIKE CAROUSEL RETURN FAILED"));
                        FPlatformMisc::RequestExitWithStatus(false, 1);
                        return;
                    }
                }
                const FTransform UpperLanding(FRotator(0,-90,0),Landing);
                WalkupRide = 5;
                WalkupReturnPose = UpperLanding;
                StartCarousel(CarouselUpperHorse);
                UpdateCarousel(float(CarouselDuration));
                if (SelectedView != 0 || !bAwayFromParkDirectory || CarouselTime >= 0
                    || !ViewCamera->GetActorTransform().Equals(UpperLanding,.05)
                    || CarouselBoardingStatus[1]->Text.ToString() != TEXT("可以乘坐"))
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE CAROUSEL UPPER WALK-UP RETURN FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE CAROUSEL GATES AND UPPER WALK-UP RETURN PASSED"));
                SetView(5);
                if (FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureCarouselSeat")))
                {
                    StartCarousel(CarouselUpperHorse);
                    UpdateCarousel(8.2f);
                }
                else if (FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureCarouselHardware")))
                {
                    const FTransform UpperHorse = CarouselHorses[CarouselUpperHorse]->GetComponentTransform();
                    const FVector Eye = UpperHorse.TransformPosition(FVector(192,105,148));
                    const FVector Focus = UpperHorse.TransformPosition(FVector(0,-18,62));
                    ViewCamera->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
                }
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE CAROUSEL TWO DECKS SMOKE PASSED"));
            }
            if (CaptureIndex == 6)
            {
                using namespace OutdoorParkLayout;
                if (FlightChairRestraints.Num() != 16 || !ChairBoardingStatus
                    || !ChairBoardingGates[0] || !ChairBoardingGates[1])
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE FLIGHT CHAIR LOADING GEOMETRY MISSING"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                const auto& Chair = FlightChairs[FlightChairBoardingSeat];
                const FRidePart& Seat = Chair.Parts.Last();
                auto* ChainMesh = Forms[int32(EForm::FlightChain)].Get();
                const FRidePart* Chain = Chair.Parts.FindByPredicate([ChainMesh](const FRidePart& Part)
                {
                    return ChainMesh && Part.Mesh->GetStaticMesh() == ChainMesh;
                });
                if (!Chain)
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE FLIGHT CHAIR CHAIN MISSING"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                const FRidePart& Bar = Chair.Parts[FlightChairRestraints[FlightChairBoardingSeat].FirstPart];
                FTransform OpenBar;
                Bar.Mesh->GetInstanceTransform(Bar.Instance,OpenBar);
                const FTransform Station = ViewCamera->GetActorTransform();
                StartFlightChairs();
                const FVector Boarded = ViewCamera->GetActorLocation();
                UpdateFlightChairs(float(FlightChairLoadingSeconds*.5));
                FTransform Closing;
                const bool bProtectedLoading = ViewCamera->GetActorLocation().Equals(Boarded,.05)
                    && Bar.Mesh->GetInstanceTransform(Bar.Instance,Closing) && !Closing.Equals(OpenBar,.05)
                    && ChairBoardingStatus->Text.ToString() == TEXT("暂停登车")
                    && FMath::Abs(ChairBoardingGates[0]->GetRelativeRotation().Yaw) < 89;
                UpdateFlightChairs(7);
                CheckRideLoop(TEXT("ParkChairChainLoop"),ViewCamera->GetActorLocation()+FVector(0,0,85));
                FTransform Raised, RaisedChain;
                const bool bSwungOut = bFlightChairSeated && Seat.Mesh->GetInstanceTransform(Seat.Instance, Raised)
                    && Chain->Mesh->GetInstanceTransform(Chain->Instance,RaisedChain)
                    && !RaisedChain.Equals(Chain->Rest,.05)
                    && Raised.GetLocation().Z > Seat.Rest.GetLocation().Z + 35
                    && ChairRotor->GetRelativeLocation().Z > FlightChairCenter.Z+100
                    && ChairBoardingGates[0]->GetRelativeRotation().IsNearlyZero()
                    && FVector::DistSquared(Boarded, ViewCamera->GetActorLocation()) > 10000
                    && FMath::IsNearlyZero(ViewCamera->GetActorRotation().Roll);
                UpdateFlightChairs(float(FlightChairDuration));
                FTransform Stopped, Restored, ResetChain;
                if (!bProtectedLoading || !bSwungOut || ChairTime >= 0 || !ChairRotor->GetRelativeRotation().IsNearlyZero()
                    || !ChairRotor->GetRelativeLocation().Equals(FlightChairCenter,.05)
                    || bFlightChairSeated || !ViewCamera->GetActorTransform().Equals(Station, 0.05)
                    || !Seat.Mesh->GetInstanceTransform(Seat.Instance, Stopped) || !Stopped.Equals(Seat.Rest,0.05)
                    || !Chain->Mesh->GetInstanceTransform(Chain->Instance,ResetChain) || !ResetChain.Equals(Chain->Rest,.05)
                    || !Bar.Mesh->GetInstanceTransform(Bar.Instance,Restored) || !Restored.Equals(OpenBar,.05)
                    || ChairBoardingStatus->Text.ToString() != TEXT("可以登车"))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE FLIGHT CHAIRS SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE FLIGHT CHAIR GATE, LIFT AND RESTRAINT CYCLE PASSED"));
                StartFlightChairs();
                UpdateFlightChairs(3);
                GoBack();
                if (SelectedView != 6 || bFlightChairSeated || ChairTime >= 0
                    || !ViewCamera->GetActorTransform().Equals(Station, 0.05))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE FLIGHT CHAIR EXIT SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                if (FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureChairChains")))
                {
                    const FVector Radial = (Chair.Hanger-ChairsCenter).GetSafeNormal2D();
                    const FVector Across = FVector::CrossProduct(FVector::UpVector,Radial);
                    const FVector Eye = Chair.Hanger+Radial*164+Across*108-FVector(0,0,713);
                    const FVector Focus = Chair.Hanger-FVector(0,0,706);
                    ViewCamera->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
                    UpdateRideControlVisibility(false,false,0);
                }
                else if (!FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureChairStation")))
                {
                    if (FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureChairSeat")))
                    {
                        StartFlightChairs();
                    }
                    else
                    {
                        ChairTime = 0;
                    }
                    UpdateFlightChairs(8);
                }
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE FLIGHT CHAIRS SMOKE PASSED"));
            }
            if (CaptureIndex == 9)
            {
                using namespace OutdoorParkLayout;
                const FTransform AtStation = ViewCamera->GetActorTransform();
                if (TowerRestraints.Num() != 12 || !TowerBoardingGates[0] || !TowerBoardingGates[1] || !TowerBoardingStatus)
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE TOWER LOAD GEOMETRY FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                const FRidePart& Seat = TowerSeats[TowerRestraints[0].FirstPart];
                FTransform OpenPose;
                Seat.Mesh->GetInstanceTransform(Seat.Instance,OpenPose);
                StartTower();
                FTransform Pose;
                UpdateTower(float(DropTowerLoadingTime*.55));
                const bool bProtectedLoading = ViewCamera->GetActorLocation().Equals(DropTowerSeatEye,.05)
                    && Seat.Mesh->GetInstanceTransform(Seat.Instance,Pose) && !Pose.Equals(OpenPose,.05)
                    && TowerBoardingStatus->Text.ToString() == TEXT("暂停登车")
                    && FMath::Abs(TowerBoardingGates[0]->GetRelativeRotation().Yaw) < 89;
                UpdateTower(float(DropTowerLiftEnd*.55-TowerTime));
                CheckRideLoop(TEXT("ParkLiftLoop"),ParkRoot->GetComponentTransform().TransformPosition(
                    DropTowerGround+FVector(0,0,TowerHeight+284)));
                UpdateTower(float(DropTowerLiftEnd-TowerTime)+.01f);
                const bool bRaised = CanReleaseTower() && Seat.Mesh->GetInstanceTransform(Seat.Instance,Pose)
                    && FMath::IsNearlyEqual(Pose.GetLocation().Z-Seat.Rest.GetLocation().Z,DropTowerHeight,.05)
                    && TowerBoardingGates[0]->GetRelativeRotation().IsNearlyZero()
                    && ViewCamera->GetActorLocation().Equals(DropTowerSeatEye+FVector(0,0,DropTowerHeight),.05);
                UpdateRideControlVisibility(true,false,3);
                bool bReachableAction = true;
                if (RideHint && ReturnLabel)
                {
                    const FVector LocalAction = ViewCamera->GetActorTransform().InverseTransformPosition(RideHint->GetComponentLocation());
                    bReachableAction = RideHint->IsVisible() && !ReturnLabel->IsVisible()
                        && LocalAction.X > 0 && FMath::Abs(LocalAction.Z/LocalAction.X) < .35;
                }
                FVector2D ReleasePixel;
                PC->PlayerCameraManager->UpdateCamera(0);
                if (!RideHint || !PC->ProjectWorldLocationToScreen(RideHint->GetComponentLocation(),ReleasePixel))
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE TOWER RELEASE CONTROL OFF SCREEN"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                TouchAim = ReleasePixel;
                Confirm();
                TouchAim.Reset();
                const bool bManualRelease = TowerTime >= DropTowerReleaseTime && !CanReleaseTower();
                UpdateTower(float(DropTowerReleaseTime + 1.0 - TowerTime));
                const bool bGravity = (!RideHint || !RideHint->IsVisible()) && FMath::IsNearlyEqual(ViewCamera->GetActorLocation().Z,
                    DropTowerSeatEye.Z+DropTowerHeight-490.5,.06);
                CheckRideLoop(TEXT("ParkTowerWindLoop"),ParkRoot->GetComponentTransform().TransformPosition(
                    DropTowerSeatEye+FVector(0,0,TowerHeight-30)));
                UpdateTower(3.12f);
                if (bCheckAudio)
                {
                    UpdateParkRideAudio(.1f);
                    if (IsValid(ParkRideLoop))
                    {
                        UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARK TOWER WIND FAILED TO STOP"));
                        FPlatformMisc::RequestExitWithStatus(false,1);
                        return;
                    }
                }
                const bool bUnloading = TowerTime >= 0 && FMath::IsNearlyZero(TowerHeight,.05)
                    && !TowerBoardingGates[0]->GetRelativeRotation().IsNearlyZero()
                    && FMath::Abs(TowerBoardingGates[0]->GetRelativeRotation().Yaw) < 89;
                UpdateTower(1);
                if (!bProtectedLoading || !bRaised || !bReachableAction || !bManualRelease || !bGravity || !bUnloading
                    || TowerTime >= 0 || !Seat.Mesh->GetInstanceTransform(Seat.Instance,Pose)
                    || !Pose.Equals(OpenPose,.05) || !ViewCamera->GetActorTransform().Equals(AtStation)
                    || TowerBoardingStatus->Text.ToString() != TEXT("可以登车")
                    || !FMath::IsNearlyEqual(TowerBoardingGates[1]->GetRelativeRotation().Yaw,90))
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE TOWER SMOKE FAILED loading=%d raised=%d action=%d manual=%d gravity=%d unloading=%d"),
                        bProtectedLoading,bRaised,bReachableAction,bManualRelease,bGravity,bUnloading);
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                StartTower();
                UpdateTower(3.0f);
                GoBack();
                if (SelectedView != 9 || TowerTime >= 0 || !bTowerBoarding
                    || !ViewCamera->GetActorTransform().Equals(AtStation))
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE TOWER RETURN TO STATION FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE TOWER RETURN TO STATION PASSED"));
                if (FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureTowerRide")))
                {
                    StartTower();
                    UpdateTower(float(DropTowerLiftEnd)+.01f);
                    UpdateRideControlVisibility(true,false,3);
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE TOWER STATION AND RESTRAINT CYCLE PASSED"));
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE TOWER SMOKE PASSED: first-person 52 m lift, release, free fall and braking"));
            }
            if ((CaptureIndex == 7 || CaptureIndex == 8)
                && FParse::Param(FCommandLine::Get(), TEXT("ParkCaptureSwing")))
            {
                if (CaptureIndex == 7)
                {
                    PC->PlayerCameraManager->UpdateCamera(0);
                    FVector2D BoardPixel;
                    if (PC->ProjectWorldLocationToScreen(RideEntranceLabels[7]->GetComponentLocation(),BoardPixel))
                    {
                        TouchAim = BoardPixel;
                        Confirm();
                        TouchAim.Reset();
                    }
                    if (ActiveSwing != 0 || WalkupRide != INDEX_NONE)
                    {
                        UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PIRATE DIRECTORY ARRIVAL SIGN DID NOT BOARD"));
                        FPlatformMisc::RequestExitWithStatus(false,1);
                        return;
                    }
                    UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PIRATE DIRECTORY ARRIVAL SIGN PASSED"));
                }
                else
                {
                    StartSwingRide();
                }
                const FVector AtRest = ViewCamera->GetActorLocation();
                const double RestHeading = ViewCamera->GetActorRotation().Yaw;
                FTransform OpenPendulumBar, DeployedStepRod;
                if (ActiveSwing == 1)
                {
                    if (PendulumRestraints.Num() != 24 || !PendulumBoardingSign || !PendulumBoardingSteps
                        || !PendulumBoardingGates[0] || !PendulumBoardingGates[1]
                        || !PendulumStepBarrels[0] || !PendulumStepBarrels[1]
                        || !PendulumStepRods[0] || !PendulumStepRods[1])
                    {
                        UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PENDULUM BOARDING GEOMETRY MISSING"));
                        FPlatformMisc::RequestExitWithStatus(false,1);
                        return;
                    }
                    const FRidePart& Bar = SwingRides[1].Parts[PendulumRestraints[0].FirstPart];
                    Bar.Mesh->GetInstanceTransform(Bar.Instance,OpenPendulumBar);
                    DeployedStepRod = PendulumStepRods[0]->GetRelativeTransform();
                    UpdateSwingRide(.45f);
                    FTransform Closing;
                    if (!Bar.Mesh->GetInstanceTransform(Bar.Instance,Closing) || Closing.Equals(OpenPendulumBar,.05)
                        || PendulumRestraintAngle <= 0 || PendulumRestraintAngle >= 74
                        || PendulumBoardingSteps->GetRelativeRotation().Pitch <= 0
                        || PendulumBoardingSteps->GetRelativeRotation().Pitch >= 90
                        || PendulumStepRods[0]->GetRelativeTransform().Equals(DeployedStepRod,.05)
                        || !ViewCamera->GetActorLocation().Equals(AtRest,.05)
                        || PendulumBoardingSign->Text.ToString() != TEXT("暂停登车"))
                    {
                        UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PENDULUM LOADING INTERLOCK FAILED"));
                        FPlatformMisc::RequestExitWithStatus(false,1);
                        return;
                    }
                }
                if (ActiveSwing == 0)
                {
                    if (!PirateGangways[0] || !PirateGangways[1] || !PirateDeckGates[0] || !PirateDeckGates[1]
                        || !PirateGangways[0]->GetRelativeLocation().Equals(PirateGangwayDeployed[0],.05)
                        || !PirateGangways[1]->GetRelativeLocation().Equals(PirateGangwayDeployed[1],.05)
                        || !FMath::IsNearlyEqual(PirateDeckGates[0]->GetRelativeRotation().Yaw,90)
                        || !FMath::IsNearlyEqual(PirateDeckGates[1]->GetRelativeRotation().Yaw,-90))
                    {
                        UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PIRATE LANDING NOT DEPLOYED"));
                        FPlatformMisc::RequestExitWithStatus(false,1);
                        return;
                    }
                    UpdateSwingRide(.45f);
                    const double Slide = PirateGangwayDeployed[0].X-PirateGangways[0]->GetRelativeLocation().X;
                    if (PirateLapBars.Num() != 6 || PirateLapBarAngle <= 0 || PirateLapBarAngle >= 76
                        || !PirateBoardingGates[0] || !PirateBoardingGates[1] || !PirateBoardingSign
                        || FMath::Abs(PirateBoardingGates[0]->GetRelativeRotation().Yaw) >= 90
                        || Slide <= 0 || Slide >= 44
                        || PirateBoardingSign->Text.ToString() != TEXT("暂停登船")
                        || !ViewCamera->GetActorLocation().Equals(AtRest,.05))
                    {
                        UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PIRATE RESTRAINT FAILED"));
                        FPlatformMisc::RequestExitWithStatus(false,1);
                        return;
                    }
                }
                UpdateSwingRide(2.1f);
                CheckRideLoop(ActiveSwing == 0 ? TEXT("ParkPirateSwingLoop") : TEXT("ParkPendulumSwingLoop"),
                    SwingAudioSource);
                FVector2D Pixel;
                if (!SwingTarget->IsVisible()
                    || !PC->ProjectWorldLocationToScreen(SwingTarget->GetComponentLocation(),Pixel))
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE SWING TARGET NOT IN VIEW district %d"),CaptureIndex);
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                TouchAim = Pixel;
                Confirm();
                Confirm();
                TouchAim.Reset();
                const double HeadingChange = FMath::Abs(FMath::FindDeltaAngleDegrees(RestHeading, ViewCamera->GetActorRotation().Yaw));
                if (SwingScore != 1 || FVector::DistSquared(AtRest, ViewCamera->GetActorLocation()) < 10000.0
                    || (ActiveSwing == 1 && HeadingChange < 1.0)
                    || (ActiveSwing == 0 && (!PirateHull || PirateHull->GetNumChildrenComponents() == 0
                        || PirateLapBarAngle != 0 || PirateHull->GetRelativeRotation().IsNearlyZero()
                        || !PirateGangways[0]->GetRelativeLocation().Equals(PirateGangwayDeployed[0]-FVector(44,0,0),.05)
                        || !PirateGangways[1]->GetRelativeLocation().Equals(PirateGangwayDeployed[1]+FVector(44,0,0),.05)
                        || !PirateDeckGates[0]->GetRelativeRotation().IsNearlyZero()
                        || !PirateDeckGates[1]->GetRelativeRotation().IsNearlyZero()
                        || !PirateBoardingGates[0]->GetRelativeRotation().IsNearlyZero()
                        || !PirateBoardingGates[1]->GetRelativeRotation().IsNearlyZero())))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE SWING SMOKE FAILED district %d"), CaptureIndex);
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE SWING SCREEN CONFIRM PASSED district %d score=%d"),
                    CaptureIndex,SwingScore);
                const FSwingRide& Rig = SwingRides[ActiveSwing];
                if (ActiveSwing == 1)
                {
                    using namespace OutdoorParkLayout;
                    // At the first full-amplitude peak the camera must follow its gondola seat.
                    UpdateSwingRide(4.2f);
                    const double SeatRadial = FVector::Dist2D(Rig.SeatEye,Rig.GondolaCenter);
                    const double EyeRise = ViewCamera->GetActorLocation().Z-AtRest.Z;
                    const double LoadingStep = Rig.GondolaCenter.Z-GiantPendulumGround.Z-GiantPendulumDeckTop;
                    if (LoadingStep < 60 || LoadingStep > 140 || EyeRise < 490 || SeatRadial < 325
                        || PendulumRestraintAngle != 0
                        || PendulumBoardingSteps->GetForwardVector().Z < .99
                        || !PendulumBoardingGates[0]->GetRelativeRotation().IsNearlyZero()
                        || !PendulumBoardingGates[1]->GetRelativeRotation().IsNearlyZero())
                    {
                        UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PENDULUM LOADING OR SWING FAILED"));
                        FPlatformMisc::RequestExitWithStatus(false,1);
                        return;
                    }
                    UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PENDULUM LOADING AND FULL SWING PASSED"));
                }
                const int32 SampleIndex = ActiveSwing == 1 ? Rig.FirstGondolaPart : 0;
                const FRidePart& Sample = Rig.Parts[SampleIndex];
                if (ActiveSwing == 0)
                {
                    UpdateSwingRide(24.f);
                    if (ActiveSwing != INDEX_NONE || !RideHint->Text.ToString().Contains(TEXT("再玩一次")))
                    {
                        UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PIRATE FINISH DID NOT RETURN TO BOARDING"));
                        FPlatformMisc::RequestExitWithStatus(false,1);
                        return;
                    }
                }
                else
                {
                    StopSwingRide();
                }
                if (bCheckAudio)
                {
                    UpdateParkRideAudio(.1f);
                    if (ParkRideLoop || ParkRideLoopName)
                    {
                        UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARK SWING LOOP DID NOT STOP"));
                        FPlatformMisc::RequestExitWithStatus(false,1);
                        return;
                    }
                    UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARK SWING AUDIO LIFECYCLE PASSED district %d"), CaptureIndex);
                }
                FTransform Stopped;
                if (!Sample.Mesh->GetInstanceTransform(Sample.Instance, Stopped)
                    || !Stopped.Equals(Sample.Rest, 0.05)
                    || (CaptureIndex == 7 && (!PirateHull->GetRelativeTransform().Equals(FTransform::Identity, 0.05)
                        || PirateLapBarAngle != 76 || PirateBoardingSign->Text.ToString() != TEXT("可以登船")
                        || !PirateGangways[0]->GetRelativeLocation().Equals(PirateGangwayDeployed[0],.05)
                        || !PirateGangways[1]->GetRelativeLocation().Equals(PirateGangwayDeployed[1],.05)
                        || !FMath::IsNearlyEqual(PirateBoardingGates[1]->GetRelativeRotation().Yaw,90))))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE SWING RESET FAILED district %d"), CaptureIndex);
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                if (CaptureIndex == 8)
                {
                    const FRidePart& Bar = Rig.Parts[PendulumRestraints[0].FirstPart];
                    FTransform Restored;
                    if (!Bar.Mesh->GetInstanceTransform(Bar.Instance,Restored)
                        || !Restored.Equals(OpenPendulumBar,.05) || PendulumRestraintAngle != 74
                        || !PendulumBoardingSteps->GetRelativeRotation().IsNearlyZero()
                        || !PendulumStepRods[0]->GetRelativeTransform().Equals(DeployedStepRod,.05)
                        || !FMath::IsNearlyEqual(PendulumBoardingGates[1]->GetRelativeRotation().Yaw,90)
                        || PendulumBoardingSign->Text.ToString() != TEXT("可以登车"))
                    {
                        UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PENDULUM BOARDING RESET FAILED"));
                        FPlatformMisc::RequestExitWithStatus(false,1);
                        return;
                    }
                    UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PENDULUM RESTRAINT, GATE AND BOARDING STEP CYCLE PASSED"));
                }
                const bool bPlatformShot = CaptureIndex == 7
                    ? FParse::Param(FCommandLine::Get(),TEXT("ParkCapturePiratePlatform"))
                    : FParse::Param(FCommandLine::Get(),TEXT("ParkCapturePendulumPlatform"));
                const bool bGangwayShot = CaptureIndex == 7
                    && FParse::Param(FCommandLine::Get(),TEXT("ParkCapturePirateGangway"));
                if (bPlatformShot || bGangwayShot)
                {
                    SetView(CaptureIndex);
                    if (bGangwayShot)
                    {
                        const FVector Landing = PirateGangways[0]->GetComponentLocation();
                        const FVector Eye = Landing+FVector(-207,-85,145);
                        ViewCamera->SetActorLocationAndRotation(Eye,(Landing+FVector(54,0,25)-Eye).Rotation());
                        UpdateRideControlVisibility(false,false,0);
                    }
                }
                else
                {
                    StartSwingRide();
                    UpdateSwingRide(1.3f);
                }
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE SWING SMOKE PASSED district %d"), CaptureIndex);
            }
            NextCaptureAt = GetWorld()->GetTimeSeconds() + 0.6;
            return;
        }
        const FString Path = CaptureDirectory / FString::Printf(TEXT("park-%02d.png"), CaptureIndex++);
        FScreenshotRequest::RequestScreenshot(Path, false, false);
        NextCaptureAt = GetWorld()->GetTimeSeconds() + 0.6;
    }
}
