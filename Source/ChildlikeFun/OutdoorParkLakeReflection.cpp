#include "OutdoorParkMode.h"
#include "OutdoorParkLayout.h"

#include "Camera/CameraActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
constexpr float CaptureFOV = 109;
#if PLATFORM_ANDROID
constexpr int32 CaptureWidth = 320;
constexpr int32 CaptureHeight = 200;
constexpr double CaptureInterval = 1.0 / 12;
constexpr ESceneCaptureSource CaptureSource = SCS_SceneColorHDRNoAlpha;
constexpr EPixelFormat CaptureFormat = PF_FloatRGBA;
constexpr bool bLinearCapture = true;
#else
constexpr int32 CaptureWidth = 576;
constexpr int32 CaptureHeight = 360;
constexpr double CaptureInterval = 1.0 / 20;
constexpr ESceneCaptureSource CaptureSource = SCS_FinalColorLDR;
constexpr EPixelFormat CaptureFormat = PF_B8G8R8A8;
constexpr bool bLinearCapture = false;
#endif
}

void AOutdoorParkMode::BuildEastLakeReflection()
{
    if (!EastLakeWater || !FApp::CanEverRender())
    {
        return;
    }
    auto* Target = NewObject<UTextureRenderTarget2D>(this);
    Target->ClearColor = FLinearColor(.18,.26,.34);
    Target->AddressX = TA_Clamp;
    Target->AddressY = TA_Clamp;
    Target->InitCustomFormat(CaptureWidth,CaptureHeight,CaptureFormat,bLinearCapture);
    EastLakeWater->SetTextureParameterValue(TEXT("ReflectionTex"),Target);

    EastLakeReflection = NewObject<USceneCaptureComponent2D>(this);
    EastLakeReflection->SetupAttachment(ParkRoot);
    EastLakeReflection->TextureTarget = Target;
    EastLakeReflection->CaptureSource = CaptureSource;
    EastLakeReflection->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    EastLakeReflection->bCaptureEveryFrame = false;
    EastLakeReflection->bCaptureOnMovement = false;
    EastLakeReflection->FOVAngle = CaptureFOV;
    EastLakeReflection->LODDistanceFactor = 2.2;
    EastLakeReflection->MaxViewDistanceOverride = 13500;
    EastLakeReflection->ShowFlags.SetDynamicShadows(false);
    EastLakeReflection->ShowFlags.SetAmbientOcclusion(false);
    EastLakeReflection->ShowFlags.SetScreenSpaceReflections(false);
    EastLakeReflection->ShowFlags.SetMotionBlur(false);

    // Capture park geometry above the water. The ground sheets would occlude the mirrored camera.
    TSet<const UStaticMeshComponent*> LawnBatches;
    for (const auto& Entry : Batches)
    {
        const int32 Finish = (Entry.Key%32+32)%32;
        if (Finish == int32(EColor::Lawn))
        {
            LawnBatches.Add(Entry.Value.Get());
        }
    }
    TInlineComponentArray<UStaticMeshComponent*> Meshes(this);
    for (UStaticMeshComponent* Mesh : Meshes)
    {
        if (Mesh->IsVisible() && !LawnBatches.Contains(Mesh))
        {
            EastLakeReflection->ShowOnlyComponent(Mesh);
        }
    }
    EastLakeReflection->RegisterComponent();
}

void AOutdoorParkMode::UpdateEastLakeReflection(float DeltaSeconds)
{
    if (!EastLakeReflection)
    {
        return;
    }
    const FVector Lake = OutdoorParkLayout::EastLakeCenter;
    FVector Eye = ViewCamera->GetActorLocation();
    FRotator Heading = ViewCamera->GetActorRotation();
    if (bWasXR)
    {
        GetWorld()->GetFirstPlayerController()->GetPlayerViewPoint(Eye,Heading);
    }
    const FVector ToLake = Lake-Eye;
    const float Weight = (1-FMath::SmoothStep(3200.0,4900.0,ToLake.Size2D()))
        * (1-FMath::SmoothStep(420.0,820.0,Eye.Z-Lake.Z))
        * FMath::SmoothStep(-.12,.11,Heading.Vector() | ToLake.GetSafeNormal());
    if (!FMath::IsNearlyEqual(Weight,EastLakeReflectionWeight,.004f))
    {
        EastLakeReflectionWeight = Weight;
        EastLakeWater->SetScalarParameterValue(TEXT("CaptureWeight"),Weight);
    }
    if (Weight < .004f)
    {
        EastLakeCaptureCountdown = 0;
        return;
    }
    EastLakeCaptureCountdown -= DeltaSeconds;
    if (EastLakeCaptureCountdown > 0)
    {
        return;
    }
    EastLakeCaptureCountdown = CaptureInterval;

    const FVector Mirrored(Eye.X,Eye.Y,2*Lake.Z-Eye.Z);
    const FRotator CaptureHeading = (Lake+FVector(0,0,295)-Mirrored).Rotation();
    const FRotationMatrix Basis(CaptureHeading);
    const double ProjectX = .5/FMath::Tan(FMath::DegreesToRadians(CaptureFOV*.5));
    const double ProjectY = ProjectX*CaptureWidth/CaptureHeight;
    const auto SetVector = [&](const TCHAR* Name, FVector V)
    {
        EastLakeWater->SetVectorParameterValue(Name,FLinearColor(V.X,V.Y,V.Z));
    };
    SetVector(TEXT("CaptureOrigin"),Mirrored);
    SetVector(TEXT("CaptureForward"),Basis.GetScaledAxis(EAxis::X));
    SetVector(TEXT("CaptureRight"),Basis.GetScaledAxis(EAxis::Y)*ProjectX);
    SetVector(TEXT("CaptureUp"),Basis.GetScaledAxis(EAxis::Z)*ProjectY);
    EastLakeReflection->SetWorldLocationAndRotation(Mirrored,CaptureHeading);
    EastLakeReflection->CaptureSceneDeferred();
}
