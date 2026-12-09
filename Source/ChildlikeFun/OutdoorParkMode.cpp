#include "OutdoorParkMode.h"
#include "OutdoorParkLayout.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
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
    FColor(241, 232, 219), FColor(234, 235, 235), FColor(166, 213, 219)
};
const TCHAR* RideNames[] = {TEXT("过山车"), TEXT("摩天轮"), TEXT("激流勇进"), TEXT("碰碰车"),
    TEXT("旋转木马"), TEXT("飞椅"), TEXT("海盗船"), TEXT("大摆锤"), TEXT("跳楼机")};
}

AOutdoorParkMode::AOutdoorParkMode()
{
    PrimaryActorTick.bCanEverTick = true;
    ParkRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ParkGround"));
    SetRootComponent(ParkRoot);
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
    SteelSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkBrushedSteel.ParkBrushedSteel"));
    ConcreteSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkGround/M_Aggregate.M_Aggregate"));
    AsphaltSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkGround/M_Asphalt.M_Asphalt"));
    CabinGlass = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkCabinGlass"));
    WaterSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkChannelWater.ParkChannelWater"));
    TurfSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkTurf.ParkTurf"));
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
#if WITH_EDITOR
    bCaptureParkHands = !CaptureDirectory.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureHands"));
#endif
    BuildParkHands();
    if (CaptureDirectory.IsEmpty() || FParse::Param(FCommandLine::Get(), TEXT("ParkCaptureControls")))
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
        || bRecordingChairCanopy || RecordingChair != INDEX_NONE;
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
    const int32 Layer = bMovingPart
        ? -MovingLayer * DistrictBatchSize
        : bLights ? XRLayer + BuildingDistrict * DistrictBatchSize : 0;
    const int32 Key = Layer + int32(Shape) * 32 + int32(Finish);
    auto& Batch = Batches.FindOrAdd(Key);
    if (!Batch)
    {
        Batch = NewObject<UInstancedStaticMeshComponent>(this);
        USceneComponent* MovingRoot = bRecordingCarousel ? CarouselDrive.Get()
            : bRecordingFerrisRim ? FerrisRotor.Get() : bRecordingChairCanopy ? ChairRotor.Get() : nullptr;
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
        else if (!bLights && Finish == EColor::Steel && SteelSurface)
        {
            Base = SteelSurface;
        }
        else if (!bLights && Finish == EColor::Glazing && CabinGlass)
        {
            Base = CabinGlass;
        }
        else if (!bLights && TurfSurface && (Finish == EColor::Lawn || Finish == EColor::Leaf
            || Finish == EColor::Moss || Finish == EColor::DarkLeaf))
        {
            Base = TurfSurface;
        }
        if (Base)
        {
            auto* Color = UMaterialInstanceDynamic::Create(Base, Batch);
            Color->SetVectorParameterValue(TEXT("Tint"), FLinearColor(ParkPalette[int32(Finish)]));
            if (Base == TurfSurface && Finish != EColor::Lawn)
            {
                Color->SetScalarParameterValue(TEXT("Tiling"), 1.0f / 48.0f);
            }
            Color->SetScalarParameterValue(TEXT("Roughness"), Finish == EColor::Water ? 0.20f : Finish == EColor::Wood ? 0.74f : 0.44f);
            Batch->SetMaterial(0, Color);
        }
        Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Batch->SetCastShadow(!bLights && Finish != EColor::IvoryLight && Finish != EColor::Glazing);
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
            Beam(EColor::Steel,Point-Right*1.2,Point+Right*1.2,Width*.67);
            NextTie += 119;
        }
        const FVector Across = FVector::CrossProduct(FVector::UpVector,B-A).GetSafeNormal2D();
        while (NextSupport < End)
        {
            const FVector Top = FMath::Lerp(A, B, (NextSupport-Distance) / Length);
            NextSupport += 560;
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
                if (FVector::DistSquared2D(Top, Nearest) < FMath::Square(290.0) && Nearest.Z < Top.Z - 240)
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
            const double Spread = FMath::Lerp(137.0,302.0,FMath::Clamp(Top.Z/4200.0,0.0,1.0));
            const double Diameter = FMath::Lerp(29.0,57.0,FMath::Clamp(Top.Z/4200.0,0.0,1.0));
            for (double Side : {-1.0,1.0})
            {
                const FVector Anchor = Foot + Across * (Spread * Side);
                Disk(EColor::Concrete, Anchor + FVector(0,0,18), Diameter * 1.6, 36);
                Disk(EColor::Steel, Anchor + FVector(0,0,38), Diameter, 5);
                Tube(EColor::Teal, Anchor + FVector(0,0,40), Top - FVector(0,0,30), Diameter);
            }
            if (Top.Z > 1600)
            {
                const FVector Brace = Foot + FVector(0,0,Top.Z*.55);
                Tube(EColor::Steel, Brace - Across*(Spread*.46), Brace + Across*(Spread*.46), Diameter*.55);
            }
        }
        Distance = End;
    }
}

void AOutdoorParkMode::Tree(FVector Ground, double Scale, bool bPink)
{
    PlantCards(Ground, (bPink ? 441 : 478) * Scale, false);
    if (Ground.SizeSquared2D() > FMath::Square(OutdoorParkLayout::RingRadius + 6500))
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

    auto* Atmosphere = NewObject<USkyAtmosphereComponent>(this);
    Atmosphere->SetupAttachment(ParkRoot);
    Atmosphere->RegisterComponent();
    if (DomeMesh && DomeMaterial)
    {
        auto* Dome = NewObject<UStaticMeshComponent>(this);
        Dome->SetupAttachment(ParkRoot);
        Dome->SetStaticMesh(DomeMesh);
        Dome->SetRelativeScale3D(FVector(450));
        Dome->SetMaterial(0, DomeMaterial);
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
    auto* Haze = NewObject<UExponentialHeightFogComponent>(this);
    Haze->SetupAttachment(ParkRoot);
    Haze->SetFogDensity(0.0045f);
    Haze->SetFogHeightFalloff(0.09f);
    Haze->SetStartDistance(10500.0f);
    Haze->SetFogInscatteringColor(FLinearColor(0.63f, 0.52f, 0.43f));
    Haze->RegisterComponent();

    Box(EColor::Lawn, {0, 0, -70}, {110000, 110000, 105});
    Form(EForm::Cylinder, EColor::Lawn, {0, 0, -15},
        {2 * OutdoorParkLayout::HalfWidth, 2 * OutdoorParkLayout::HalfDepth, 49});
    Disk(EColor::Coral, {0, 0, 12}, 2180, 20);
    Disk(EColor::Concrete, {0, 0, 18}, 2040, 16);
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
        {-11700,3450,0}, {-9900,-7300,0}, {-1700,-10300,0}, {7150,-9900,0},
        {11700,-5200,0}, {16400,380,0}};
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
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Centers); ++Index)
    {
        const FVector In = Centers[Index].GetSafeNormal2D();
        const FRotator Face = (-In).Rotation();
        Portals[Index] = In * 2440 + FVector(0, 0, 148);
        Sign(Portals[Index], RideNames[Index], Face);
        Box(EColor::Wood, Portals[Index] - FVector(0,0,71), {20, 20, 143});
    }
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
    BuildParkScenery();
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
    Box(EColor::Wood,Board+FVector(0,0,75),{13,177,32});
    ParadeDirectoryLabel = Sign(Board+FVector(-9,0,76),TEXT("巡游大道"),FRotator(0,180,0),.77);
}

void AOutdoorParkMode::EnterParadeWalk()
{
    FVector Gate = OutdoorParkLayout::ParadePoint(96);
    Gate.Z = bWasXR ? 0 : 181;
    ViewCamera->SetActorLocationAndRotation(Gate,FRotator(0,-90,0));
    bAwayFromParkDirectory = true;
    bAimingParadeEntry = false;
    ReturnLabel->SetText(FText::FromString(TEXT("回广场")));
    PositionRideControls();
}

void AOutdoorParkMode::SetView(int32 Index)
{
    StopCarousel();
    if (ChairTime >= 0)
    {
        UpdateFlightChairs(18);
    }
    if (TowerTime >= 0)
    {
        MoveTower(0);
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
        BumperTime = 0;
        BumperVelocity = FVector::ZeroVector;
        for (FVector& Offset : BumperRivalOffsets)
        {
            Offset = FVector::ZeroVector;
        }
        PositionBumperRivals();
        BumperCar->SetRelativeLocationAndRotation(BumperCenter+FVector(-370,0,37), FRotator::ZeroRotator);
    }
    FlumeTime = -1;
    bFlumeRiding = false;
    PositionFlumeSpray(-1);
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
            Eye = FVector(-2080, 0, 181);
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
                Eye = FVector(-2080, 0, 0);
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
            RideHint->SetText(FText::FromString(Index == 5 ? TEXT("启动木马") : Index == 6 ? TEXT("乘坐飞椅") : Index == 9 ? TEXT("启动升降") : Index == 2 ? TEXT("登上座舱") : Index == 3 ? TEXT("放船") : Index == 4 ? TEXT("驾驶") : TEXT("乘坐")));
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
    if (ParadeDirectoryLabel)
    {
        bAimingParadeEntry = SelectedView == 0 && HitsRideEntrance(ParadeDirectoryLabel,Origin,Direction);
        ParadeDirectoryLabel->SetTextRenderColor(bAimingParadeEntry ? FColor(255,196,68) : FColor(255,235,191));
    }
    if (ParadeTheatreLabel)
    {
        bAimingParadeTheatre = SelectedView == 0 && ParadeTheatreTime < 0
            && HitsRideEntrance(ParadeTheatreLabel,Origin,Direction);
        ParadeTheatreLabel->SetTextRenderColor(bAimingParadeTheatre ? FColor(255,196,68) : FColor(255,235,191));
    }
    bAimingFlumeBoard = false;
    for (auto* Label : {FlumeBoardSign.Get(), FlumeDockBoardSign.Get()})
    {
        if (Label)
        {
            const bool bHit = (SelectedView == 0 || SelectedView == 3) && FlumeTime < 0
                && HitsRideEntrance(Label, Origin, Direction);
            Label->SetTextRenderColor(bHit ? FColor(255,196,68) : FColor(255,235,191));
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
    bAimSwingTarget = SwingTarget && SwingTarget->IsVisible()
        && ((SwingTarget->GetComponentLocation() - Origin).GetSafeNormal() | Direction) > 0.996;
    const bool bStationAction = (SelectedView != 5 || CarouselTime < 0)
        && (SelectedView != 6 || ChairTime < 0)
        && (SelectedView != 9 || TowerTime < 0 || (TowerTime >= 8 && TowerTime < 12));
    bAimSwingBoard = bStationAction && (SelectedView != 2 || FerrisTime < 0) && ActiveSwing == INDEX_NONE
        && !bCoasterActive && FlumeTime < 0 && !bBumperDriving && HitsControl(RideHint, Origin, Direction, RideWidth);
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
    if (bAimingReturn)
    {
        GoBack();
    }
    else if (bAimingParadeEntry)
    {
        EnterParadeWalk();
    }
    else if (bAimingParadeTheatre)
    {
        StartParadeTheatre();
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
        const int32 Horse = CarouselBoardDeck == 0 ? 6 : 17;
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
        else if (bCoasterActive && !bEffectVisible && CoasterDistance > CoasterDistances.Last() * 0.10)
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
            TowerTime = 0;
            RideHint->SetText(FText::FromString(TEXT("正在上升")));
        }
        else if (bAimSwingBoard && TowerTime >= 8 && TowerTime < 12)
        {
            TowerTime = 12;
        }
    }
    else if (SelectedView != 0)
    {
        ToggleEffect();
    }
}

void AOutdoorParkMode::GoBack()
{
    if (SelectedView == 0 && bAwayFromParkDirectory)
    {
        SetView(0);
        return;
    }
    if (ActiveSwing != INDEX_NONE || bCoasterSeated || FerrisTime >= 0 || bBumperDriving || bFlightChairSeated || bFlumeRiding || CarouselMountedHorse != INDEX_NONE)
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
        SetView(0);
        ViewCamera->SetActorTransform(Destination);
        bAwayFromParkDirectory = true;
        ReturnLabel->SetText(FText::FromString(TEXT("回广场")));
        PositionRideControls();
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
    for (int32 Index = 0; Index < Rig.Parts.Num(); ++Index)
    {
        const FRidePart& Part = Rig.Parts[Index];
        FTransform Pose = Part.Rest;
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
    SwingScore = 0;
    LastSwingGate = INDEX_NONE;
    if (!SwingTarget)
    {
        SwingTarget = NewObject<UStaticMeshComponent>(this);
        SwingTarget->SetupAttachment(ParkRoot);
        SwingTarget->SetStaticMesh(Forms[int32(EForm::Sphere)]);
        SwingTarget->SetRelativeScale3D(FVector(0.54));
        SwingTarget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        SwingTarget->SetCastShadow(false);
        if (LightSurface)
        {
            auto* Material = UMaterialInstanceDynamic::Create(LightSurface, SwingTarget);
            Material->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.10f, 1.6f, 2.7f));
            SwingTarget->SetMaterial(0, Material);
        }
        SwingTarget->RegisterComponent();
    }
    UpdateSwingRide(0);
}

void AOutdoorParkMode::StopSwingRide()
{
    if (ActiveSwing != INDEX_NONE)
    {
        ApplySwingPose(ActiveSwing, 0);
        ActiveSwing = INDEX_NONE;
    }
    SwingGate = INDEX_NONE;
    bSwingBraking = false;
    bAimSwingTarget = false;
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
    SwingElapsed += DeltaSeconds;
    const double Period = ActiveSwing == 0 ? 7.2 : 8.4;
    const double Phase = SwingElapsed / Period;
    constexpr double ActiveSeconds = 20.0;
    constexpr double BrakeSeconds = 4.0;
    if (SwingElapsed >= ActiveSeconds + BrakeSeconds)
    {
        const int32 Result = SwingScore;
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
    const double MaxAngle = ActiveSwing == 0 ? 25.0 : 32.0;
    const double Angle = MaxAngle * Wave * Envelope;
    const double SpinAngle = ActiveSwing == 1 ? 360.0 * FMath::SmoothStep(0.0, ActiveSeconds + BrakeSeconds, SwingElapsed) : 0.0;
    ApplySwingPose(ActiveSwing, Angle, SpinAngle);
    const FSwingRide& Rig = SwingRides[ActiveSwing];
    const FQuat Swing(FVector::ForwardVector, FMath::DegreesToRadians(Angle));
    const FQuat Spin(FVector::UpVector, FMath::DegreesToRadians(SpinAngle));
    const FVector SeatEye = Rig.GondolaCenter + Spin.RotateVector(Rig.SeatEye - Rig.GondolaCenter);
    const FVector Eye = Rig.Pivot + Swing.RotateVector(SeatEye - Rig.Pivot);
    const FRotator Heading(0, ActiveSwing == 0 ? -90 : 180 + SpinAngle, 0);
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
        SwingTarget->SetWorldLocation(Eye + Heading.RotateVector(FVector(305, 105 * Side, 47)));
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
        if (USoundBase* Bell = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Bell.Bell")))
        {
            UGameplayStatics::PlaySound2D(this, Bell, 0.66f, 1.0f + 0.08f * SwingScore);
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
        const int32 Target = bAimingReturn ? 0 : FocusedView != INDEX_NONE ? FocusedView
            : FocusedStar != INDEX_NONE ? 10 + FocusedStar : bAimSwingBoard ? 20
            : bAimingFlumeBoard ? 21 : bAimingBumperBoard ? 22
            : CarouselBoardDeck != INDEX_NONE ? 23 + CarouselBoardDeck : bAimingParadeEntry ? 25
            : bAimingParadeTheatre ? 26 : INDEX_NONE;
        if (Target != DwellTarget)
        {
            TargetSeconds = 0;
            DwellTarget = Target;
        }
        if (bHeadAimArmed && Target != INDEX_NONE)
        {
            TargetSeconds += FMath::Min(DeltaSeconds, 0.1f);
            if (TargetSeconds >= 1.2f)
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
    UpdateBumperCar(DeltaSeconds);
    UpdateFerrisWheel(DeltaSeconds);
    UpdateFlume(DeltaSeconds);
    UpdateFlightChairs(DeltaSeconds);
    UpdateCarousel(DeltaSeconds);
    UpdateTower(DeltaSeconds);
    UpdateSwingRide(DeltaSeconds);
    UpdateCoaster(DeltaSeconds);
    if (!CaptureDirectory.IsEmpty() && GetWorld()->GetTimeSeconds() >= NextCaptureAt)
    {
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
        const FView ParadeViews[] = {
            {FVector(-25070,0,181),FVector(-19210,0,380)},
            {ParadeView(OutdoorParkLayout::ParadeTheatreSection,60,2020).Eye + FVector(-480,-355,0),ParadeView(OutdoorParkLayout::ParadeTheatreSection,60,2020).LookAt},
            ParadeView(OutdoorParkLayout::ParadeWaterGardenSection,1060,1360),
            ParadeView(120,1250,170),
            {FVector(-13590,16330,181),FVector(-13540,12130,700)},
            {FVector(22700,6890,181),FVector(15820,4590,490)}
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
                TowerTime = 8.1;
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
            const auto WalkAvenue = [&](TConstArrayView<FVector> Axis, int32 Ride)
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
                return FVector::DistSquared2D(Previous,Views[Ride].Eye) < 1 ? AvenueLength : 0.0;
            };
            const double GardenLength = WalkAvenue(OutdoorParkLayout::GardenAvenue,6);
            const double ThrillLength = WalkAvenue(OutdoorParkLayout::ThrillAvenue,7);
            if (GardenLength < 8500 || ThrillLength < 9500)
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE OUTER AVENUE FAILED: %.1f, %.1f meters"),GardenLength/100,ThrillLength/100);
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE OUTER AVENUE PASSED: %.1f + %.1f meters"),GardenLength/100,ThrillLength/100);
            using namespace OutdoorParkLayout;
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
            const FVector DirectoryEye(-2080,0,181);
            const FTransform BeforeShortcut = ViewCamera->GetActorTransform();
            if (!HitsRideEntrance(ParadeDirectoryLabel,DirectoryEye,
                (ParadeDirectoryLabel->GetComponentLocation()-DirectoryEye).GetSafeNormal()))
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARADE DIRECTORY TARGET FAILED"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            EnterParadeWalk();
            if (!ViewCamera->GetActorLocation().Equals(ParadePoint(96)+EyeHeight) || !bAwayFromParkDirectory)
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARADE DIRECTORY DESTINATION FAILED"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            GoBack();
            if (bAwayFromParkDirectory)
            {
                UE_LOG(LogTemp,Error,TEXT("CHILDLIKE PARADE DIRECTORY RETURN FAILED"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            ViewCamera->SetActorTransform(BeforeShortcut);
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARADE DIRECTORY SHORTCUT PASSED"));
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
                SeatCoaster();
                const FVector AtRest = ViewCamera->GetActorLocation();
                const FCoasterCar& Lead = CoasterCars[UE_ARRAY_COUNT(CoasterCars)-1];
                if (!bCoasterSeated || bCoasterActive || CoasterGateAngle != 75
                    || CoasterRestraintAngle != CoasterRestraintOpen || Lead.Restraints.Num() != 3)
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
                if (!FMath::IsNearlyZero(CoasterDistance) || CoasterRestraintAngle >= CoasterRestraintOpen
                    || CoasterRestraintAngle <= 0 || Lead.Restraints[0]->GetRelativeRotation().Pitch <= 0)
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE COASTER STATION INTERLOCK FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                UpdateCoaster(4.5f);
                if (!bCoasterActive || CoasterGateAngle != 0 || CoasterRestraintAngle != 0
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
                while (bCoasterActive && Steps++ < 1000)
                {
                    UpdateCoaster(.1f);
                }
                if (bCoasterSeated || bCoasterActive || CoasterGateAngle != 75
                    || CoasterRestraintAngle != CoasterRestraintOpen
                    || !Lead.Body->GetRelativeTransform().Equals(Lead.RestFrame,.05))
                {
                    UE_LOG(LogTemp,Error,TEXT("CHILDLIKE COASTER RESET SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE COASTER TRAIN SMOKE PASSED: %.1f meters, %.1f seconds after boarding"),
                    CoasterDistances.Last()/100,5+Steps*.1);
                const bool bSeatShot = FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureCoasterSeat"));
                SeatCoaster();
                if (!bSeatShot)
                {
                    StartCoaster();
                    UpdateCoaster(8.0f);
                }
            }
            if (CaptureIndex == 2)
            {
                const FVector FerrisGround(FerrisHub.X, FerrisHub.Y, 181);
                WalkupReturnPose = FTransform(FerrisGround + OutdoorParkLayout::FerrisEntryPath[UE_ARRAY_COUNT(OutdoorParkLayout::FerrisEntryPath)-1]);
                WalkupRide = 2;
                const FRidePart& Cabin = FerrisCabins[FerrisBoardingCabin].Parts[0];
                StartFerrisRide();
                UpdateFerrisWheel(FerrisRiseSeconds);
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
                if (FParse::Param(FCommandLine::Get(), TEXT("ParkCaptureFerrisSeat")))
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
                UpdateFlume(FlumeCruiseSeconds*.58);
                const bool bCruised = FVector::Dist2D(FlumeBoat->GetRelativeLocation(), FlumeCruise[0]) > 4300
                    && FMath::Abs(FlumeBoat->GetRelativeLocation().Z - FlumeCruise[0].Z) < 20;
                UpdateFlume(FlumeCruiseSeconds*.42 + FlumeLiftSeconds*.61);
                const bool bLifted = FlumeBoat->GetRelativeLocation().Z > FlumeLiftStart.Z + 675;
                UpdateFlume(SplashAt - FlumeTime + .25);
                const bool bSplashed = FlumeMist && FlumeMist->IsVisible() && FlumeFoam && FlumeFoam->IsVisible()
                    && FlumeBoat->GetRelativeLocation().X < FlumeStart.X - 1800;
                UpdateFlume(FlumeReturnSeconds + 1);
                if (!bCruised || !bLifted || !bSplashed || FlumeTime >= 0 || FlumeMist->IsVisible() || FlumeFoam->IsVisible()
                    || !FlumeBoat->GetRelativeLocation().Equals(FlumeCruise[0], 0.05)
                    || FVector::Distance(FlumeCruise[0],FlumeReturn.Last()) > .05 || Length < 23500)
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE FLUME COURSE SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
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
                UpdateFlume(SplashAt - FlumeTime + FlumeReturnSeconds + 1);
                if (bFlumeRiding || SelectedView != 3 || !ViewCamera->GetActorLocation().Equals(AtShore, .05))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE FLUME RIDER RETURN FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                if (FParse::Param(FCommandLine::Get(), TEXT("ParkCaptureFlumeSeat")))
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
                    Length/100, SplashAt + FlumeReturnSeconds);
            }
            if (CaptureIndex == 4)
            {
                if (!BumperCar || BumperRivals.Num() < 4)
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE BUMPER CARS MISSING"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                WalkupRide = 4;
                WalkupReturnPose = FTransform(BumperCenter + FVector(-1020,-86,181));
                StartBumperDrive();
                BumperCar->SetRelativeLocation(BumperCenter + FVector(529,797,37));
                BumperVelocity = FVector(221,0,0);
                UpdateBumperCar(.04);
                const bool bRebounded = FMath::IsNearlyEqual(
                    BumperCar->GetRelativeLocation().X,BumperCenter.X+530,.05)
                    && BumperVelocity.X < 0;
                const FVector Rival = BumperRivals[0]->GetRelativeLocation();
                BumperCar->SetRelativeLocation(Rival - FVector(141,0,0));
                BumperVelocity = FVector(225,0,0);
                UpdateBumperCar(.04);
                const bool bBump = BumperRivalOffsets[0].Size2D() > 10
                    && FVector::Dist2D(BumperCar->GetRelativeLocation(),BumperRivals[0]->GetRelativeLocation()) >= 150.99;
                GoBack();
                if (!bRebounded || !bBump || bBumperDriving || SelectedView != 4
                    || !BumperCar->GetRelativeLocation().Equals(BumperCenter + FVector(-370,0,37),.05))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE BUMPER DRIVE SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                GoBack();
                const FVector Exit = BumperCenter + FVector(0,0,181) + OutdoorParkLayout::BumperExitPath[0];
                if (SelectedView != 0 || !ViewCamera->GetActorLocation().Equals(Exit,.05))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE BUMPER DRIVE EXIT FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                SetView(4);
                if (FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureBumperSeat")))
                {
                    StartBumperDrive();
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
                if (CarouselHorses.Num() != 22)
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE CAROUSEL MOUNTS MISSING"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                StartCarousel();
                UpdateCarousel(10);
                const bool bTurned = FMath::Abs(CarouselDrive->GetRelativeRotation().Yaw) > 50
                    && ViewCamera->GetActorTransform().Equals(AtGate,.05);
                UpdateCarousel(18);
                double LowerEye = 0;
                for (int32 Horse : {6,17})
                {
                    StartCarousel(Horse);
                    const FVector Seated = ViewCamera->GetActorLocation();
                    const USceneComponent* Mount = CarouselHorses[Horse].Get();
                    UpdateCarousel(10);
                    const FVector RiderEye = ViewCamera->GetActorLocation();
                    const FVector ReturnRay = (ReturnLabel->GetComponentLocation()-RiderEye).GetSafeNormal();
                    if (!bTurned || CarouselMountedHorse != Horse
                        || !HitsControl(ReturnLabel,RiderEye,ReturnRay,ReturnWidth)
                        || FMath::Abs(Mount->GetRelativeLocation().Z - CarouselRestHeights[Horse]) < 6
                        || FVector::DistSquared2D(Seated,ViewCamera->GetActorLocation()) < FMath::Square(340.0))
                    {
                        UE_LOG(LogTemp, Error, TEXT("CHILDLIKE CAROUSEL RIDER POSE FAILED"));
                        FPlatformMisc::RequestExitWithStatus(false, 1);
                        return;
                    }
                    if (Horse == 6)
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
                        UpdateCarousel(18);
                    }
                    if (!ViewCamera->GetActorTransform().Equals(AtGate,.05) || CarouselTime >= 0
                        || !CarouselDrive->GetRelativeRotation().IsNearlyZero()
                        || !FMath::IsNearlyEqual(Mount->GetRelativeLocation().Z,CarouselRestHeights[Horse]))
                    {
                        UE_LOG(LogTemp, Error, TEXT("CHILDLIKE CAROUSEL RETURN FAILED"));
                        FPlatformMisc::RequestExitWithStatus(false, 1);
                        return;
                    }
                }
                if (FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureCarouselSeat")))
                {
                    StartCarousel(17);
                    UpdateCarousel(8.2f);
                }
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE CAROUSEL TWO DECKS SMOKE PASSED"));
            }
            if (CaptureIndex == 6)
            {
                const FRidePart& Seat = FlightChairs[0].Parts.Last();
                const FTransform Station = ViewCamera->GetActorTransform();
                StartFlightChairs();
                const FVector Boarded = ViewCamera->GetActorLocation();
                UpdateFlightChairs(7);
                FTransform Raised;
                const bool bSwungOut = bFlightChairSeated && Seat.Mesh->GetInstanceTransform(Seat.Instance, Raised)
                    && Raised.GetLocation().Z > Seat.Rest.GetLocation().Z + 35
                    && FVector::DistSquared(Boarded, ViewCamera->GetActorLocation()) > 10000
                    && FMath::IsNearlyZero(ViewCamera->GetActorRotation().Roll);
                UpdateFlightChairs(11);
                FTransform Stopped;
                if (!bSwungOut || ChairTime >= 0 || !ChairRotor->GetRelativeRotation().IsNearlyZero()
                    || bFlightChairSeated || !ViewCamera->GetActorTransform().Equals(Station, 0.05)
                    || !Seat.Mesh->GetInstanceTransform(Seat.Instance, Stopped) || !Stopped.Equals(Seat.Rest, 0.05))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE FLIGHT CHAIRS SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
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
                if (FParse::Param(FCommandLine::Get(), TEXT("ParkCaptureChairSeat")))
                {
                    StartFlightChairs();
                }
                else
                {
                    ChairTime = 0;
                }
                UpdateFlightChairs(8);
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE FLIGHT CHAIRS SMOKE PASSED"));
            }
            if (CaptureIndex == 9)
            {
                TowerTime = 0;
                UpdateTower(8);
                FTransform Pose;
                const FRidePart& Seat = TowerSeats.Last();
                const bool bRaised = Seat.Mesh->GetInstanceTransform(Seat.Instance, Pose)
                    && Pose.GetLocation().Z > Seat.Rest.GetLocation().Z + 2500;
                UpdateTower(6);
                if (!bRaised || TowerTime >= 0 || !Seat.Mesh->GetInstanceTransform(Seat.Instance, Pose) || !Pose.Equals(Seat.Rest))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE TOWER SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE TOWER SMOKE PASSED"));
            }
            if ((CaptureIndex == 7 || CaptureIndex == 8)
                && FParse::Param(FCommandLine::Get(), TEXT("ParkCaptureSwing")))
            {
                StartSwingRide();
                const FVector AtRest = ViewCamera->GetActorLocation();
                const double RestHeading = ViewCamera->GetActorRotation().Yaw;
                UpdateSwingRide(2.1f);
                bAimSwingTarget = true;
                ConfirmSwingRide();
                ConfirmSwingRide();
                const double HeadingChange = FMath::Abs(FMath::FindDeltaAngleDegrees(RestHeading, ViewCamera->GetActorRotation().Yaw));
                if (SwingScore != 1 || FVector::DistSquared(AtRest, ViewCamera->GetActorLocation()) < 10000.0
                    || (ActiveSwing == 1 && HeadingChange < 1.0)
                    || (ActiveSwing == 0 && (!PirateHull || PirateHull->GetNumChildrenComponents() == 0
                        || PirateHull->GetRelativeRotation().IsNearlyZero())))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE SWING SMOKE FAILED district %d"), CaptureIndex);
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                const FSwingRide& Rig = SwingRides[ActiveSwing];
                const int32 SampleIndex = ActiveSwing == 1 ? Rig.FirstGondolaPart : 0;
                const FRidePart& Sample = Rig.Parts[SampleIndex];
                StopSwingRide();
                FTransform Stopped;
                if (!Sample.Mesh->GetInstanceTransform(Sample.Instance, Stopped)
                    || !Stopped.Equals(Sample.Rest, 0.05)
                    || (CaptureIndex == 7 && !PirateHull->GetRelativeTransform().Equals(FTransform::Identity, 0.05)))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE SWING RESET FAILED district %d"), CaptureIndex);
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                StartSwingRide();
                UpdateSwingRide(1.3f);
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
