#include "WorkshopGameMode.h"

#if WITH_EDITOR
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
#include "ToyScene.h"
#include "WorkshopProgress.h"

void AWorkshopGameMode::UpdateCapture(float Dt)
{
    APlayerController* Player = GetWorld()->GetFirstPlayerController();
    AWorkshopPawn* Pawn = Player ? Player->GetPawn<AWorkshopPawn>() : nullptr;
    if (!Pawn || !GEngine->GameViewport)
    {
        return;
    }
    constexpr int32 TableEnd = 52;
    constexpr int32 YoYoEnd = 172;
    constexpr int32 CubeEnd = 256;
    constexpr int32 RaceEnd = 376;
    constexpr int32 ShowcaseEnd = 496;
    const auto View = [&](const FVector& Eye, const FVector& Target)
    {
        Pawn->ViewRig->SetRelativeTransform(FTransform::Identity);
        Pawn->SetActorLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
        Pawn->Camera->SetRelativeRotation((Target - Eye).Rotation());
        Pawn->AddActorWorldOffset(Eye - Pawn->Camera->GetComponentLocation());
    };
    const auto Hand = [&](int32 Index, const FTransform& Grip, bool bPinch)
    {
        if (UProceduralMeshComponent* Mesh = Pawn->ControllerHands[Index])
        {
            FTransform Pose = Grip;
            Pose.AddToTranslation(-Grip.GetRotation().RotateVector(AWorkshopPawn::PinchOffset(Index)));
            Mesh->SetWorldTransform(Pose);
            Mesh->SetHiddenInGame(false);
            Mesh->SetMeshSectionVisible(1, !bPinch);
            Mesh->SetMeshSectionVisible(2, bPinch);
        }
    };
    if (CaptureFrame == 0)
    {
        FApp::SetUseFixedTimeStep(true);
        FApp::SetFixedDeltaTime(1.0 / 24.0);
        Player->GetHUD()->bShowHUD = false;
        if (FParse::Param(FCommandLine::Get(), TEXT("ChildlikeCaptureShowcase")))
        {
            CaptureFrame = RaceEnd;
        }
    }

    if (FParse::Param(FCommandLine::Get(),TEXT("ChildlikeCaptureHomeDetail")))
    {
        const FVector Eyes[] = {{-30,0,151},{64,54,138},{170,118,140},{210,39,137}};
        const FVector Points[] = {{219,3,113},{190,145,106},{204,209,174},{323,38,88}};
        constexpr int32 FramesPerView = 15;
        const int32 Index = CaptureFrame/FramesPerView;
        if (Index == UE_ARRAY_COUNT(Eyes))
        {
            FPlatformMisc::RequestExit(false);
            return;
        }
        View(Eyes[Index],Points[Index]);
        if (CaptureFrame%FramesPerView == FramesPerView-1)
        {
            const FString Path = CaptureDirectory/FString::Printf(TEXT("home-%02d.png"),Index);
            FScreenshotRequest::RequestScreenshot(Path,false,false);
        }
        ++CaptureFrame;
        return;
    }

    if (FParse::Param(FCommandLine::Get(), TEXT("ChildlikeCaptureMelody")))
    {
        View(FVector(-65, 0, 150), FVector(156, 0, 132));
        if (CaptureFrame == 0)
        {
            Pawn->Journey->ParkStars = UChildlikeToyScene::AllParkStars;
            Pawn->StartParkMelody(*Toys, 3);
        }
        Pawn->UpdatePlayCard(*Toys, Dt);
        if (CaptureFrame == 64)
        {
            FPlatformMisc::RequestExit(false);
            return;
        }
        if (CaptureFrame == 24 || CaptureFrame == 40 || CaptureFrame == 56)
        {
            const FString Path = CaptureDirectory / FString::Printf(TEXT("melody-%02d.png"), CaptureFrame);
            FScreenshotRequest::RequestScreenshot(Path, false, false);
        }
        ++CaptureFrame;
        return;
    }
    if (CaptureFrame < TableEnd)
    {
        View(FVector(28.0, -18.0 + 0.55 * CaptureFrame, 146.0), FVector(137.0, 0.0, 94.0));
        Hand(0, FTransform(FRotator(8, 20, -23), FVector(73, -31 + 0.38 * CaptureFrame, 119)), false);
        Hand(1, FTransform(FRotator(6, -17, 27), FVector(74, 30 + 0.40 * CaptureFrame, 118)), false);
    }
    else if (CaptureFrame < YoYoEnd)
    {
        if (CaptureFrame == TableEnd)
        {
            Toys->Grab(0, FTransform(FQuat::Identity, FVector(78, -24, 151)));
            Toys->StartYoYoTrick(12);
        }
        FVector Aim = FMath::Lerp(Toys->GetYoYoTrickGrip().GetLocation(), Toys->GetToyCenter(0), 0.61);
        Aim.Z = FMath::Clamp(Aim.Z, 53.0, 133.0);
        View(FVector(-42.0, -55.0, 149.0), Aim);
        Hand(1, Toys->GetYoYoTrickGrip(), Toys->IsYoYoInHand());
        Pawn->ControllerHands[0]->SetHiddenInGame(true);
    }
    else if (CaptureFrame < CubeEnd)
    {
        const int32 Frame = CaptureFrame - YoYoEnd;
        const FTransform Grip(FRotator(12, -28, 2), FVector(85, 2, 118));
        if (Frame == 0)
        {
            Toys->ReturnToTable(0);
            Toys->Grab(3, Grip);
        }
        const FTransform Cube = Toys->GetCubePose();
        const int32 Gesture = Frame % 37;
        const double Angle = FMath::Clamp((Gesture - 5.0) / 15.0, 0.0, 1.0)
            * (Frame < 37 ? UE_HALF_PI : -UE_HALF_PI);
        const FVector Finger = Cube.TransformPosition(FVector(FMath::Cos(Angle) * 5, FMath::Sin(Angle) * 5, 7.17));
        if (Gesture == 5)
        {
            Toys->BeginCubeDrag(Finger);
        }
        else if (Gesture > 5 && Gesture <= 20)
        {
            Toys->MoveCubeDrag(Finger, Dt);
            if (Gesture == 20)
            {
                Toys->ReleaseCubeDrag(true);
            }
        }
        View(FVector(44, -13, 147), Cube.GetLocation());
        Hand(1, Grip, true);
        Hand(0, FTransform(FRotator(-10, 32, 0), Finger + FVector(-1.0, -1.0, 0)), true);
    }
    else if (CaptureFrame < RaceEnd)
    {
        if (CaptureFrame == CubeEnd)
        {
            Toys->ReturnToTable(3);
            Pawn->EnterRace(*Toys);
            Pawn->bRaceAssist = true;
            Pawn->RaceRemoteThrottle = 1.0;
            Player->GetHUD()->bShowHUD = true;
            for (UProceduralMeshComponent* Mesh : Pawn->ControllerHands)
            {
                Mesh->SetHiddenInGame(true);
            }
        }
    }
    else if (CaptureFrame < ShowcaseEnd)
    {
        if (!bCaptureShowcaseStarted)
        {
            Pawn->ExitRace(*Toys);
            Player->GetHUD()->bShowHUD = false;
            Pawn->ActivateBuilderAction(*Toys, AWorkshopPawn::EPlayAction::ShowcaseChoose, int32(EShowcaseLayout::Festival));
            const FTransform Gallery = Toys->GetShowcaseOverviewPose(2);
            View(Gallery.GetLocation(), Gallery.GetLocation() + Gallery.GetRotation().GetForwardVector() * 250.0);
            Pawn->FadeRoomView(0.0f);
            Toys->LaunchShowcase();
            bCaptureShowcaseStarted = true;
        }
        const FShowcaseFollowTarget Target = Toys->GetShowcaseFollowTarget(INDEX_NONE);
        CaptureRelayWait += Dt;
        const bool bReady = Target.Room >= 2 || CaptureRelayWait > 38.0f;
        if (!bReady && CaptureFrame == RaceEnd)
        {
            return;
        }
        if (CaptureFrame == RaceEnd + 32)
        {
            Pawn->SetShowcaseCamera(*Toys, AWorkshopPawn::EShowcaseCamera::Close);
        }
        if (CaptureFrame >= RaceEnd + 32)
        {
            Pawn->UpdateShowcaseFollow(*Toys, Dt);
            Pawn->UpdateRoomView(*Toys);
        }
    }
    else
    {
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE CAPTURE COMPLETE %d FRAMES"), CaptureFrame);
        FPlatformMisc::RequestExitWithStatus(false, 0);
        return;
    }
    const FString Path = CaptureDirectory / FString::Printf(TEXT("frame-%04d.png"), CaptureFrame++);
    FScreenshotRequest::RequestScreenshot(Path, CaptureFrame > CubeEnd && CaptureFrame <= RaceEnd, false);
}
#endif
