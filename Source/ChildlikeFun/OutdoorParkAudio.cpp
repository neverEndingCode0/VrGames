#include "OutdoorParkMode.h"
#include "OutdoorParkLayout.h"

#include "Camera/CameraActor.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"

namespace
{
USoundWave* LoadParkSound(const TCHAR* Name)
{
    const FString Path = FString::Printf(TEXT("/Game/Audio/Park/%s.%s"),Name,Name);
    return LoadObject<USoundWave>(nullptr,*Path);
}
}

USoundAttenuation* AOutdoorParkMode::GetParkRideAttenuation()
{
    if (!ParkRideAttenuation)
    {
        ParkRideAttenuation = NewObject<USoundAttenuation>(this);
        FSoundAttenuationSettings& Settings = ParkRideAttenuation->Attenuation;
        Settings.AttenuationShapeExtents = FVector(390,0,0);
        Settings.FalloffDistance = 2350;
        Settings.bSpatialize = true;
    }
    return ParkRideAttenuation;
}

void AOutdoorParkMode::PlayParkCue(const TCHAR* Name, FVector Source, float Volume, float Pitch)
{
    if (auto* Sound = LoadParkSound(Name))
    {
        UGameplayStatics::PlaySoundAtLocation(this,Sound,ParkRoot->GetComponentTransform().TransformPosition(Source),
            Volume,Pitch,0,GetParkRideAttenuation());
        if (!CaptureDirectory.IsEmpty())
        {
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARK SOUND CUE %s"),Name);
        }
    }
}

void AOutdoorParkMode::PlayParkConfirmation()
{
    if (auto* Sound = LoadParkSound(TEXT("ParkConfirm")))
    {
        UGameplayStatics::PlaySound2D(this,Sound,.54f);
        if (!CaptureDirectory.IsEmpty())
        {
            UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARK SOUND CUE ParkConfirm"));
        }
    }
}

void AOutdoorParkMode::StopParkRideAudio()
{
    if (IsValid(ParkRideLoop))
    {
        ParkRideLoop->Stop();
        ParkRideLoop->DestroyComponent();
    }
    ParkRideLoop = nullptr;
    ParkRideLoopName = nullptr;
    ParkRideLoopVolume = 0;
    ParkRideLoopPitch = 1;
}

void AOutdoorParkMode::StartParkAmbience()
{
    if (auto* Sound = LoadParkSound(TEXT("ParkAmbienceLoop")))
    {
        ParkAmbience->SetSound(Sound);
        ParkAmbience->SetVolumeMultiplier(.01f);
        ParkAmbience->Play();
    }
}

void AOutdoorParkMode::UpdateParkRideAudio(float DeltaSeconds)
{
    UpdateParkFountainAudio();

    const TCHAR* Name = nullptr;
    FVector Source = FVector::ZeroVector;
    float Volume = 0;
    float Pitch = 1;
    if (bCoasterActive && CoasterDistance > 0 && CoasterSpeed > 0 && CoasterCars[UE_ARRAY_COUNT(CoasterCars)-1].Body)
    {
        const FCoasterCar& Lead = CoasterCars[UE_ARRAY_COUNT(CoasterCars)-1];
        const double Distance = Lead.StartDistance+CoasterDistance;
        const bool bOnLift = Distance >= CoasterLiftStart && Distance < CoasterLiftEnd;
        Name = bOnLift ? TEXT("ParkLiftLoop") : TEXT("ParkRailLoop");
        Source = Lead.Body->GetComponentLocation();
        const auto Speed = FMath::GetMappedRangeValueClamped(FVector2D(210,2300),FVector2D(0,1),CoasterSpeed);
        Volume = bOnLift ? .32f : FMath::Lerp(.16f,.56f,float(Speed))*FMath::Min(1.f,float(CoasterSpeed/210));
        Pitch = bOnLift ? .97f : FMath::Lerp(.72f,1.33f,float(Speed));
    }
    else if (FerrisTime > FerrisClosingSeconds)
    {
        constexpr double DescendAt = FerrisRiseSeconds + FerrisSummitSeconds;
        const double Phase = FerrisTime < FerrisRiseSeconds
            ? (FerrisTime-FerrisClosingSeconds)/(FerrisRiseSeconds-FerrisClosingSeconds)
            : (FerrisTime-DescendAt)/FerrisDescentSeconds;
        if (Phase > 0 && Phase < 1)
        {
            Name = TEXT("ParkFerrisDriveLoop");
            Source = ViewCamera->GetActorLocation() + FVector(0,0,(bWasXR ? ControlEyeHeight : 0)-95);
            const float Speed = float(4*Phase*(1-Phase));
            Volume = .24f*Speed;
            Pitch = FMath::Lerp(.82f,1.04f,Speed);
        }
    }
    else if (FlumeTime >= 0 && FlumeBoat)
    {
        const double Climb = FlumeTime-FlumeCruiseSeconds;
        const double Coast = Climb-FlumeLiftSeconds-FlumeTurnSeconds-FlumeDropSeconds;
        Source = FlumeBoat->GetComponentLocation();
        if (Climb >= 0 && Climb < FlumeLiftSeconds)
        {
            Name = TEXT("ParkLiftLoop");
            Volume = .23f;
        }
        else if ((Climb < 0 && FlumeTime > FlumeDepartureSeconds) || (Coast >= 0 && Coast < FlumeReturnSeconds))
        {
            Name = TEXT("ParkWaterLoop");
            const double Departure = FMath::SmoothStep(FlumeDepartureSeconds,FlumeDepartureSeconds+FlumeAccelerationSeconds,FlumeTime);
            const double CoastSpeed = FMath::Pow(1-FMath::Max(0.,Coast)/FlumeReturnSeconds,1.2);
            Volume = float(Coast < 0 ? .33*Departure : .54*CoastSpeed);
            Pitch = Coast < 0 ? .93f : float(FMath::Lerp(.78,1.12,CoastSpeed));
        }
    }
    else if (TowerTime > OutdoorParkLayout::DropTowerLoadingTime && TowerTime < OutdoorParkLayout::DropTowerLiftEnd)
    {
        using namespace OutdoorParkLayout;
        const double Progress = (TowerTime-DropTowerLoadingTime)/DropTowerLiftTime;
        const float LiftSpeed = float(4*Progress*(1-Progress));
        Name = TEXT("ParkLiftLoop");
        Source = ParkRoot->GetComponentTransform().TransformPosition(DropTowerGround+FVector(0,0,TowerHeight+284));
        Volume = FMath::Lerp(.075f,.29f,LiftSpeed);
        Pitch = FMath::Lerp(.69f,1.04f,LiftSpeed);
    }
    else if (TowerTime >= OutdoorParkLayout::DropTowerReleaseTime
        && TowerTime < OutdoorParkLayout::DropTowerReleaseTime+OutdoorParkLayout::DropTowerFreeFallSeconds
            +OutdoorParkLayout::DropTowerBrakeSeconds)
    {
        using namespace OutdoorParkLayout;
        const double Elapsed = TowerTime-DropTowerReleaseTime;
        const float Speed = Elapsed < DropTowerFreeFallSeconds
            ? float(Elapsed/DropTowerFreeFallSeconds)
            : float(1-(Elapsed-DropTowerFreeFallSeconds)/DropTowerBrakeSeconds);
        Name = TEXT("ParkTowerWindLoop");
        Source = ParkRoot->GetComponentTransform().TransformPosition(DropTowerSeatEye+FVector(0,0,TowerHeight-30));
        Volume = .54f*Speed*Speed;
        Pitch = FMath::Lerp(.76f,1.14f,Speed);
    }
    else if (bBumperDriving && BumperCar)
    {
        Name = TEXT("ParkBumperDriveLoop");
        Source = BumperCar->GetComponentLocation();
        const float Speed = float(FMath::Clamp(BumperVelocity.Size2D()/400.0,0.0,1.0));
        Volume = FMath::Lerp(.10f,.38f,Speed);
        Pitch = FMath::Lerp(.80f,1.28f,Speed);
    }
    else if (CarouselTime > CarouselLoadingSeconds
        && CarouselTime < CarouselLoadingSeconds+CarouselRunSeconds && CarouselDrive)
    {
        Name = TEXT("ParkCarouselDriveLoop");
        Source = CarouselDrive->GetComponentLocation();
        const double Phase = (CarouselTime-CarouselLoadingSeconds)/CarouselRunSeconds;
        const float Speed = float(4*Phase*(1-Phase));
        Volume = .36f*Speed;
        Pitch = FMath::Lerp(.75f,1.07f,Speed);
    }
    else if (ChairRotor && ChairTime > OutdoorParkLayout::FlightChairLoadingSeconds
        && ChairTime < OutdoorParkLayout::FlightChairLoadingSeconds+OutdoorParkLayout::FlightChairTurnSeconds)
    {
        using namespace OutdoorParkLayout;
        const double Phase = (ChairTime-FlightChairLoadingSeconds)/FlightChairTurnSeconds;
        const float Speed = float(4*Phase*(1-Phase));
        Name = TEXT("ParkChairChainLoop");
        Source = ViewCamera->GetActorLocation()+FVector(0,0,(bWasXR ? ControlEyeHeight : 0)+85);
        Volume = FMath::Lerp(.05f,.34f,Speed);
        Pitch = FMath::Lerp(.82f,1.12f,Speed);
    }
    else if (ActiveSwing != INDEX_NONE && SwingElapsed > 1.0)
    {
        const bool bPirate = ActiveSwing == 0;
        Name = bPirate ? TEXT("ParkPirateSwingLoop") : TEXT("ParkPendulumSwingLoop");
        Source = SwingAudioSource;
        const float Speed = float(FMath::Clamp(SwingAudioSpeed / (bPirate ? 425.0 : 1450.0),0.0,1.0));
        Volume = FMath::Lerp(.025f,bPirate ? .32f : .48f,Speed);
        Pitch = FMath::Lerp(.84f,1.16f,Speed);
    }

    if (ParkAmbience->IsPlaying())
    {
        const float TargetVolume = Name ? FMath::Lerp(.31f,.11f,FMath::Clamp(Volume/.40f,0.f,1.f)) : .31f;
        const float NewVolume = FMath::FInterpTo(ParkAmbienceVolume,TargetVolume,DeltaSeconds,2.f);
        if (!FMath::IsNearlyEqual(NewVolume,ParkAmbienceVolume,.0002f))
        {
            ParkAmbienceVolume = NewVolume;
            ParkAmbience->SetVolumeMultiplier(ParkAmbienceVolume);
        }
    }

    if ((!Name && ParkRideLoopName) || (Name && (!ParkRideLoopName || FCString::Strcmp(Name,ParkRideLoopName) != 0)))
    {
        StopParkRideAudio();
        ParkRideLoopName = Name;
        if (Name)
        {
            if (auto* Sound = LoadParkSound(Name))
            {
                ParkRideLoop = UGameplayStatics::SpawnSoundAtLocation(this,Sound,Source,FRotator::ZeroRotator,
                    .01f,Pitch,0,GetParkRideAttenuation(),nullptr,false);
                if (ParkRideLoop && !CaptureDirectory.IsEmpty())
                {
                    UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARK SOUND LOOP %s"),Name);
                }
            }
        }
    }
    if (IsValid(ParkRideLoop))
    {
        ParkRideLoopVolume = FMath::FInterpTo(ParkRideLoopVolume,Volume,DeltaSeconds,5.f);
        ParkRideLoopPitch = FMath::FInterpTo(ParkRideLoopPitch,Pitch,DeltaSeconds,4.f);
        ParkRideLoop->SetWorldLocation(Source);
        ParkRideLoop->SetVolumeMultiplier(ParkRideLoopVolume);
        ParkRideLoop->SetPitchMultiplier(ParkRideLoopPitch);
    }
}

void AOutdoorParkMode::UpdateParkFountainAudio()
{
    const FVector Source = ParkRoot->GetComponentTransform().TransformPosition(FVector(0,0,115));
    const double DistanceSquared = FVector::DistSquared(Source,ViewCamera->GetActorLocation());
    // Keep the voice alive through the silent edge so a small head movement cannot restart the loop.
    if (IsValid(ParkFountainLoop))
    {
        if (DistanceSquared > FMath::Square(3100.0))
        {
            ParkFountainLoop->Stop();
            ParkFountainLoop->DestroyComponent();
            ParkFountainLoop = nullptr;
        }
    }
    else if (DistanceSquared < FMath::Square(2600.0))
    {
        if (!ParkFountainSound)
        {
            ParkFountainSound = LoadParkSound(TEXT("ParkFountainLoop"));
        }
        if (ParkFountainSound)
        {
            ParkFountainLoop = UGameplayStatics::SpawnSoundAtLocation(this,ParkFountainSound,Source,FRotator::ZeroRotator,
                .25f,1,0,GetParkRideAttenuation(),nullptr,false);
            if (ParkFountainLoop && !CaptureDirectory.IsEmpty())
            {
                UE_LOG(LogTemp,Display,TEXT("CHILDLIKE PARK SOUND LOOP ParkFountainLoop"));
            }
        }
    }
}
