#include "OutdoorParkMode.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InputComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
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
constexpr int32 DistrictBatchSize = 128;
constexpr FColor ParkPalette[] = {
    FColor(201, 162, 124), FColor(244, 221, 178), FColor(219, 184, 148),
    FColor(182, 72, 58), FColor(49, 113, 111), FColor(214, 164, 78),
    FColor(55, 77, 128), FColor(152, 155, 159), FColor(66, 148, 172),
    FColor(110, 130, 67), FColor(80, 106, 46), FColor(119, 139, 63),
    FColor(209, 131, 145), FColor(130, 235, 245), FColor(154, 99, 77),
    FColor(57, 77, 47), FColor(204, 92, 123), FColor(255, 209, 140), FColor(245, 240, 234)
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
    if (CaptureDirectory.IsEmpty())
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
    const bool bMovingPart = RecordingSwing != INDEX_NONE || bRecordingTower || bRecordingCarousel;
    const int32 Layer = bMovingPart
        ? -(RecordingSwing != INDEX_NONE ? RecordingSwing + 1 : bRecordingTower ? 4 : 5) * DistrictBatchSize
        : bLights ? XRLayer + BuildingDistrict * DistrictBatchSize : 0;
    const int32 Key = Layer + int32(Shape) * 32 + int32(Finish);
    auto& Batch = Batches.FindOrAdd(Key);
    if (!Batch)
    {
        Batch = NewObject<UInstancedStaticMeshComponent>(this);
        Batch->SetupAttachment(bRecordingCarousel ? CarouselDrive.Get() : ParkRoot.Get());
        if (bRecordingCarousel)
        {
            Batch->SetRelativeLocation(-CarouselDrive->GetRelativeLocation());
        }
        if (bMovingPart)
        {
            Batch->SetMobility(EComponentMobility::Movable);
        }
        Batch->SetStaticMesh(Mesh);
        UMaterialInterface* Base = bLights || Finish == EColor::IvoryLight ? LightSurface.Get() : Surface.Get();
        if (!bLights && Finish == EColor::Wood && OakSurface)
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
        Batch->SetCastShadow(!bLights && Finish != EColor::IvoryLight);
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
}

void AOutdoorParkMode::Box(EColor Finish, FVector Location, FVector Dimensions, FRotator Rotation)
{
    Form(EForm::Cube, Finish, Location, Dimensions, Rotation);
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
            Box(EColor::Cream, Foot + FVector(0, 0, 28), {38, 38, 56});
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

void AOutdoorParkMode::Track(TConstArrayView<FVector> Path, double Spacing, EColor Rail, bool bSupports, double Width)
{
    for (int32 Index = 1; Index < Path.Num(); ++Index)
    {
        const FVector A = Path[Index - 1];
        const FVector B = Path[Index];
        const FVector Right = FVector::CrossProduct(FVector::UpVector, B - A).GetSafeNormal() * (Spacing * 0.5);
        Tube(Rail, A - Right, B - Right, Width);
        Tube(Rail, A + Right, B + Right, Width);
        if (Index % 2 == 0)
        {
            Beam(EColor::Steel, A - Right * 1.2, A + Right * 1.2, Width * 0.68);
        }
        if (bSupports && Index % 5 == 0 && A.Z > 105.0)
        {
            const FVector Foot(A.X, A.Y, 0);
            for (double Side : {-1.0, 1.0})
            {
                const FVector Anchor = Foot + Right * (2.4 * Side);
                Disk(EColor::Paving, Anchor + FVector(0,0,18), 42, 36);
                Disk(EColor::Steel, Anchor + FVector(0,0,38), 28, 5);
                Tube(EColor::Teal, Anchor + FVector(0,0,40), A, 28);
            }
        }
    }
}

void AOutdoorParkMode::Tree(FVector Ground, double Scale, bool bPink)
{
    // Orthogonal views of the same scanned tree share two draw batches for the whole park.
    const double Height = (bPink ? 441 : 478) * Scale;
    const double Angle = FMath::Fmod(Ground.X * .19 + Ground.Y * .07, 360.0);
    for (int32 View = 0; View < 2; ++View)
    {
        if (!TreeCards[View])
        {
            auto* Cards = NewObject<UInstancedStaticMeshComponent>(this);
            Cards->SetupAttachment(ParkRoot);
            Cards->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane")));
            Cards->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, View == 0
                ? TEXT("/Game/RealScenery/Foliage/M_Tree0") : TEXT("/Game/RealScenery/Foliage/M_Tree1")));
            Cards->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Cards->SetCastShadow(false);
            Cards->RegisterComponent();
            TreeCards[View] = Cards;
        }
        TreeCards[View]->AddInstance(FTransform(FRotator(0, Angle + View * 90, 90),
            Ground + FVector(0,0,Height * .49), FVector(Height / 100)));
    }
}

void AOutdoorParkMode::Sign(FVector Location, const TCHAR* Caption, FRotator Facing)
{
    Box(EColor::Teal, Location, {23, 198, 58}, Facing);
    auto* Label = NewObject<UTextRenderComponent>(this);
    Label->SetupAttachment(ParkRoot);
    Label->SetRelativeLocationAndRotation(Location + Facing.Vector() * 13, Facing);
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
}

void AOutdoorParkMode::AssemblePark()
{
    auto* Sun = NewObject<UDirectionalLightComponent>(this);
    Sun->SetupAttachment(ParkRoot);
    Sun->SetRelativeRotation(FRotator(-21, 37, 0));
    Sun->SetIntensity(3.1f);
    Sun->SetLightColor(FLinearColor(FColor(255, 241, 220)));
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
    Ambient->SetIntensity(1.1f);
    Ambient->SetCastShadows(false);
    Ambient->RegisterComponent();
    auto* Haze = NewObject<UExponentialHeightFogComponent>(this);
    Haze->SetupAttachment(ParkRoot);
    Haze->SetFogDensity(0.007f);
    Haze->SetFogHeightFalloff(0.09f);
    Haze->SetStartDistance(6400.0f);
    Haze->SetFogInscatteringColor(FLinearColor(0.63f, 0.52f, 0.43f));
    Haze->RegisterComponent();

    Box(EColor::Lawn, {0, 0, -70}, {110000, 110000, 105});
    Form(EForm::Cylinder, EColor::Lawn, {0, 0, -22}, {26000, 20200, 60});
    Form(EForm::Cylinder, EColor::Lawn, {0, 0, -15}, {23000, 18300, 49});
    Disk(EColor::Coral, {0, 0, 12}, 2180, 20);
    Disk(EColor::Cream, {0, 0, 18}, 2040, 16);
    Disk(EColor::Paving, {0, 0, 26}, 1710, 14);
    Disk(EColor::Cream, {0, 0, 62}, 610, 64);
    Disk(EColor::Water, {0, 0, 101}, 550, 12);
    Disk(EColor::Cream, {0, 0, 148}, 115, 85);
    for (int32 Index = 0; Index < 16; ++Index)
    {
        const double A = UE_DOUBLE_TWO_PI * Index / 16.0;
        const FVector Rim(492 * FMath::Cos(A), 492 * FMath::Sin(A), 107);
        Form(EForm::Sphere, EColor::Blossom, Rim, {72, 72, 66});
        Beam(EColor::Water, Rim * FVector(0.56, 0.56, 1), Rim * FVector(0.35, 0.35, 1) + FVector(0, 0, 115), 10);
    }
    Beam(EColor::Water, {0, 0, 178}, {0, 0, 360}, 18);
    for (int32 Index = 0; Index < 48; ++Index)
    {
        const double A = UE_DOUBLE_TWO_PI * Index / 48.0;
        const double B = UE_DOUBLE_TWO_PI * (Index + 1) / 48.0;
        const FVector Here(12200 * FMath::Cos(A), 9550 * FMath::Sin(A), 0);
        const FVector Next(12200 * FMath::Cos(B), 9550 * FMath::Sin(B), 0);
        Beam(EColor::Cream, Here + FVector(0,0,85), Next + FVector(0,0,85), 60);
        Tree(Here * 0.95, 1.05 + 0.43 * FMath::Square(FMath::Sin(Index * 2.41)), Index % 6 == 0);
    }

    const FVector Centers[] = {{2800, 5700, 0}, {6700, 4600, 0}, {-3750, 5930, 0},
        {-6100, 3100, 0}, {-5300, -5660, 0}, {-650, -6720, 0}, {4170, -5650, 0},
        {6710, -950, 0}, {10100, 1750, 0}};
    void (AOutdoorParkMode::* const Builders[])(FVector) = {
        &AOutdoorParkMode::BuildCoaster, &AOutdoorParkMode::BuildFerrisWheel, &AOutdoorParkMode::BuildLogFlume,
        &AOutdoorParkMode::BuildBumperCars, &AOutdoorParkMode::BuildCarousel, &AOutdoorParkMode::BuildSwingRide,
        &AOutdoorParkMode::BuildPirateShip, &AOutdoorParkMode::BuildGiantPendulum, &AOutdoorParkMode::BuildDropTower};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Builders); ++Index)
    {
        BuildingDistrict = Index + 1;
        (this->*Builders[Index])(Centers[Index]);
    }

    Pavilion({-10450, 0, 0}, {590, 3700}, 430, EColor::Teal);
    Sign({-10840, 0, 362}, TEXT("童年乐园"));
    Box(EColor::Cream, {-10450, 0, 9}, {1450, 2350, 22});
    for (double Side : {-1.0, 1.0})
    {
        const FVector Booth(-10480, Side * 1240, 0);
        Box(EColor::Wood, Booth + FVector(0,0,130), {380, 397, 260});
        Box(EColor::Teal, Booth + FVector(-196,0,200), {16, 270, 105});
        Box(EColor::Gold, Booth + FVector(-178,0,256), {120, 419, 18});
        for (int32 Lane = 0; Lane < 5; ++Lane)
        {
            const double Y = Side * (110 + Lane * 180);
            Fence(FVector(-11070, Y, 12), FVector(-10270, Y, 12), 94);
        }
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Centers); ++Index)
    {
        const FVector C = Centers[Index];
        const FVector In = C.GetSafeNormal2D();
        const FVector Side = FVector::CrossProduct(FVector::UpVector, In);
        const FRotator Face = (-In).Rotation();
        Portals[Index] = In * 2440 + FVector(0, 0, 148);
        Sign(Portals[Index], RideNames[Index], Face);
        Box(EColor::Wood, Portals[Index] - FVector(0,0,71), {20, 20, 143});
        const FVector PathStart = In * 2130;
        const FVector PathEnd = C * 0.94;
        const FVector PathDelta = PathEnd - PathStart;
        Box(EColor::Paving, (PathStart + PathEnd) / 2 + FVector(0,0,14), {PathDelta.Size() + 80, 570, 9}, PathDelta.Rotation());
        for (double Direction : {-1.0, 1.0})
        {
            const FVector Bed = In * 3000 + Direction * Side * 390;
            Disk(EColor::Cream, Bed + FVector(0,0,36), 180, 64);
            Tree(Bed + FVector(0, 0, 65), 0.72, Index % 3 == 0);
            for (int32 Step = 0; Step < 4; ++Step)
            {
                const FVector Grove = FMath::Lerp(In * 3240, C * 0.90, (Step + 0.35) / 4.0)
                    + Side * Direction * (650 + FMath::Sin(Step * 1.9 + Index) * 133);
                bool bOnViewingApproach = false;
                for (int32 ViewIndex : {1, 7, 8})
                {
                    const FView& View = Views[ViewIndex];
                    const FVector Forward = (View.LookAt - View.Eye).GetSafeNormal2D();
                    const FVector Offset = Grove - View.Eye;
                    const double Depth = FVector::DotProduct(Offset, Forward);
                    const double Lateral = FVector::CrossProduct(Offset, Forward).Z;
                    bOnViewingApproach |= Depth > -300 && Depth < 2450 && FMath::Abs(Lateral) < 520;
                }
                if (bOnViewingApproach)
                {
                    continue;
                }
                Disk(EColor::Lawn, Grove + FVector(0,0,19), 245, 28);
                Tree(Grove + FVector(0,0,27), 1.1 + FMath::Sin(Index + Step * 0.77) * 0.26, (Index + Step) % 4 == 0);
                Form(EForm::Sphere, EColor::Moss, Grove + Side * 113 + FVector(0,0,74), {168,177,120});
            }
        }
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
    BuildParkScenery();
    BuildDirectory();
    Views[0] = {{-15900, -420, 6990}, {-850, 0, 455}};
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
        Box(EColor::Teal, Tile, {5, 82, 33});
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
}

void AOutdoorParkMode::SetView(int32 Index)
{
    if (CarouselTime >= 0)
    {
        CarouselDrive->SetRelativeRotation(FRotator::ZeroRotator);
        CarouselTime = -1;
    }
    if (TowerTime >= 0)
    {
        MoveTower(0);
        TowerTime = -1;
    }
    StopSwingRide();
    StopCoaster();
    if (bEffectVisible)
    {
        ToggleEffect();
    }
    ResetConstellation();
    SelectedView = Index;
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
            const bool bXR = UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled();
            const FVector Panel = Eye + Rotation.RotateVector(FVector(155, -62, bXR ? 103 : -45));
            ReturnLabel->SetWorldLocationAndRotation(Panel, (Eye - Panel).Rotation());
            ReturnLabel->SetText(FText::FromString(Index == 0 ? TEXT("回到家中") : TEXT("回广场")));
            RideHint->SetWorldLocationAndRotation(Panel + Rotation.RotateVector(FVector(0, 94, 0)), (Eye - Panel).Rotation());
            RideHint->SetVisibility(Index == 1 || Index == 2 || Index == 7 || Index == 8 || Index == 9 || Index == 5);
            RideHint->SetText(FText::FromString(Index == 5 ? TEXT("启动木马") : Index == 9 ? TEXT("启动升降") : Index == 2 ? TEXT("看向星星 · 捏合连线  0 / 3") : TEXT("乘坐 · 捏合确认")));
        }
    }
    if (Index == 2)
    {
        ToggleEffect();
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
        const FVector HandRay = EmulatorHandPoint - Origin;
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
                    MouseMovedAt = GetWorld()->GetTimeSeconds();
                }
                LastMouse = Position;
            }
        }
        FVector MouseOrigin, MouseDirection;
        const bool bScreenAim = TouchAim.IsSet()
            ? PC->DeprojectScreenPositionToWorld(TouchAim->X, TouchAim->Y, MouseOrigin, MouseDirection)
            : (!bEmulator || GetWorld()->GetTimeSeconds() - MouseMovedAt < 2.0) && PC->DeprojectMousePositionToWorld(MouseOrigin, MouseDirection);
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
    FocusedView = INDEX_NONE;
    FocusedStar = INDEX_NONE;
    bAimingReturn = ReturnLabel && ((ReturnLabel->GetComponentLocation() - Origin).GetSafeNormal() | Direction) > 0.994;
    bAimSwingTarget = SwingTarget && SwingTarget->IsVisible()
        && ((SwingTarget->GetComponentLocation() - Origin).GetSafeNormal() | Direction) > 0.996;
    bAimSwingBoard = RideHint && RideHint->IsVisible()
        && ((RideHint->GetComponentLocation() - Origin).GetSafeNormal() | Direction) > 0.985;
    if (RideHint && RideHint->IsVisible())
    {
        RideHint->SetTextRenderColor(bAimSwingBoard ? FColor(255, 207, 88) : FColor::White);
    }
    if (ReturnLabel)
    {
        ReturnLabel->SetTextRenderColor(bAimingReturn ? FColor(255,207,88) : FColor(255,245,216));
    }
    double Best = 0.996;
    if (SelectedView == 0)
    {
        for (int32 Index = 0; Index < DirectoryLabels.Num(); ++Index)
        {
            auto* Label = DirectoryLabels[Index].Get();
            const FVector Center = Label->GetComponentLocation();
            bool bHit = false;
            if (Direction.X > UE_SMALL_NUMBER)
            {
                const double Distance = (Center.X - Origin.X) / Direction.X;
                const FVector Offset = Origin + Direction * Distance - Center;
                bHit = Distance > 0 && FMath::Abs(Offset.Y) <= 41 && FMath::Abs(Offset.Z) <= 16.5;
            }
            Label->SetTextRenderColor(bHit ? FColor(255, 196, 68) : FColor::White);
            if (bHit)
            {
                FocusedView = Index + 1;
            }
        }
    }
    else if (SelectedView == 2)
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
    else if (FocusedView != INDEX_NONE)
    {
        SetView(FocusedView);
    }
    else if (SelectedView == 7 || SelectedView == 8)
    {
        ConfirmSwingRide();
    }
    else if (SelectedView == 1)
    {
#if PLATFORM_ANDROID
        const bool bDesktop = false;
#else
        const bool bDesktop = !bWasXR;
#endif
        if ((bAimSwingBoard || bDesktop) && !bCoasterActive && CoasterDistances.Num() > 1)
        {
            bCoasterActive = true;
            if (RideHint && ReturnLabel)
            {
                RideHint->SetText(FText::FromString(TEXT("驶离站台后捏合 · 点亮星轨")));
                ReturnLabel->SetText(FText::FromString(TEXT("返回站台")));
            }
            UpdateCoaster(0);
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
        if (FocusedStar != INDEX_NONE)
        {
            ConnectStar(FocusedStar);
        }
    }
    else if (SelectedView == 5)
    {
        if (bAimSwingBoard && CarouselTime < 0)
        {
            CarouselTime = 0;
            RideHint->SetText(FText::FromString(TEXT("旋转中")));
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
    if (ActiveSwing != INDEX_NONE || bCoasterActive)
    {
        SetView(SelectedView);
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
    if (RideHint && ReturnLabel)
    {
        const FRotator Facing(0, Heading.Yaw + 180, 0);
        RideHint->SetWorldLocationAndRotation(Eye + Heading.RotateVector(FVector(206,-55,-47)), Facing);
        ReturnLabel->SetWorldLocationAndRotation(Eye + Heading.RotateVector(FVector(206,59,-47)), Facing);
        ReturnLabel->SetText(FText::FromString(TEXT("退出乘坐")));
        RideHint->SetText(FText::FromString(bSwingBraking
            ? FString::Printf(TEXT("本轮收下 %d 道光"), SwingScore)
            : FString::Printf(TEXT("看向亮点 · 捏合收下 %d"), SwingScore)));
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
        if (!bWasXR || bAimSwingBoard)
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
    }
    if (RideHint)
    {
        RideHint->SetText(FText::FromString(bComplete ? TEXT("星光连线完成")
            : FString::Printf(TEXT("看向星星 · 捏合连线  %d / 3"), ConnectedStars.Num())));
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
    UpdateAim();
    if (bXR)
    {
        bool bConfirmPinch = false;
        bEmulatorHandAim = false;
        constexpr int32 Finger = int32(EHandKeypoint::IndexTip);
        constexpr int32 Thumb = int32(EHandKeypoint::ThumbTip);
        for (int32 Index = 0; Index < 2; ++Index)
        {
            FXRHandTrackingState Hand;
            UHeadMountedDisplayFunctionLibrary::GetHandTrackingState(this, EXRSpaceType::UnrealWorldSpace,
                Index == 0 ? EControllerHand::Left : EControllerHand::Right, Hand);
            const bool bTracked = Hand.bValid && Hand.TrackingStatus == ETrackingStatus::Tracked
                && Hand.HandKeyLocations.IsValidIndex(Finger) && Hand.HandKeyLocations.IsValidIndex(Thumb);
            if (bEmulator && bTracked)
            {
                EmulatorHandPoint = Hand.HandKeyLocations[Finger];
                bEmulatorHandAim = true;
            }
            const bool bPinched = bTracked && FVector::Dist(Hand.HandKeyLocations[Finger], Hand.HandKeyLocations[Thumb])
                < (bWasPinched[Index] ? 3.2 : 2.2);
            if (bPinched && !bWasPinched[Index])
            {
                bConfirmPinch = true;
            }
            bWasPinched[Index] = bPinched;
        }
        if (bConfirmPinch)
        {
            Confirm();
        }
    }
    if (bEmulator && bWasXR && bHeadAimOnly)
    {
        FVector Eye;
        FRotator Head;
        PC->GetPlayerViewPoint(Eye, Head);
        const FVector Direction = Head.Vector();
        if (InitialHeadDirection.IsNearlyZero())
        {
            InitialHeadDirection = Direction;
        }
        bHeadAimArmed |= (InitialHeadDirection | Direction) < 0.998;
        const int32 Target = bAimingReturn ? 0 : FocusedView != INDEX_NONE ? FocusedView
            : FocusedStar != INDEX_NONE ? 10 + FocusedStar : bAimSwingBoard ? 20 : INDEX_NONE;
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
    UpdateCarousel(DeltaSeconds);
    UpdateTower(DeltaSeconds);
    UpdateSwingRide(DeltaSeconds);
    UpdateCoaster(DeltaSeconds);
    if (!CaptureDirectory.IsEmpty() && GetWorld()->GetTimeSeconds() >= NextCaptureAt)
    {
        if (CaptureIndex > 9)
        {
            FPlatformMisc::RequestExit(false);
            return;
        }
        if (CaptureIndex != SelectedView)
        {
            SetView(CaptureIndex);
            if (CaptureIndex == 1 && FParse::Param(FCommandLine::Get(), TEXT("ParkCaptureCoaster")))
            {
                Confirm();
                const FVector AtRest = ViewCamera->GetActorLocation();
                UpdateCoaster(5.0f);
                const FCoasterCar& Lead = CoasterCars[UE_ARRAY_COUNT(CoasterCars) - 1];
                if (!bCoasterActive || !Lead.Body || !Lead.Body->GetStaticMesh()
                    || FVector::DistSquared(AtRest, ViewCamera->GetActorLocation()) < 10000.0
                    || Lead.Body->GetRelativeTransform().Equals(Lead.RestFrame, 0.05))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE COASTER MOTION SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                CoasterDistance = CoasterDistances.Last() - 1.0;
                UpdateCoaster(0.1f);
                if (bCoasterActive || !Lead.Body->GetRelativeTransform().Equals(Lead.RestFrame, 0.05))
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE COASTER RESET SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                Confirm();
                UpdateCoaster(8.0f);
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE COASTER SMOKE PASSED"));
            }
            if (CaptureIndex == 2)
            {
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
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE CONSTELLATION SMOKE PASSED"));
            }
            if (CaptureIndex == 5)
            {
                CarouselTime = 0;
                UpdateCarousel(6);
                const double Rotation = CarouselDrive->GetRelativeRotation().Yaw;
                UpdateCarousel(6);
                if (FMath::Abs(Rotation) < 150 || CarouselTime >= 0 || !CarouselDrive->GetRelativeRotation().IsNearlyZero())
                {
                    UE_LOG(LogTemp, Error, TEXT("CHILDLIKE CAROUSEL SMOKE FAILED"));
                    FPlatformMisc::RequestExitWithStatus(false, 1);
                    return;
                }
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE CAROUSEL SMOKE PASSED"));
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
