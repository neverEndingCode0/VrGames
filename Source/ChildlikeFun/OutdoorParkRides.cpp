#include "OutdoorParkMode.h"
#include "OutdoorParkLayout.h"
#include "SceneryProp.h"
#include "Algo/BinarySearch.h"
#include "Camera/CameraActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#if WITH_EDITOR
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#endif
#include "ProceduralMeshComponent.h"

namespace
{
const FVector FerrisSeatEye(7,60,-119);

FVector XY(double Angle, double Radius)
{
    return FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0) * Radius;
}

TArray<FVector> SmoothPath(TConstArrayView<FVector> Waypoints, int32 Steps = 8)
{
    TArray<FVector> Path;
    const bool bClosed = Waypoints.Num() > 2 && Waypoints[0].Equals(Waypoints.Last());
    for (int32 Index = 0; Index < Waypoints.Num() - 1; ++Index)
    {
        const FVector A = Waypoints[Index];
        const FVector B = Waypoints[Index + 1];
        const int32 Previous = Index == 0 && bClosed ? Waypoints.Num() - 2 : FMath::Max(0, Index - 1);
        const int32 Next = Index + 2 == Waypoints.Num() && bClosed ? 1 : FMath::Min(Waypoints.Num() - 1, Index + 2);
        const FVector TangentA = (B - Waypoints[Previous]) * 0.48;
        const FVector TangentB = (Waypoints[Next] - A) * 0.48;
        for (int32 Step = 0; Step < Steps; ++Step)
        {
            Path.Add(FMath::CubicInterp(A, TangentA, B, TangentB, double(Step) / Steps));
        }
    }
    if (!Waypoints.IsEmpty())
    {
        Path.Add(Waypoints.Last());
    }
    return Path;
}
}

void AOutdoorParkMode::BuildCoaster(FVector C)
{
    const FVector Station = C + FVector(-2070, -780, 0);
    BuildCoasterLoadingCanopy(Station);
    Fence(Station + FVector(-660,-348,23), Station + FVector(610,-348,23));
    Fence(Station + FVector(-660,348,23), Station + FVector(520,348,23));
    Box(EColor::Concrete, Station + FVector(-814,-238,8), {260,200,17});
    Box(EColor::Concrete, Station + FVector(480,465,8), {250,270,17});
    Fence(Station + FVector(355,360,16), Station + FVector(355,598,16), 92);
    Fence(Station + FVector(605,360,16), Station + FVector(605,598,16), 92);
    Sign(Station + FVector(563,457,148), TEXT("出口"), FRotator(0,-90,0));
    const FVector Route[] = {
        C + FVector(-2700,-780,48), C + FVector(-1930,-780,55), C + FVector(-1200,-780,98),
        C + FVector(2672,-780,462), C + FVector(6006,-650,2566), C + FVector(9196,-244,4718),
        C + FVector(10444,1438,5198), C + FVector(10487,2816,4054), C + FVector(8616,4846,2369),
        C + FVector(5020,6528,831), C + FVector(1222,6804,450), C + FVector(-2548,6383,991),
        C + FVector(-5564,4846,1779), C + FVector(-6898,2671,2086), C + FVector(-6318,-693,1164),
        C + FVector(-4318,-3260,524), C + FVector(-896,-4405,475), C + FVector(3150,-4463,339),
        C + FVector(6485,-3666,1311), C + FVector(8631,-2100,1840), C + FVector(8689,-12,1287),
        C + FVector(6934,2048,807), C + FVector(4238,2888,327), C + FVector(-301,2758,110),
        C + FVector(-3274,1932,140), C + FVector(-4868,235,76), C + FVector(-4578,-693,52),
        C + FVector(-3170,-780,50), C + FVector(-2700,-780,48)};
    constexpr int32 SamplesPerSpan = 11;
    CoasterPath = SmoothPath(Route,SamplesPerSpan);
    const TArray<FVector>& Rail = CoasterPath;
    CoasterDistances.Add(0);
    for (int32 Index = 1; Index < Rail.Num(); ++Index)
    {
        CoasterDistances.Add(CoasterDistances.Last() + FVector::Distance(Rail[Index - 1], Rail[Index]));
    }
    CoasterBank.SetNumZeroed(Rail.Num());
    for (int32 Index = 1; Index < Rail.Num()-1; ++Index)
    {
        const double Distance = CoasterDistances[Index];
        const double StationClearance = FMath::Min(Distance,CoasterDistances.Last()-Distance);
        const double Enable = FMath::SmoothStep(1800.0,3900.0,StationClearance);
        const double Before = SampleCoaster(Distance-560).Rotator().Yaw;
        const double After = SampleCoaster(Distance+560).Rotator().Yaw;
        CoasterBank[Index] = Enable*FMath::Clamp(2.2*FMath::FindDeltaAngleDegrees(Before,After),-37.,37.);
    }
    // The lift chain and its audio end on the approach side of the first crest.
    int32 Crest = 5*SamplesPerSpan;
    for (int32 Index = Crest+1; Index <= 7*SamplesPerSpan; ++Index)
    {
        if (Rail[Index].Z > Rail[Crest].Z)
        {
            Crest = Index;
        }
    }
    CoasterLiftEnd = CoasterDistances[Crest];
    BuildCoasterTrack(108,16);
    BuildCoasterTrain(Route[0].X,Station);

    // The fixed brake modules sit between the running rails on the station approach.
    const double Stop = CoasterDistances.Last()+CoasterCars[UE_ARRAY_COUNT(CoasterCars)-1].StartDistance;
    for (double Remaining = CoasterBrakeDistance-60; Remaining >= 540; Remaining -= 134)
    {
        const FTransform Frame = SampleCoaster(Stop-Remaining);
        const auto Point = [&](double X, double Y, double Z)
        {
            return Frame.TransformPosition(FVector(X,Y,Z));
        };
        RoundedBox(EColor::Steel,Point(0,0,-19),{102,65,13},Frame.Rotator());
        for (double Side : {-1.0,1.0})
        {
            RoundedBox(EColor::Asphalt,Point(0,Side*22,-10),{95,14,16},Frame.Rotator());
            Box(EColor::Steel,Point(0,Side*12,-4),{96,5,11},Frame.Rotator());
            Tube(EColor::Steel,Point(-30,Side*36,-18),Point(24,Side*36,-18),7);
            for (double End : {-42.0,42.0})
            {
                Tube(EColor::Steel,Point(End,Side*28,-14),Point(End,Side*28,-8),4);
            }
        }
    }

    TArray<FVector> ChainVertices, ChainNormals;
    TArray<FVector2D> ChainUVs;
    TArray<int32> ChainIndices;
    for (double Along = CoasterLiftStart; Along < CoasterLiftEnd; Along += 110)
    {
        const FTransform A = SampleCoaster(Along);
        const double End = FMath::Min(Along+110,CoasterLiftEnd);
        const FTransform B = SampleCoaster(End);
        const FVector Base = A.GetLocation();
        const int32 Vertex = ChainVertices.Num();
        for (double Side : {-1.0,1.0})
        {
            Tube(EColor::Steel,A.TransformPosition(FVector(0,Side*13,-8)),
                B.TransformPosition(FVector(0,Side*13,-8)),5);
            ChainVertices.Add(A.TransformPosition(FVector(0,Side*12,-7)));
            ChainVertices.Add(B.TransformPosition(FVector(0,Side*12,-7)));
            ChainNormals.Add(A.GetRotation().GetUpVector());
            ChainNormals.Add(B.GetRotation().GetUpVector());
            ChainUVs.Emplace(Along/100,(Side+1)*.5);
            ChainUVs.Emplace(End/100,(Side+1)*.5);
        }
        ChainIndices.Append({Vertex,Vertex+2,Vertex+1,Vertex+1,Vertex+2,Vertex+3});
        const FVector Rack = Base+A.GetRotation().RotateVector(FVector(0,32,-6));
        Beam(EColor::Steel,Rack,B.TransformPosition(FVector(0,32,-6)),7);
        for (double Tooth = Along+12; Tooth < End; Tooth += 27.5)
        {
            const FTransform Frame = SampleCoaster(Tooth);
            Box(EColor::Steel,Frame.TransformPosition(FVector(0,32,1)),{12,9,8},
                Frame.Rotator()+FRotator(-20,0,0));
        }
        const FVector Deck = A.TransformPosition(FVector(0,-162,-9));
        Box(EColor::Steel,Deck,{112,75,7},A.Rotator());
        for (double Tread : {24.0,74.0})
        {
            const FTransform Step = SampleCoaster(FMath::Min(Along+Tread,CoasterLiftEnd));
            Box(EColor::Steel,Step.TransformPosition(FVector(0,-162,-1)),{4,71,3},Step.Rotator());
        }
        for (double Height : {34.0,77.0})
        {
            Tube(EColor::Teal,A.TransformPosition(FVector(0,-205,Height)),
                B.TransformPosition(FVector(0,-205,Height)),5);
        }
        if (FMath::Fmod(Along-CoasterLiftStart,220.0) < 1.0)
        {
            Tube(EColor::Steel,A.TransformPosition(FVector(0,-205,-9)),
                A.TransformPosition(FVector(0,-205,77)),6);
            Beam(EColor::Steel,A.TransformPosition(FVector(0,-7,-39)),
                A.TransformPosition(FVector(0,-198,-15)),12);
            Tube(EColor::Steel,A.TransformPosition(FVector(0,-55,-56)),
                A.TransformPosition(FVector(0,-142,-15)),6);
        }
    }
    if (auto* Material = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/CoasterLiftChain")))
    {
        auto* Chain = NewObject<UProceduralMeshComponent>(this);
        Chain->SetupAttachment(ParkRoot);
        Chain->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Chain->SetCastShadow(false);
        Chain->CreateMeshSection_LinearColor(0,ChainVertices,ChainIndices,ChainNormals,ChainUVs,{},{},false);
        auto* Finish = UMaterialInstanceDynamic::Create(Material,Chain);
        Finish->SetScalarParameterValue(TEXT("Speed"),CoasterLiftSpeed/100);
        Chain->SetMaterial(0,Finish);
        Chain->RegisterComponent();
    }
    for (double X : {-440.0, 0.0, 440.0})
    {
        // Mount the platform light below the roof and spill across both sides of the train.
        Box(EColor::Steel, Station + FVector(X,0,409), {89,24,12});
        RoundedBox(EColor::IvoryLight, Station + FVector(X,0,402), {77,14,5});
        auto* PlatformLight = NewObject<USpotLightComponent>(this);
        PlatformLight->SetupAttachment(ParkRoot);
        PlatformLight->SetRelativeLocationAndRotation(Station + FVector(X,0,392), FRotator(-90,0,0));
        PlatformLight->SetMobility(EComponentMobility::Movable);
        PlatformLight->SetIntensityUnits(ELightUnits::Lumens);
        PlatformLight->SetIntensity(490);
        PlatformLight->SetAttenuationRadius(532);
        PlatformLight->SetInnerConeAngle(34);
        PlatformLight->SetOuterConeAngle(63);
        PlatformLight->SetLightColor(FLinearColor(FColor(255,244,225)));
        PlatformLight->SetCastShadows(false);
        PlatformLight->RegisterComponent();
    }
    for (double Marker = 3200; Marker < CoasterDistances.Last() - 2800; Marker += 1850)
    {
        const FVector Position = SampleCoaster(Marker).GetLocation();
        Form(EForm::Sphere, EColor::Glow, Position + FVector(0,0,143), {44,44,44}, FRotator::ZeroRotator, true);
    }
    Tube(EColor::Steel, Station+FVector(-622,-212,374), Station+FVector(622,-212,374), 3.4);
    for (double Side : {-1.0, 1.0})
    {
        // The hazard strip sits between the platform lip and the moving leaves.
        Box(EColor::Asphalt, Station + FVector(0,Side*151,24.5), {1323,20,1.1});
        for (int32 Stripe = 0; Stripe < 40; ++Stripe)
        {
            Box(EColor::Gold, Station + FVector(-641+Stripe*32.8,Side*151,25.25), {20,7,0.8},
                FRotator(0,Side*38,0));
        }
        for (int32 Bay = 0; Bay < 4; ++Bay)
        {
            const double X = -414 + Bay * 213;
            for (double Edge : {-1.0, 1.0})
            {
                const FVector Post = Station + FVector(X+Edge*72,Side*173,24);
                Tube(EColor::Steel, Post, Post + FVector(0,0,76), 5);
                Disk(EColor::Steel, Post + FVector(0,0,2), 7, 4);
            }
            const FVector Threshold = Station + FVector(X,Side*181,25);
            Box(EColor::CoasterGrip, Threshold, {124,17,2});
            for (double Offset : {-5.0, 0.0, 5.0})
            {
                Box(EColor::Concrete, Threshold + FVector(0,Offset,1.3), {113,1.6,1});
            }
            if (Side < 0)
            {
                const FVector Arrow = Station + FVector(X,-258,24.7);
                Box(EColor::Gold, Arrow, {6,34,1.2});
                for (double Wing : {-1.0, 1.0})
                {
                    Box(EColor::Gold, Arrow + FVector(Wing*7,17,0), {21,5,1.2},
                        FRotator(0,-Wing*46,0));
                }
                // Hanging markers identify each boarding gate before guests reach the warning strip.
                const FVector Marker = Station + FVector(X,-212,303);
                const FRotator MarkerFacing(0,-112,0);
                for (double Offset : {-24.0,24.0})
                {
                    const FVector Mount = Marker + MarkerFacing.RotateVector(FVector(0,Offset,7));
                    Tube(EColor::Steel, Mount, FVector(Mount.X,Station.Y-212,Station.Z+374), 2.6);
                }
                const FString Caption = FString::Printf(TEXT("%02d"), Bay+1);
                Sign(Marker, *Caption, MarkerFacing, .30);
            }

            // The barrier between bays stays fixed while the leaves swing open.
            if (Bay < 3)
            {
                for (double Height : {52.0, 96.0})
                {
                    Tube(EColor::Steel, Station + FVector(X+72,Side*173,Height),
                        Station + FVector(X+141,Side*173,Height), 5);
                }
            }
            auto* Gate = NewObject<USceneComponent>(this);
            Gate->SetupAttachment(ParkRoot);
            Gate->SetRelativeLocation(Station + FVector(X-71,Side*173,24));
            Gate->RegisterComponent();
            CoasterGates.Add(Gate);
            const auto FitGatePart = [&](FVector Center, FVector Size)
            {
                if (auto* Part = PlaceSceneryProp(Gate, TEXT("/Engine/BasicShapes/Cube"), Center, 0, 1))
                {
                    Part->SetRelativeScale3D(Size / 100);
                    Part->SetMaterial(0, SteelSurface);
                }
            };
            for (double Height : {20.0, 72.0})
            {
                FitGatePart(FVector(68,0,Height), FVector(135,4.5,4.5));
                Disk(EColor::Steel, Station + FVector(X-71,Side*173,24+Height), 6.6, 8);
            }
            for (double XOffset : {11.0, 34.0, 58.0, 82.0, 106.0, 130.0})
            {
                FitGatePart(FVector(XOffset,0,46), FVector(3,3,50));
            }
            FitGatePart(FVector(131,0,63), FVector(8,7,12));
        }
    }
    // The separate unloading aisle leads toward the ramp instead of back to the gates.
    for (double X : {-524.0,-316.0,-108.0,100.0,308.0})
    {
        const FVector Arrow = Station + FVector(X,290,24.7);
        Box(EColor::Cream, Arrow, {33,5,1.2});
        for (double Wing : {-1.0,1.0})
        {
            Box(EColor::Cream, Arrow+FVector(16,Wing*6,0), {19,4,1.2}, FRotator(0,-Wing*42,0));
        }
    }
    SetCoasterGateAngle(75);
    BuildCoasterStationFront(Station);
    Views[1] = {Station + FVector(-730, -228, 181), Station + FVector(475, 28, 140)};
}

void AOutdoorParkMode::SetCoasterGateAngle(double Angle)
{
    CoasterGateAngle = Angle;
    for (int32 Index = 0; Index < CoasterGates.Num(); ++Index)
    {
        const double Side = Index < CoasterGates.Num()/2 ? -1 : 1;
        CoasterGates[Index]->SetRelativeRotation(FRotator(0, Side*Angle, 0));
    }
}

void AOutdoorParkMode::UpdateCoasterDispatch()
{
    const double Remaining = CoasterDistances.Last()-CoasterDistance;
    const ECoasterDispatch Next = !bCoasterActive ? ECoasterDispatch::Boarding
        : Remaining <= 0 ? ECoasterDispatch::Unloading
        : Remaining <= CoasterBrakeDistance ? ECoasterDispatch::Braking
        : (CoasterGateAngle > 0 || CoasterRestraintAngle > 0) ? ECoasterDispatch::Checking
        : ECoasterDispatch::Running;
    if (CoasterDispatch == Next)
    {
        return;
    }
    CoasterDispatch = Next;
    constexpr const TCHAR* Labels[] = {
        TEXT("可以登车"),TEXT("检查安全杠"),TEXT("列车运行中"),TEXT("列车进站"),TEXT("安全杠解锁")
    };
    const FColor Colors[] = {
        FColor(211,246,218),FColor(255,206,131),FColor(255,182,158),FColor(255,206,131),FColor(211,246,218)
    };
    constexpr int32 LampForPhase[] = {0,1,2,1,0};
    const int32 Phase = int32(Next);
    const int32 ActiveLamp = LampForPhase[Phase];
    if (CoasterDispatchSign)
    {
        CoasterDispatchSign->SetText(FText::FromString(Labels[Phase]));
        CoasterDispatchSign->SetTextRenderColor(Colors[Phase]);
    }
    for (int32 Lamp = 0; Lamp < UE_ARRAY_COUNT(CoasterDispatchLamps); ++Lamp)
    {
        if (auto* Light = CoasterDispatchLamps[Lamp].Get())
        {
            Light->SetVisibility(Lamp == ActiveLamp);
        }
    }
    if (Next == ECoasterDispatch::Running)
    {
        PlayParkCue(TEXT("ParkLatch"),CoasterCars[UE_ARRAY_COUNT(CoasterCars)-1].RestFrame.GetLocation(),.68f);
    }
}

FTransform AOutdoorParkMode::SampleCoaster(double Distance) const
{
    const double Length = CoasterDistances.Last();
    const double Wrapped = FMath::Fmod(Distance + Length, Length);
    const int32 End = FMath::Clamp(Algo::UpperBound(CoasterDistances, Wrapped), 1, CoasterDistances.Num() - 1);
    const double StartDistance = CoasterDistances[End - 1];
    const double SegmentLength = CoasterDistances[End] - StartDistance;
    const double Alpha = FMath::IsNearlyZero(SegmentLength) ? 0.0 : (Wrapped - StartDistance) / SegmentLength;
    const FVector Point = FMath::Lerp(CoasterPath[End - 1], CoasterPath[End], Alpha);
    const FVector Incoming = CoasterPath[End] - CoasterPath[End > 1 ? End - 2 : CoasterPath.Num() - 2];
    const FVector Outgoing = CoasterPath[End + 1 < CoasterPath.Num() ? End + 1 : 1] - CoasterPath[End - 1];
    FRotator Heading = FMath::Lerp(Incoming.GetSafeNormal(), Outgoing.GetSafeNormal(), Alpha).Rotation();
    Heading.Roll = FMath::Lerp(CoasterBank[End-1],CoasterBank[End],Alpha);
    return FTransform(Heading,Point);
}

void AOutdoorParkMode::UpdateCoaster(float DeltaSeconds)
{
    if (!bCoasterActive)
    {
        return;
    }
    const double Length = CoasterDistances.Last();
    if (CoasterDistance >= Length)
    {
        const double PreviousStoppedSeconds = CoasterStoppedSeconds;
        CoasterStoppedSeconds += DeltaSeconds;
        const double Opening = CoasterStoppedSeconds-CoasterArrivalHoldSeconds;
        if (PreviousStoppedSeconds < CoasterArrivalHoldSeconds && Opening >= 0)
        {
            PlayParkCue(TEXT("ParkLatch"),CoasterCars[UE_ARRAY_COUNT(CoasterCars)-1].RestFrame.GetLocation(),.44f,.76f);
        }
        SetCoasterRestraintAngle(CoasterRestraintOpen*FMath::SmoothStep(0.0,CoasterBarOpeningSeconds,Opening));
        SetCoasterGateAngle(75*FMath::SmoothStep(0.0,CoasterGateOpeningSeconds,Opening-CoasterBarOpeningSeconds));
        if (Opening >= CoasterBarOpeningSeconds+CoasterGateOpeningSeconds)
        {
            SetView(SelectedView);
            if (RideHint)
            {
                RideHint->SetText(FText::FromString(TEXT("已到站 · 再乘一圈")));
            }
        }
        return;
    }
    if (CoasterGateAngle > 0 || CoasterRestraintAngle > 0)
    {
        constexpr double GateSpeed = 138;
        constexpr double BarSpeed = 78;
        const double Remaining = FMath::Max(CoasterGateAngle/GateSpeed,CoasterRestraintAngle/BarSpeed);
        SetCoasterGateAngle(FMath::Max(0.0,CoasterGateAngle-DeltaSeconds*GateSpeed));
        SetCoasterRestraintAngle(FMath::Max(0.0,CoasterRestraintAngle-DeltaSeconds*BarSpeed));
        DeltaSeconds = FMath::Max(0.0f,DeltaSeconds-float(Remaining));
    }
    const FCoasterCar& Lead = CoasterCars[UE_ARRAY_COUNT(CoasterCars) - 1];
    const FTransform Current = SampleCoaster(Lead.StartDistance + CoasterDistance);
    const double Launch = FMath::SmoothStep(0.0, 640.0, CoasterDistance);
    const double Braking = FMath::SmoothStep(0.0, 2500.0, Length - CoasterDistance);
    const double Grade = Current.GetRotation().GetForwardVector().Z;
    const double Downhill = FMath::SmoothStep(0.0, .55, -Grade);
    const double Uphill = FMath::SmoothStep(.15, .65, Grade);
    CoasterSpeed = FMath::Lerp(210.0, 1060.0 + 1420.0 * Downhill - 440.0 * Uphill, Launch * Braking);
    const double TrackDistance = Lead.StartDistance+CoasterDistance;
    if (TrackDistance >= CoasterLiftStart && TrackDistance < CoasterLiftEnd)
    {
        const double Engagement = FMath::SmoothStep(CoasterLiftStart,CoasterLiftStart+450,TrackDistance)
            * (1-FMath::SmoothStep(CoasterLiftEnd-430,CoasterLiftEnd,TrackDistance));
        CoasterSpeed = FMath::Lerp(CoasterSpeed,CoasterLiftSpeed,Engagement);
    }
    const double PreviousDistance = CoasterDistance;
    const double Remaining = Length-PreviousDistance;
    CoasterSpeed = FMath::Min(CoasterSpeed,FMath::Sqrt(2*115.0*Remaining));
    CoasterDistance = FMath::Min(Length,PreviousDistance+CoasterSpeed*DeltaSeconds);
    if (TrackDistance < CoasterLiftStart && Lead.StartDistance+CoasterDistance >= CoasterLiftStart)
    {
        PlayParkCue(TEXT("ParkChain"),SampleCoaster(Lead.StartDistance+CoasterDistance).GetLocation(),.62f);
    }
    if (PreviousDistance < Length-CoasterBrakeDistance && CoasterDistance >= Length-CoasterBrakeDistance)
    {
        PlayParkCue(TEXT("ParkBrake"),SampleCoaster(Lead.StartDistance+CoasterDistance).GetLocation(),.63f);
        SetRideHintAvailable(false);
    }
    if (CoasterDistance >= Length)
    {
        CoasterSpeed = 0;
    }
    else if (!bRideHintAvailable && CoasterDistance > Length*.10 && CoasterDistance < Length-CoasterBrakeDistance)
    {
        RideControlsSeconds = FMath::Max(RideControlsSeconds,2.5);
        SetRideHintAvailable(true);
    }
    UpdateCoasterDispatch();

    for (const FCoasterCar& Car : CoasterCars)
    {
        if (Car.Body)
        {
            const FTransform Frame = SampleCoaster(Car.StartDistance + CoasterDistance);
            Car.Body->SetRelativeLocationAndRotation(Frame.GetLocation(), Frame.GetRotation());
        }
    }

    FollowCoaster();
}

void AOutdoorParkMode::StopCoaster()
{
    if (!bCoasterSeated && !bCoasterActive)
    {
        return;
    }
    for (const FCoasterCar& Car : CoasterCars)
    {
        if (Car.Body)
        {
            Car.Body->SetRelativeTransform(Car.RestFrame);
        }
    }
    bCoasterActive = false;
    bCoasterSeated = false;
    CoasterDistance = 0;
    CoasterSpeed = 0;
    CoasterStoppedSeconds = 0;
    SetCoasterGateAngle(75);
    SetCoasterRestraintAngle(CoasterRestraintOpen);
    UpdateCoasterDispatch();
}

void AOutdoorParkMode::BuildFerrisWheel(FVector C)
{
    const FVector Hub = C + FVector(0,0,2760);
    constexpr double Radius = 2380;
    FerrisHub = Hub;
    FerrisRotor = NewObject<USceneComponent>(this);
    FerrisRotor->SetupAttachment(ParkRoot);
    FerrisRotor->SetRelativeLocation(Hub);
    FerrisRotor->RegisterComponent();
    BuildFerrisStation(C);
    for (double Side : {-1.0, 1.0})
    {
        const FVector Foot = C + FVector(-380, Side*963, 61);
        const FVector RearFoot = C + FVector(380, Side*963, 61);
        Box(EColor::Concrete, Foot - FVector(0,0,29), {222,260,76});
        Box(EColor::Concrete, RearFoot - FVector(0,0,29), {222,260,76});
        Tube(EColor::Cream, Foot, Hub + FVector(-150,0,0), 72);
        Tube(EColor::Cream, RearFoot, Hub + FVector(150,0,0), 72);
        Tube(EColor::Steel, Foot, Foot + (Hub - Foot).GetSafeNormal()*135, 72);
        bRecordingFerrisRim = true;
        Hoop(EColor::Cream, Hub + FVector(Side*96,0,0), FVector::RightVector, FVector::UpVector, Radius, 19, 72);
        bRecordingFerrisRim = false;
    }
    Tube(EColor::Steel, Hub + FVector(-228,0,0), Hub + FVector(228,0,0), 145);
    Tube(EColor::Coral, Hub + FVector(-198,0,0), Hub + FVector(-227,0,0), 218);
    Tube(EColor::Gold, Hub + FVector(-232,0,0), Hub + FVector(-246,0,0), 151);
    const EColor Cabins[] = {EColor::Teal, EColor::Coral, EColor::Gold, EColor::Blue};
    constexpr int32 Gondolas = 16;
    for (int32 Index = 0; Index < Gondolas; ++Index)
    {
        const double Angle = UE_DOUBLE_TWO_PI * Index / Gondolas;
        const double NextAngle = UE_DOUBLE_TWO_PI * (Index+1) / Gondolas;
        const FVector Radial(0,FMath::Cos(Angle),FMath::Sin(Angle));
        const FVector Next(0,FMath::Cos(NextAngle),FMath::Sin(NextAngle));
        const FVector Hanger = Hub + Radial * Radius;
        bRecordingFerrisRim = true;
        for (double Side : {-1.0, 1.0})
        {
            const FVector Rim = Hanger + FVector(Side*96,0,0);
            Tube(EColor::Steel, Hub + FVector(Side*136,0,0), Rim, 8);
            Tube(EColor::Steel, Rim, Hub + Next*Radius + FVector(-Side*96,0,0), 8);
        }
        bRecordingFerrisRim = false;
        RecordingFerrisCabin = FerrisCabins.Add({Hanger, {}});
        const FVector Cabin = Hanger - FVector(0,0,225);
        const EColor Finish = Cabins[Index%4];
        Tube(EColor::Steel, Hanger-FVector(123,0,0), Hanger+FVector(123,0,0), 26);
        Tube(EColor::Steel, Hanger, Hanger-FVector(0,0,68), 23);
        RoundedBox(EColor::Steel, Cabin + FVector(0,0,177), {68,121,31});
        Form(EForm::FerrisShell, Finish, Cabin, FVector(100));
        RoundedBox(EColor::Steel, Cabin + FVector(0,0,-31), {215,187,13});
        RoundedBox(EColor::Cream,Cabin+FVector(0,0,141),{210,154,11});
        RoundedBox(EColor::Steel,Cabin+FVector(0,0,134),{125,23,6});
        Box(EColor::IvoryLight,Cabin+FVector(0,0,130.5),{110,11,2});
        // The boardable cabin carries the passenger-visible details at full resolution.
        const bool bPlayerCabin = Index == FerrisBoardingCabin;
        if (bPlayerCabin)
        {
            RoundedBox(EColor::FerrisFloor,Cabin+FVector(0,0,-23),{207,164,4});
            RoundedBox(EColor::Steel,Cabin+FVector(-110,0,-23.1),{13,153,2});
            for (double Side : {-1.,1.})
            {
                const FVector Vent = Cabin+FVector(Side*82,0,132);
                RoundedBox(EColor::Steel,Vent,{14,97,4});
                Box(EColor::Asphalt,Vent+FVector(0,0,-2.3),{9,88,1});
                for (int32 Slot = -6; Slot <= 6; ++Slot)
                {
                    Box(EColor::Steel,Vent+FVector(0,Slot*6.3,-3),{9.5,1.7,1.4},FRotator(0,0,12));
                }
                Beam(EColor::Steel,Cabin+FVector(-96,Side*63,-20.6),
                    Cabin+FVector(95,Side*63,-20.6),1.4);
                Tube(EColor::Steel,Cabin+FVector(-85,Side*94,114),
                    Cabin+FVector(85,Side*94,114),2.8);
                for (double X : {-85.,85.})
                {
                    Tube(EColor::Steel,Cabin+FVector(X,Side*94,114),Cabin+FVector(X,Side*103,114),3.2);
                }
            }
        }
        for (double Side : {-1.,1.})
        {
            const FVector Bench = Cabin + FVector(0,Side*72,0);
            RoundedBox(EColor::Steel,Bench+FVector(0,0,-6),{153,31,43});
            RoundedBox(Finish,Bench+FVector(0,Side*16,47),{153,14,61},FRotator(0,0,Side*8));
            for (double X : {-38.,38.})
            {
                const FVector Cushion = Bench + FVector(X,-Side*2,0);
                RoundedBox(EColor::FerrisFabric,Cushion+FVector(0,0,19),{73,37,14});
                RoundedBox(EColor::FerrisFabric,Cushion+FVector(0,Side*12,48),{72,11,45},FRotator(0,0,Side*8));
                Tube(EColor::Cream,Cushion+FVector(-29,-Side*17,21),Cushion+FVector(29,-Side*17,21),1.2);
                if (bPlayerCabin)
                {
                    for (double End : {-29.,29.})
                    {
                        const FVector Seam = Cushion+FVector(End,-Side*17,21);
                        Tube(EColor::Cream,Seam,Seam+FVector(0,Side*30,0),1.15);
                    }
                    const FVector Back = Cushion+FVector(0,Side*6,61);
                    Tube(EColor::Cream,Back-FVector(29,0,0),Back+FVector(29,0,0),1.1);
                }
            }
            const FVector Grab = Cabin + FVector(0,Side*98,86);
            Tube(EColor::Steel,Grab-FVector(54,0,0),Grab+FVector(54,0,0),3.5);
            for (double X : {-53.,53.})
            {
                Tube(EColor::Steel,Grab+FVector(X,0,0),Grab+FVector(X,Side*10,0),3.8);
            }
        }
        // Fixed header and floor guide remain in place when the door leaves slide apart.
        RoundedBox(EColor::Steel,Cabin+FVector(-122,0,136),{8,224,8});
        RoundedBox(EColor::Steel,Cabin+FVector(-120,0,-27),{13,224,6});
        Tube(EColor::Gold,Cabin+FVector(-126,-70,-23.7),Cabin+FVector(-126,70,-23.7),1.8);
        for (double Y : {-55.,0.,55.})
        {
            RoundedBox(EColor::Cream,Cabin+FVector(-120,Y,-23.7),{8,33,1.2});
        }
        if (bPlayerCabin)
        {
            for (const double Side : {-1.,1.})
            {
                Box(EColor::Asphalt,Cabin+FVector(-121,Side*72,55),{4.8,2.8,159});
                RoundedBox(EColor::Steel,Cabin+FVector(-121,Side*74,56),{3.2,7,23});
                for (const double Z : {48.,64.})
                {
                    Tube(EColor::Cream,Cabin+FVector(-124,Side*74,Z),Cabin+FVector(-122,Side*74,Z),2.3);
                }
            }
            for (const double X : {-124.,-117.})
            {
                Box(EColor::Asphalt,Cabin+FVector(X,0,-23.2),{1.55,140,1.1});
            }
            for (const double Y : {-65.,-36.,-12.,12.,36.,65.})
            {
                Disk(EColor::Steel,Cabin+FVector(-114,Y,-22.2),1.25,.6);
            }
        }
        const FVector Corners[] = {{118,-75,0},{118,75,0},{74,108,0},{-74,108,0},
            {-118,75,0},{-118,-75,0},{-74,-108,0},{74,-108,0}};
        for (int32 Pane = 0; Pane < UE_ARRAY_COUNT(Corners); ++Pane)
        {
            const FVector A = Corners[Pane];
            const FVector B = Corners[(Pane+1)%UE_ARRAY_COUNT(Corners)];
            const FVector Edge = B-A;
            const FVector Middle = Cabin + (A+B)*.5;
            const FRotator Facing(0,Edge.Rotation().Yaw-90,0);
            Tube(EColor::Steel, Cabin+A+FVector(0,0,19), Cabin+A+FVector(0,0,143), 5.2);
            Tube(EColor::Cream, Cabin+A+FVector(0,0,139), Cabin+B+FVector(0,0,139), 5.8);
            if (Pane != 4)
            {
                Box(EColor::Glazing, Middle + FVector(0,0,80), {1.3,Edge.Size()-4,114}, Facing);
                Tube(EColor::Cream, Cabin+A+FVector(0,0,23), Cabin+B+FVector(0,0,23), 4.8);
            }
        }
        if (Index == FerrisBoardingCabin)
        {
            FerrisDoorStart = FerrisCabins[Index].Parts.Num();
        }
        for (double Side : {-1.0,1.0})
        {
            const FVector Door = Cabin + FVector(-123,Side*35,0);
            RoundedBox(Finish, Door + FVector(0,0,-5), {6,68,57});
            Tube(EColor::Steel,Door+FVector(0,-31,24),Door+FVector(0,31,24),3.6);
            Tube(EColor::Steel,Door+FVector(0,-31,135),Door+FVector(0,31,135),4.5);
            Box(EColor::Glazing, Door + FVector(0,0,78), {1.3,64,111});
            Tube(EColor::Steel, Door + FVector(0,-34,-25), Door + FVector(0,-34,137), 4.5);
            Tube(EColor::Steel, Door + FVector(0,34,-25), Door + FVector(0,34,137), 4.5);
            const FVector Latch = Door + FVector(0,-Side*30,52);
            RoundedBox(EColor::Steel,Latch,{3.5,8,26});
            for (double Height : {-8.,8.})
            {
                Tube(EColor::Steel,Latch+FVector(1,0,Height),Latch+FVector(7,0,Height),2.7);
            }
            Tube(EColor::Cream,Latch+FVector(7,0,-8),Latch+FVector(7,0,8),2.9);
        }
    }
    RecordingFerrisCabin = INDEX_NONE;
    bRecordingFerrisRim = true;
    for (int32 Step = 0; Step < 48; ++Step)
    {
        const double A = UE_DOUBLE_TWO_PI * Step / 48.0;
        Form(EForm::Sphere, EColor::IvoryLight, Hub + FVector(-108, Radius * FMath::Cos(A), Radius * FMath::Sin(A)), {23,27,27});
    }
    bRecordingFerrisRim = false;
    Views[2] = {C + FVector(-1375,-235,188), C + FVector(-120,-42,305)};
    BuildFerrisForecourt(C);
    const FVector SummitHanger = Hub + FVector(0,0,Radius);
    FerrisObservation = {SummitHanger + FerrisSeatEye, C + FVector(-7520,-850,3140)};
    // Project through the unobstructed portion of the closed door pane from the seated eye.
    for (const FVector& WindowPoint : {FVector(-123,16,90),FVector(-123,42,106),FVector(-123,62,68)})
    {
        const FVector GlassPoint = SummitHanger - FVector(0,0,225) + WindowPoint;
        const FVector Point = FerrisObservation.Eye + (GlassPoint-FerrisObservation.Eye)*18.25;
        ConstellationNodes.Add(Point);
        Form(EForm::Sphere,EColor::Glow,Point,{67,67,67},FRotator::ZeroRotator,true);
    }
    SetFerrisPose(0);
}

void AOutdoorParkMode::SetFerrisPose(double Angle)
{
    const FQuat Rotation(FVector::ForwardVector, Angle);
    FerrisRotor->SetRelativeRotation(Rotation);
    PositionFerrisPlatformGates();
    TSet<UInstancedStaticMeshComponent*> Changed;
    for (int32 CabinIndex = 0; CabinIndex < FerrisCabins.Num(); ++CabinIndex)
    {
        const FHangingAssembly& Cabin = FerrisCabins[CabinIndex];
        const FVector Offset = FerrisHub + Rotation.RotateVector(Cabin.Hanger - FerrisHub) - Cabin.Hanger;
        for (int32 PartIndex = 0; PartIndex < Cabin.Parts.Num(); ++PartIndex)
        {
            const FRidePart& Part = Cabin.Parts[PartIndex];
            FTransform Pose = Part.Rest;
            Pose.AddToTranslation(Offset);
            if (CabinIndex == FerrisBoardingCabin && PartIndex >= FerrisDoorStart)
            {
                const double Side = FMath::Sign(Part.Rest.GetLocation().Y - Cabin.Hanger.Y);
                Pose.AddToTranslation(FVector(0,FerrisDoorTravel * Side * FerrisDoorOpen,0));
            }
            Part.Mesh->UpdateInstanceTransform(Part.Instance, Pose, false, false, true);
            Changed.Add(Part.Mesh);
        }
    }
    for (auto* Mesh : Changed)
    {
        Mesh->MarkRenderStateDirty();
    }
}

void AOutdoorParkMode::StartFerrisRide()
{
    FerrisTime = 0;
    const FVector DoorLatch = FerrisCabins[FerrisBoardingCabin].Hanger+FVector(-123,0,-173);
    PlayParkCue(TEXT("ParkFerrisDoor"),DoorLatch,.60f,.90f);
    bFerrisWalkupBoarded = WalkupRide == 2;
    if (ReturnLabel && RideHint)
    {
        ReturnLabel->SetText(FText::FromString(TEXT("返回站台")));
        RideHint->SetText(FText::FromString(TEXT("座舱上升")));
    }
    UpdateFerrisWheel(0);
}

void AOutdoorParkMode::UpdateFerrisWheel(float DeltaSeconds)
{
    if (FerrisTime < 0)
    {
        return;
    }
    constexpr double DescendAt = FerrisRiseSeconds + FerrisSummitSeconds;
    constexpr double End = DescendAt + FerrisDescentSeconds;
    const double Previous = FerrisTime;
    FerrisTime = FMath::Min(FerrisTime + DeltaSeconds, End);
    if (FerrisTime >= End)
    {
        SetView(2);
        return;
    }
    FerrisDoorOpen = 1 - FMath::SmoothStep(0.0,FerrisClosingSeconds,FerrisTime);
    const double Ascent = FMath::SmoothStep(FerrisClosingSeconds, FerrisRiseSeconds, FerrisTime);
    const double Descent = FMath::SmoothStep(DescendAt, End, FerrisTime);
    const double Angle = UE_DOUBLE_PI * (Ascent + Descent);
    SetFerrisPose(Angle);
    const FQuat Rotation(FVector::ForwardVector, Angle);
    const FVector Hanger = FerrisCabins[FerrisBoardingCabin].Hanger;
    const FVector Eye = FerrisHub + Rotation.RotateVector(Hanger-FerrisHub) + FerrisSeatEye;
    FRotator Facing = (FerrisObservation.LookAt - FerrisObservation.Eye).Rotation();
    if (bWasXR)
    {
        Facing.Pitch = 0;
    }
#if WITH_EDITOR
    if (!CaptureDirectory.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("ParkCaptureFerrisInterior")))
    {
        Facing.Pitch -= 28;
    }
#endif
    ViewCamera->SetActorLocationAndRotation(Eye - FVector(0,0,bWasXR ? ControlEyeHeight : 0), Facing);
    PositionRideControls();
    if (Previous < FerrisRiseSeconds && FerrisTime >= FerrisRiseSeconds && FerrisTime < DescendAt)
    {
        ToggleEffect();
        if (RideHint)
        {
            RideHint->SetText(FText::FromString(TEXT("捏合连星  0 / 3")));
            RideControlsSeconds = 2.8;
        }
    }
    if (Previous < DescendAt && FerrisTime >= DescendAt)
    {
        if (bEffectVisible)
        {
            ToggleEffect();
        }
        ResetConstellation();
        if (RideHint)
        {
            SetRideHintAvailable(false);
        }
    }
}

void AOutdoorParkMode::BuildLogFlume(FVector C)
{
    const FVector Pool = C + FVector(-723,-255,62);
    const FVector Summit = C + FVector(1590,-245,1420);
    const FVector Runout = C + FVector(-880,-245,112);
    Pavilion(C + FVector(-1840,686,0), {478,580}, 337, EColor::Coral);
    Sign(C + FVector(-2103,680,298), TEXT("激流勇进"));
    Box(EColor::Concrete, Pool - FVector(0,0,35), {2260,925,60});
    BuildFlumeWaterStrip(Pool+FVector(1037,0,38),Pool+FVector(-1037,0,38),752,.21f,.13f);
    const auto MasonryEdge = [&](FVector Center, FVector Along, double Length)
    {
        const FRotator Bearing = Along.Rotation();
        const int32 Count = FMath::CeilToInt(Length / 82.0);
        const double Block = Length / Count;
        Box(EColor::Concrete, Center, {Length,55,48}, Bearing);
        for (int32 Course = 0; Course < 2; ++Course)
        {
            for (int32 Segment = 0; Segment <= Count; ++Segment)
            {
                const double Start = FMath::Max(0.0, (Segment - Course*.5)*Block);
                const double End = FMath::Min(Length, (Segment + 1 - Course*.5)*Block);
                if (End - Start <= 1.4)
                {
                    continue;
                }
                const FVector Position = Center + Along*((Start+End-Length)*.5)
                    + FVector(0,0,Course*23-12);
                RoundedBox(EColor::Concrete, Position, {End-Start-1.4,59,22}, Bearing);
            }
        }
        for (int32 Slab = 0; Slab < Count; ++Slab)
        {
            const FVector Position = Center + Along*((Slab+.5)*Block-Length*.5) + FVector(0,0,28);
            RoundedBox(EColor::Concrete, Position, {Block-1.2,69,12}, Bearing);
        }
    };
    for (double Side : {-1.0, 1.0})
    {
        const FVector Edge = Pool + FVector(0,Side*385,22);
        if (Side < 0)
        {
            MasonryEdge(Edge, FVector::ForwardVector, 2160);
        }
        else
        {
            // Leave a continuous water opening for boats leaving the loading pool.
            MasonryEdge(C + FVector(-1741,130,84), FVector::ForwardVector, 124);
            MasonryEdge(C + FVector(-465,130,84), FVector::ForwardVector, 1640);
        }
        const FVector Upper = Summit + FVector(0,Side*96,42);
        const FVector Lower = Runout + FVector(0,Side*96,42);
        const FRotator ChutePitch = (Upper-Lower).Rotation();
        const FVector ChuteCap = FVector(0,0,21);
        Box(EColor::Teal,(Upper+Lower)*.5,{FVector::Distance(Upper,Lower),23,49},ChutePitch);
        Tube(EColor::Steel, Upper+ChuteCap, Lower+ChuteCap, 7);
        for (double T : {0.18,0.39,0.63,0.84})
        {
            const FVector Collar = FMath::Lerp(Upper,Lower,T)+FVector(0,Side*2.5,0);
            Box(EColor::Steel,Collar,{5,22,43},ChutePitch);
        }
        for (double T : {0.16, 0.34, 0.52, 0.70, 0.88})
        {
            const FVector Support = FMath::Lerp(Upper, Lower, T);
            Tube(EColor::Steel, FVector(Support.X, Support.Y, 88), Support, 18);
        }
    }
    for (double End : {-1.0,1.0})
    {
        MasonryEdge(Pool + FVector(1080*End,0,22), FVector::RightVector, 810);
    }
    BuildFlumeWaterStrip(Summit+FVector(0,0,8),Runout+FVector(0,0,8),179,5.1f,.96f);
    for (double Side : {-1.0,1.0})
    {
        PlaceSceneryProp(ParkRoot, TEXT("/Game/RealScenery/FlumeRock/rock_face_02/StaticMeshes/rock_face_02"),
            Summit + FVector(74,Side*382,-1390), Side < 0 ? -22 : 19, Side < 0 ? 3.25f : 2.95f);
        PlaceSceneryProp(ParkRoot, TEXT("/Game/RealScenery/FlumeRock/rock_face_02/StaticMeshes/rock_face_02"),
            Summit + FVector(-328,Side*256,-1405), Side < 0 ? 25 : -19, Side < 0 ? 1.58f : 1.32f);
    }
    struct FBoulderPlacement
    {
        FVector Offset;
        double Yaw;
        float Scale;
    };
    const FBoulderPlacement BoulderBank[] = {
        {{-128,-767,1}, -61, .72f},
        {{45,-789,1}, 43, 1.16f},
        {{218,-859,1}, -27, 1.64f},
        {{358,-1006,1}, 88, 1.27f},
        {{461,-829,1}, 18, 2.07f},
        {{705,-1032,1}, -72, 1.68f},
        {{128,180,1}, 30, .83f},
        {{278,243,1}, -55, 1.29f},
    };
    for (const FBoulderPlacement& Rock : BoulderBank)
    {
        PlaceSceneryProp(ParkRoot, TEXT("/Game/RealScenery/FlumeBoulder/Boulder/StaticMeshes/Boulder"),
            C + Rock.Offset, Rock.Yaw, Rock.Scale);
    }
    for (const FVector& Offset : {FVector(-224,-755,1), FVector(-38,-879,1), FVector(135,-955,1),
         FVector(299,-1005,18), FVector(609,-1130,1), FVector(31,237,1)})
    {
        Shrub(C + Offset, 109);
    }
    const FVector LiftFoot = C + FVector(-210,524,99);
    const FVector LiftHead = Summit + FVector(42,758,8);
    const FVector LiftAxis = (LiftHead-LiftFoot).GetSafeNormal();
    const FVector LiftAcross = FVector::CrossProduct(FVector::UpVector,LiftAxis).GetSafeNormal();
    for (double Side : {-1.0,1.0})
    {
        const FVector Across = LiftAcross*Side*87;
        Tube(EColor::Steel, LiftFoot+Across, LiftHead+Across, 14);
        Tube(EColor::Gold, LiftFoot+Across+FVector(0,0,97), LiftHead+Across+FVector(0,0,97), 6.5);
        for (int32 Post = 0; Post <= 7; ++Post)
        {
            const FVector Base = FMath::Lerp(LiftFoot,LiftHead,Post/7.0)+Across;
            Tube(EColor::Teal, Base, Base+FVector(0,0,97), 8);
            if (Post > 1 && Post%2 == 1)
            {
                Tube(EColor::Teal, FVector(Base.X,Base.Y,20), Base, 19);
            }
        }
    }
    const FVector ConveyorStart = LiftFoot - LiftAcross*184;
    const FVector ConveyorEnd = LiftHead - LiftAcross*184;
    const FRotator ConveyorFacing = (ConveyorEnd - ConveyorStart).Rotation();
    Box(EColor::Steel, (ConveyorStart+ConveyorEnd)*0.5,
        {FVector::Distance(ConveyorStart,ConveyorEnd),138,20}, ConveyorFacing);
    for (double Side : {-1.0,1.0})
    {
        const FVector Offset = LiftAcross*Side*75 + FVector(0,0,29);
        Tube(EColor::Teal, ConveyorStart+Offset, ConveyorEnd+Offset, 13);
    }
    FlumeLiftStart = ConveyorStart + FVector(0,0,37);
    FlumeLiftEnd = ConveyorEnd + FVector(0,0,37);
    const FRotator LiftFacing = LiftAxis.Rotation();
    for (int32 Tread = 0; Tread <= 25; ++Tread)
    {
        const FVector Center = FMath::Lerp(LiftFoot,LiftHead,Tread/25.0);
        Box(EColor::Steel, Center, {25,169,11}, LiftFacing);
    }
    Box(EColor::Steel, LiftHead + FVector(-25,-313,-16), {106,658,34});
    Tube(EColor::Gold, LiftHead + FVector(-79,-630,70), LiftHead + FVector(-79,10,70), 8);
    Tube(EColor::Gold, LiftHead + FVector(23,-630,70), LiftHead + FVector(23,10,70), 8);
    for (double Y : {-625.0,-315.0,0.0})
    {
        Tube(EColor::Teal, LiftHead+FVector(-79,Y,-24), LiftHead+FVector(-79,Y,70), 9);
        Tube(EColor::Teal, LiftHead+FVector(23,Y,-24), LiftHead+FVector(23,Y,70), 9);
    }
    for (double Side : {-1.0,1.0})
    {
        Tree(C + FVector(690,Side*950,5), 1.22, false);
        Tree(C + FVector(-380,Side*1150,5), 0.86, false);
    }
    BuildFlumeBoardwalk(C);
    FlumeBoat = NewObject<UProceduralMeshComponent>(this);
    FlumeBoat->SetupAttachment(ParkRoot);
    FlumeBoat->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    struct FHullStation { double X, Width, Rise; };
    const FHullStation Hull[] = {
        {-157,.21,8}, {-144,.47,5}, {-119,.72,1}, {-83,.94,0},
        {-36,1,0}, {28,1,0}, {76,.96,0}, {110,.82,2},
        {139,.58,8}, {156,.31,14}, {162,.17,16}
    };
    const TArray<double> CrossSection = {-1.0, -0.94, -0.65, 0.0, 0.65, 0.94, 1.0, 0.84, 0.62, 0.0, -0.62, -0.84};
    const TArray<double> Depth = {18, -8, -31, -41, -31, -8, 18, 19, -5, -13, -5, 19};
    TArray<FVector> Vertices, Normals;
    TArray<int32> ShellFaces, InteriorFaces;
    TArray<FVector2D> UVs;
    const int32 Columns = CrossSection.Num();
    for (int32 Row = 0; Row < UE_ARRAY_COUNT(Hull); ++Row)
    {
        for (int32 Column = 0; Column < Columns; ++Column)
        {
            const auto& Station = Hull[Row];
            Vertices.Emplace(Station.X,57*CrossSection[Column]*Station.Width,
                Depth[Column]*Station.Width+Station.Rise);
            UVs.Emplace((Station.X+157)/175,Column*.15);
            Normals.Add(FVector::ZeroVector);
            if (Row > 0)
            {
                const int32 A = (Row-1)*Columns+Column;
                const int32 B = (Row-1)*Columns+(Column+1)%Columns;
                auto& Faces = Column < 6 ? ShellFaces : InteriorFaces;
                Faces.Append({A,A+Columns,B+Columns,A,B+Columns,B});
            }
        }
    }
    // Close the two ends and skin the bow above the passenger footwell.
    const auto AddHullPoint = [&](FVector Point)
    {
        const int32 Index = Vertices.Add(Point);
        Normals.Add(FVector::ZeroVector);
        UVs.Emplace(Point.X/88,Point.Y/88);
        return Index;
    };
    for (const bool bBow : {false,true})
    {
        const int32 Row = bBow ? UE_ARRAY_COUNT(Hull)-1 : 0;
        const FHullStation& Station = Hull[Row];
        const FVector End(Station.X,0,Station.Rise+18*Station.Width);
        const FVector InsideOffset(bBow ? -1.1 : 1.1,0,0);
        const int32 EndCenter = AddHullPoint(End);
        const int32 InsideCenter = AddHullPoint(End+InsideOffset);
        const int32 FirstInsideEdge = Vertices.Num();
        for (int32 Edge = 0; Edge <= 6; ++Edge)
        {
            AddHullPoint(Vertices[Row*Columns+Edge]+InsideOffset);
        }
        for (int32 Edge = 0; Edge < 6; ++Edge)
        {
            const int32 A = Row*Columns+Edge;
            const int32 B = FirstInsideEdge+Edge;
            ShellFaces.Append({EndCenter,bBow ? A+1 : A,bBow ? A : A+1});
            InteriorFaces.Append({InsideCenter,bBow ? B : B+1,bBow ? B+1 : B});
        }
    }
    for (int32 Row = UE_ARRAY_COUNT(Hull)-3; Row < UE_ARRAY_COUNT(Hull); ++Row)
    {
        const auto& Station = Hull[Row];
        const int32 D = AddHullPoint({Station.X,-55*Station.Width,Station.Rise+18*Station.Width+.8});
        AddHullPoint({Station.X,0,Station.Rise+18*Station.Width+2.8});
        AddHullPoint({Station.X,55*Station.Width,Station.Rise+18*Station.Width+.8});
        if (Row > UE_ARRAY_COUNT(Hull)-3)
        {
            for (int32 Strip = 0; Strip < 2; ++Strip)
            {
                const int32 B = D+Strip;
                InteriorFaces.Append({B-3,B-2,B,B-2,B+1,B});
            }
        }
    }
    for (const TArray<int32>* Faces : {&ShellFaces,&InteriorFaces})
    {
        for (int32 Index = 0; Index < Faces->Num(); Index += 3)
        {
            const int32 A = (*Faces)[Index], B = (*Faces)[Index+1], D = (*Faces)[Index+2];
            const FVector Normal = FVector::CrossProduct(Vertices[D]-Vertices[A],Vertices[B]-Vertices[A]);
            Normals[A] += Normal;
            Normals[B] += Normal;
            Normals[D] += Normal;
        }
    }
    for (FVector& Normal : Normals)
    {
        Normal.Normalize();
    }
    FlumeBoat->CreateMeshSection_LinearColor(0,Vertices,ShellFaces,Normals,UVs,{},{},false);
    FlumeBoat->CreateMeshSection_LinearColor(1,Vertices,InteriorFaces,Normals,UVs,{},{},false);
    if (Surface)
    {
        auto* Gelcoat = UMaterialInstanceDynamic::Create(Surface,FlumeBoat);
        Gelcoat->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.30f,.072f,.045f));
        Gelcoat->SetScalarParameterValue(TEXT("Roughness"),.49);
        FlumeBoat->SetMaterial(0,Gelcoat);
    }
    FlumeBoat->SetMaterial(1,OakSurface);
    FlumeBoat->RegisterComponent();
    FlumeStart = Summit + FVector(0,0,41);
    FlumeSplash = Runout + FVector(0,0,28);
    BuildFlumeCourse(C);
    ResetFlumeBoat();
    for (int32 Seat = 0; Seat < 3; ++Seat)
    {
        auto* Bench = PlaceSceneryProp(FlumeBoat, TEXT("/Engine/BasicShapes/Cube"),
            FVector(Seat*71-68,0,7), 0, 1.0f);
        if (Bench)
        {
            Bench->SetRelativeScale3D(FVector(0.27,0.86,0.13));
            Bench->SetMaterial(0, OakSurface);
            auto* Back = PlaceSceneryProp(FlumeBoat, TEXT("/Engine/BasicShapes/Cube"),
                FVector(Seat*71-86,0,27), 0, 1.0f);
            if (Back)
            {
                Back->SetRelativeScale3D(FVector(.09,.86,.32));
                auto* Upholstery = UMaterialInstanceDynamic::Create(Surface, Back);
                Upholstery->SetVectorParameterValue(TEXT("Tint"), FLinearColor(.051f,.15f,.134f));
                Upholstery->SetScalarParameterValue(TEXT("Roughness"), .86);
                Back->SetMaterial(0, Upholstery);
            }
        }
    }
    const auto RailPiece = [&](FVector A, FVector B, double Diameter, UMaterialInterface* Finish)
    {
        const FVector Delta = B-A;
        if (auto* Fitting = PlaceSceneryProp(FlumeBoat,TEXT("/Engine/BasicShapes/Cylinder"),(A+B)*.5,0,1))
        {
            Fitting->SetRelativeRotation(FRotationMatrix::MakeFromZ(Delta).Rotator());
            Fitting->SetRelativeScale3D(FVector(Diameter,Diameter,Delta.Size()) / 100);
            Fitting->SetMaterial(0,Finish);
        }
    };
    UMaterialInterface* GripFinish = Surface;
    if (Surface)
    {
        auto* Rubber = UMaterialInstanceDynamic::Create(Surface,FlumeBoat);
        Rubber->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.035f,.055f,.054f));
        Rubber->SetScalarParameterValue(TEXT("Roughness"),.82f);
        GripFinish = Rubber;
    }
    for (double Side : {-1.,1.})
    {
        const auto At = [&](double X, double Y, double Z) { return FVector(X,Y*Side,Z); };
        RailPiece(At(-123,46,14),At(-83,56,18),7,SteelSurface);
        RailPiece(At(-83,56,18),At(81,56,18),7,SteelSurface);
        RailPiece(At(81,56,18),At(128,44,14),7,SteelSurface);
        RailPiece(At(53,48,16),At(53,48,38),4.4,SteelSurface);
        RailPiece(At(98,44,15),At(98,44,38),4.4,SteelSurface);
        RailPiece(At(53,48,38),At(98,44,38),5.2,SteelSurface);
        RailPiece(At(59,47.47,38),At(92,44.53,38),6.6,GripFinish);
    }
    BuildFlumeSpray();
    Views[3] = {C + FVector(-2400, -605, 177), C + FVector(-350, -215, 420)};
}

void AOutdoorParkMode::StartFlume(bool bRide)
{
    FlumeTime = 0;
    bFlumeRiding = bRide;
    bFlumeDocked = false;
    FlumeDockBoardSign->SetText(FText::FromString(TEXT("暂停登船")));
    FlumeDockBoardSign->SetTextRenderColor(FColor(149,176,166));
    if (RideHint)
    {
        SetRideHintAvailable(false);
    }
    if (bRide && ReturnLabel)
    {
        ReturnLabel->SetText(FText::FromString(TEXT("返回站台")));
    }
    UpdateFlume(0);
    PositionRideControls();
}

void AOutdoorParkMode::FollowFlumeBoat(float DeltaSeconds)
{
    const FTransform Boat = FlumeBoat->GetComponentTransform();
    const FRotator BoatHeading = Boat.Rotator();
    const FVector Eye = Boat.GetLocation() + FRotator(0,BoatHeading.Yaw,0).RotateVector(FVector(3,0,103));
    const FRotator Facing(bWasXR ? 0 : FMath::Clamp(BoatHeading.Pitch,-9.0,9.0), BoatHeading.Yaw, 0);
    const FRotator Look = DeltaSeconds > 0
        ? FMath::RInterpTo(ViewCamera->GetActorRotation(), Facing, DeltaSeconds, 5.5) : Facing;
    ViewCamera->SetActorLocationAndRotation(Eye - FVector(0,0,bWasXR ? ControlEyeHeight : 0), Look);
    PositionRideControls();
}

void AOutdoorParkMode::UpdateFlume(float DeltaSeconds)
{
    if (FlumeTime < 0)
    {
        return;
    }
    const double Previous = FlumeTime;
    FlumeTime += DeltaSeconds;
    const double Climb = FlumeTime - FlumeCruiseSeconds;
    const double Transfer = Climb - FlumeLiftSeconds;
    const double Descent = Transfer - FlumeTurnSeconds;
    const double Coast = Descent - FlumeDropSeconds;
    if (Previous < FlumeCruiseSeconds && Climb >= 0)
    {
        PlayParkCue(TEXT("ParkChain"),FlumeLiftStart,.52f,.86f);
    }
    if (Previous < FlumeCruiseSeconds+FlumeLiftSeconds+FlumeTurnSeconds+FlumeDropSeconds && Coast >= 0)
    {
        PlayParkCue(TEXT("ParkBoatSplash"),FlumeSplash,.72f);
    }
    const FRotator LiftDirection = (FlumeLiftEnd-FlumeLiftStart).Rotation();
    const FRotator DropDirection = (FlumeSplash-FlumeStart).Rotation();
    if (Previous < FlumeDepartureSeconds)
    {
        FlumeGangway->SetRelativeRotation(FRotator(82*FMath::SmoothStep(0.0,FlumeDepartureSeconds,FlumeTime),0,0));
    }
    if (Climb < 0)
    {
        FlumeBoat->SetRelativeTransform(SampleFlumeCourse(FlumeCruise,FlumeCruiseDistances,
            FlumeCruiseProgress(FlumeTime)));
        PositionFlumeWake(FlumeTime,false);
    }
    else if (Transfer < 0)
    {
        const double Progress = Climb/FlumeLiftSeconds;
        FlumeBoat->SetRelativeLocationAndRotation(FMath::Lerp(FlumeLiftStart,FlumeLiftEnd,Progress), LiftDirection);
        PositionFlumeWake(-1,false);
    }
    else if (Descent < 0)
    {
        FlumeBoat->SetRelativeTransform(SampleFlumeCourse(FlumeTurn, FlumeTurnDistances,
            Transfer/FlumeTurnSeconds));
        PositionFlumeWake(-1,false);
    }
    else if (Coast < 0)
    {
        const double Progress = FMath::Square(Descent/FlumeDropSeconds);
        FlumeBoat->SetRelativeLocationAndRotation(FMath::Lerp(FlumeStart,FlumeSplash,Progress), DropDirection);
        PositionFlumeWake(-1,false);
    }
    else
    {
        const double T = FMath::Clamp(Coast/FlumeReturnSeconds, 0, 1);
        const double Travel = 1 - FMath::Pow(1 - T, 2.2);
        FTransform Return = SampleFlumeCourse(FlumeReturn, FlumeReturnDistances, Travel);
        Return.SetRotation(FQuat::Slerp(DropDirection.Quaternion(), Return.GetRotation(),
            FMath::SmoothStep(0.0,.48,Coast)));
        FlumeBoat->SetRelativeTransform(Return);
        PositionFlumeSpray(Coast);
        PositionFlumeWake(T < 1 ? Coast : -1,true);
        if (T >= 1)
        {
            const double Moored = Coast-FlumeReturnSeconds;
            FlumeGangway->SetRelativeRotation(FRotator(82*(1-FMath::SmoothStep(0.0,FlumeDockingSeconds,Moored)),0,0));
            if (Moored >= FlumeDockingSeconds)
            {
                FlumeTime = -1;
                bFlumeDocked = bFlumeRiding;
                FlumeDockBoardSign->SetText(FText::FromString(bFlumeDocked ? TEXT("可以下船") : TEXT("登船")));
                FlumeDockBoardSign->SetTextRenderColor(FColor(211,246,218));
                if (bFlumeDocked && ReturnLabel)
                {
                    ReturnLabel->SetText(FText::FromString(TEXT("下船")));
                }
                else if (RideHint)
                {
                    SetRideHintAvailable(true);
                    RideHint->SetText(FText::FromString(TEXT("再放一艘")));
                }
                PositionRideControls();
            }
        }
    }
    if (bFlumeRiding)
    {
        FollowFlumeBoat(DeltaSeconds);
    }
}

void AOutdoorParkMode::BuildBumperCars(FVector C)
{
    using namespace OutdoorParkLayout;
    BumperCenter = C;
    constexpr double FloorHeight = OutdoorParkLayout::BumperDrivingFloorZ;
    constexpr double GridHeight = OutdoorParkLayout::BumperContactGridZ;
    Box(EColor::Concrete, C + FVector(0,0,10), {2120,2670,20});
    BuildBumperPavilion(C);
    Box(EColor::Steel, C + FVector(0,0,26), {1390,2260,18});
    if (auto* Floor = PlaceSceneryProp(ParkRoot,TEXT("/Engine/BasicShapes/Plane"),C+FVector(0,0,FloorHeight),0,1.0f))
    {
        Floor->SetRelativeScale3D(FVector(13.9,22.6,1));
        if (auto* Finish = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/ParkBumperFloor")))
        {
            auto* SteelFloor = UMaterialInstanceDynamic::Create(Finish,Floor);
            SteelFloor->SetVectorParameterValue(TEXT("ArenaCenter"),FLinearColor(C.X,C.Y,C.Z,1));
            Floor->SetMaterial(0,SteelFloor);
        }
    }
    for (double Side : {-1.0,1.0})
    {
        const FVector A = C + FVector(-690,Side*1115,69);
        const FVector B = C + FVector(690,Side*1115,69);
        Box(EColor::BumperRubber,C+FVector(0,Side*(BumperWallY+BumperRailHalfDepth),52),
            {1382,2*BumperRailHalfDepth,33});
        Tube(EColor::Teal, A, B, 29);
        Tube(EColor::Steel, A + FVector(0,0,24), B + FVector(0,0,24), 7);
        Fence(A - FVector(0,0,46), B - FVector(0,0,46));
        Fence(C + FVector(Side*690,-1115,23), C + FVector(Side*690,-342,23));
        Fence(C + FVector(Side*690,342,23), C + FVector(Side*690,1115,23));
        for (int32 Tile = -9; Tile <= 9; ++Tile)
        {
            Box(EColor::Gold, C + FVector(Side*662,Tile*110,37), {15,59,3});
        }
        const double X = Side*(BumperWallX+BumperRailHalfDepth);
        if (Side < 0)
        {
            const double Length = 1115-BumperGateHalfWidth;
            const double Offset = BumperGateHalfWidth+Length*.5;
            for (double Span : {-1.0,1.0})
            {
                Box(EColor::BumperRubber,C+FVector(X,Span*Offset,52),{2*BumperRailHalfDepth,Length,33});
            }
            Box(EColor::Steel,C+FVector(X,0,39),{26,2*BumperGateHalfWidth,8});
        }
        else
        {
            Box(EColor::BumperRubber,C+FVector(X,0,52),{2*BumperRailHalfDepth,2230,33});
            Tube(EColor::Steel,C+FVector(X,-1115,79),C+FVector(X,1115,79),6);
        }
        for (int32 Index = 0; Index < 9; ++Index)
        {
            const double Y = -984 + Index*246;
            Tube(EColor::Steel, C + FVector(Side*690,Y,-8), C + FVector(Side*690,Y,93), 13);
        }
    }
    BumperBoardGate = NewObject<USceneComponent>(this);
    BumperBoardGate->SetupAttachment(ParkRoot);
    BumperBoardGate->RegisterComponent();
    const auto GatePiece = [&](FVector Location,FVector Size,FColor Color,float Roughness,double Roll=0)
    {
        if (auto* Part = PlaceSceneryProp(BumperBoardGate,TEXT("/Engine/BasicShapes/Cube"),Location,0,1))
        {
            Part->SetRelativeScale3D(Size/100);
            Part->SetRelativeRotation(FRotator(0,0,Roll));
            Part->SetCastShadow(false);
            if (Surface)
            {
                auto* Finish = UMaterialInstanceDynamic::Create(Surface,Part);
                Finish->SetVectorParameterValue(TEXT("Tint"),FLinearColor(Color));
                Finish->SetScalarParameterValue(TEXT("Roughness"),Roughness);
                Part->SetMaterial(0,Finish);
            }
        }
    };
    GatePiece({0,0,0},{2*BumperRailHalfDepth,2*BumperGateHalfWidth,33},FColor(48,50,49),.86f);
    GatePiece({-2,0,21},{12,2*BumperGateHalfWidth,7},FColor(100,109,109),.58f);
    GatePiece({3,0,39},{12,2*BumperGateHalfWidth,25},FColor(67,72,69),.68f);
    for (int32 Mark = -4; Mark <= 4; ++Mark)
    {
        GatePiece({9.1,Mark*45.0,39},{.2,13,24},FColor(180,132,59),.81f,29);
    }
    for (double Side : {-1.,1.})
    {
        GatePiece({-3,Side*(BumperGateHalfWidth-8),11},{19,8,24},FColor(180,132,59),.62f);
    }
    PositionBumperBoardGate();

    for (int32 Cross = -4; Cross <= 4; ++Cross)
    {
        const double Y = Cross*246;
        Tube(EColor::Steel,C+FVector(-730,Y,GridHeight+1),C+FVector(730,Y,GridHeight+1),5);
    }
    for (int32 BeamIndex = -4; BeamIndex <= 4; ++BeamIndex)
    {
        const double X = BeamIndex*161;
        Tube(EColor::Steel, C+FVector(X,-1144,GridHeight),C+FVector(X,1144,GridHeight), 5);
    }
    for (double X : {-460.0,460.0})
    {
        for (double Y : {-802.0,0.0,802.0})
        {
            Box(EColor::Steel,C+FVector(X,Y,463),{226,28,16});
            Box(EColor::IvoryLight,C+FVector(X,Y,453),{218,19,7});
            FixtureLight(C+FVector(X,Y,433),465,570);
        }
    }
    const TCHAR* CarMesh = TEXT("/Game/RealScenery/BumperCar/BumperCar/StaticMeshes/BumperCar");
    const FLinearColor Paints[] = {{.48,.052,.035}, {.041,.24,.51}, {.051,.36,.21},
        {.66,.31,.033}, {.32,.09,.39}, {.23,.43,.47}};
    for (int32 Index = 0; Index < 6; ++Index)
    {
        const double Side = Index < 3 ? -1 : 1;
        const FVector Car = C + FVector(-455 + (Index%3)*450, Side*1000,FloorHeight);
        if (auto* Parked = PlaceSceneryProp(ParkRoot,CarMesh,Car,Side*90,1.0f))
        {
            DressBumperCar(Parked,Paints[Index]);
            BumperParked.Add(Parked);
        }
    }
    for (int32 Index = 0; Index < 4; ++Index)
    {
        if (auto* Car = PlaceSceneryProp(ParkRoot, CarMesh, C, 0, .98f))
        {
            DressBumperCar(Car,Paints[Index]);
            BumperRivals.Add(Car);
            BumperRivalOffsets.Add(FVector::ZeroVector);
            BumperRivalVelocities.Add(FVector::ZeroVector);
        }
    }
    PositionBumperRivals();
    constexpr TCHAR CockpitMesh[] = TEXT("/Game/RealScenery/BumperCar/BumperCockpitBody.BumperCockpitBody");
    BumperCar = PlaceSceneryProp(ParkRoot,CockpitMesh,C+FVector(-370,0,FloorHeight),0,1.0f);
    DressBumperCar(BumperCar,Paints[3]);
    if (BumperCar)
    {
        BumperSteeringWheel = PlaceSceneryProp(BumperCar,
            TEXT("/Game/RealScenery/BumperCar/BumperSteeringWheel.BumperSteeringWheel"),{15.5,0,59.3},0,1.0f);
    }
    if (BumperSteeringWheel && Surface)
    {
        const auto SetWheelFinish = [this](FName Slot,FLinearColor Color,float Roughness)
        {
            const int32 Index = BumperSteeringWheel->GetMaterialIndex(Slot);
            if (Index != INDEX_NONE)
            {
                auto* Paint = UMaterialInstanceDynamic::Create(Surface,BumperSteeringWheel);
                Paint->SetVectorParameterValue(TEXT("Tint"),Color);
                Paint->SetScalarParameterValue(TEXT("Roughness"),Roughness);
                BumperSteeringWheel->SetMaterial(Index,Paint);
            }
        };
        SetWheelFinish(TEXT("WheelRubber"),FLinearColor(.026f,.026f,.025f),.77f);
        SetWheelFinish(TEXT("WheelMetal"),FLinearColor(.33f,.38f,.39f),.38f);
        SetWheelFinish(TEXT("WheelHub"),FLinearColor(.046f,.064f,.070f),.53f);
        PositionBumperSteeringWheel();
    }
    Box(EColor::Concrete, C + FVector(-924,0,10), {460,480,24});
    Box(EColor::Asphalt, C + FVector(-1225,0,11), {165,540,23});
    Fence(C + FVector(-1110,-211,26), C + FVector(-697,-211,26), 90);
    Fence(C + FVector(-1110,211,26), C + FVector(-697,211,26), 90);
    RideEntranceLabels[4] = Sign(C + FVector(-1094,-474,229), TEXT("碰碰车"));
    Views[4] = {C + FVector(-1210, -316, 178), C + FVector(140,75,188)};
}

void AOutdoorParkMode::DressBumperCar(UStaticMeshComponent* Car, FLinearColor Paint)
{
    if (!Car)
    {
        return;
    }
    auto* Finish = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/ParkBumperCarPaint.ParkBumperCarPaint"));
    if (Finish)
    {
        auto* Painted = UMaterialInstanceDynamic::Create(Finish,Car);
        Painted->SetVectorParameterValue(TEXT("Paint"),Paint);
        Car->SetMaterial(0,Painted);
    }

    const TCHAR* Cylinder = TEXT("/Engine/BasicShapes/Cylinder");
    constexpr double Foot = 49;
    constexpr double Shoe = OutdoorParkLayout::BumperContactGridZ-OutdoorParkLayout::BumperDrivingFloorZ;
    const auto CollectorPart = [&](const TCHAR* Mesh,FVector Position,FVector Size,UMaterialInterface* Finish)
    {
        if (auto* Part = PlaceSceneryProp(Car,Mesh,Position,0,1))
        {
            Part->SetRelativeScale3D(Size/100);
            Part->SetMaterial(0,Finish);
        }
    };
    CollectorPart(Cylinder,{-78,30,Foot+8},{13,13,19},Surface);
    CollectorPart(Cylinder,{-78,30,(Foot+Shoe-5)*.5},{4.5,4.5,Shoe-Foot-5},SteelSurface);
    CollectorPart(Cylinder,{-78,30,Shoe-6},{13,13,7},SteelSurface);
    CollectorPart(TEXT("/Engine/BasicShapes/Cube"),{-78,30,Shoe-2},{23,11,4},SteelSurface);
}

void AOutdoorParkMode::StartBumperDrive()
{
    bBumperDriving = true;
    PositionBumperBoardGate();
    LastBumperCueTime = BumperTime-1;
    bBumperWalkupDriven = WalkupRide == 4;
    BumperVelocity = FVector::ZeroVector;
    AimDirection = FVector::ForwardVector;
    if (ReturnLabel && RideHint)
    {
        ReturnLabel->SetText(FText::FromString(TEXT("结束驾驶")));
        SetRideHintAvailable(true);
        RideHint->SetText(FText::FromString(TEXT("低头减速")));
    }
    UpdateBumperCar(0);
}

void AOutdoorParkMode::BuildCarousel(FVector C)
{
    Disk(EColor::Cream, C + FVector(0,0,37), 865, 70);
    Disk(EColor::Gold, C + FVector(0,0,127), 209, 44);
    Disk(EColor::Wood, C + FVector(0,0,379), 180, 505);
    Disk(EColor::Coral, C + FVector(0,0,620), 190, 36);
    Disk(EColor::Cream, C + FVector(0,0,619), 777, 54);
    Disk(EColor::Wood, C + FVector(0,0,893), 145, 496);
    Hoop(EColor::Gold, C + FVector(0,0,611), FVector::ForwardVector, FVector::RightVector, 774, 9);
    Hoop(EColor::Gold, C + FVector(0,0,643), FVector::ForwardVector, FVector::RightVector, 774, 9);
    // A sewn canopy sags between the ribs and ends in a scalloped valance.
    auto* Canopy = NewObject<UProceduralMeshComponent>(this);
    Canopy->SetupAttachment(ParkRoot);
    Canopy->SetRelativeLocation(C + FVector(0,0,554));
    Canopy->SetRelativeScale3D(FVector(.93,.93,1));
    Canopy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    const double Radius[] = {22, 140, 360, 590, 790, 795};
    const double Height[] = {976, 885, 786, 718, 682, 650};
    const FColor CanvasColors[] = {FColor(172,45,38), FColor(251,214,150)};
    auto* Linen = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ParkLinen.ParkLinen"));
    for (int32 Stripe = 0; Stripe < 2; ++Stripe)
    {
        TArray<FVector> Points, Normals;
        TArray<FVector2D> UV;
        TArray<int32> Faces;
        for (int32 Panel = Stripe; Panel < 24; Panel += 2)
        {
            const int32 Base = Points.Num();
            for (int32 Row = 0; Row < UE_ARRAY_COUNT(Radius); ++Row)
            {
                for (int32 Col = 0; Col <= 8; ++Col)
                {
                    const double U = Col / 8.0;
                    const double A = (Panel + U) * UE_DOUBLE_TWO_PI / 24;
                    const double Sag = FMath::Sin(U * UE_DOUBLE_PI);
                    const FVector Out = XY(A, 1);
                    Points.Add(Out * Radius[Row] + FVector(0, 0, Height[Row] - Sag * (Row == 5 ? 21 : Row == 0 ? 0 : 7)));
                    Normals.Add((Out * (Row >= 4 ? 1.0 : 0.5) + FVector(0, 0, Row == 5 ? 0.0 : 1.0)).GetSafeNormal());
                    UV.Emplace(U, Radius[Row] / 140);
                    if (Row && Col)
                    {
                        const int32 I = Base + Row * 9 + Col;
                        Faces.Append({I-10,I,I-9,I-10,I-1,I});
                    }
                }
            }
        }
        const int32 TopVertices = Points.Num();
        const int32 TopIndices = Faces.Num();
        for (int32 Vertex = 0; Vertex < TopVertices; ++Vertex)
        {
            const FVector Point = Points[Vertex] - FVector(0,0,3);
            const FVector Normal = -Normals[Vertex];
            const FVector2D TexCoord = UV[Vertex];
            Points.Add(Point);
            Normals.Add(Normal);
            UV.Add(TexCoord);
        }
        for (int32 Face = 0; Face < TopIndices; Face += 3)
        {
            const int32 A = Faces[Face] + TopVertices;
            const int32 B = Faces[Face+1] + TopVertices;
            const int32 Last = Faces[Face+2] + TopVertices;
            Faces.Append({A,Last,B});
        }
        Canopy->CreateMeshSection_LinearColor(Stripe, Points, Faces, Normals, UV, {}, {}, false);
        auto* Canvas = UMaterialInstanceDynamic::Create(Linen ? Linen : Surface.Get(), Canopy);
        Canvas->SetVectorParameterValue(TEXT("Tint"), FLinearColor(CanvasColors[Stripe]));
        Canvas->SetScalarParameterValue(TEXT("Roughness"), 0.88f);
        Canopy->SetMaterial(Stripe, Canvas);
    }
    Canopy->RegisterComponent();
    Form(EForm::Sphere, EColor::Gold, C + FVector(0,0,1557), {104, 104, 104});
    Hoop(EColor::Cream, C + FVector(0,0,638), FVector::ForwardVector, FVector::RightVector, 779, 32);
    CarouselDrive = NewObject<USceneComponent>(this);
    CarouselDrive->SetupAttachment(ParkRoot);
    CarouselDrive->SetRelativeLocation(C);
    CarouselDrive->RegisterComponent();
    bRecordingCarousel = true;
    Disk(EColor::Wood, C + FVector(0,0,91), 750, 41);
    Disk(EColor::Wood, C + FVector(0,0,650), 746, 22);
    for (double FloorHeight : {112.0,661.5})
    {
        Hoop(EColor::Gold,C+FVector(0,0,FloorHeight),FVector::ForwardVector,FVector::RightVector,708,3.1,64);
        Hoop(EColor::Steel,C+FVector(0,0,FloorHeight),FVector::ForwardVector,FVector::RightVector,720,2.1,64);
    }
    bRecordingCarousel = false;

    auto* PoleFinish = SteelSurface ? UMaterialInstanceDynamic::Create(SteelSurface,CarouselDrive) : nullptr;
    if (PoleFinish)
    {
        PoleFinish->SetVectorParameterValue(TEXT("Tint"),FLinearColor(FColor(190,151,73)));
        PoleFinish->SetScalarParameterValue(TEXT("Roughness"),.36f);
    }
    const auto Mount = [&](double Angle, double Radius, double Base, float Scale)
    {
        const FVector Foot = C + XY(Angle, Radius);
        const FRotator Orientation(0,FMath::RadiansToDegrees(Angle),0);
        auto* Horse = NewObject<USceneComponent>(this);
        Horse->SetupAttachment(CarouselDrive);
        Horse->SetRelativeLocationAndRotation(Foot-C + FVector(0,0,Base),Orientation);
        Horse->RegisterComponent();
        CarouselHorses.Add(Horse);
        CarouselRestHeights.Add(Base);
        PlaceSceneryProp(Horse,TEXT("/Game/RealScenery/CarouselHorse/CarouselMount"),FVector::ZeroVector,0,Scale);
        const FVector LocalPole = FVector(2,-25,0)*Scale;
        const FVector Pole = Foot + Orientation.RotateVector(LocalPole);
        const bool bUpper = Base >= 200;
        const double Floor = bUpper ? 661. : 111.5;
        const double Ceiling = bUpper ? 1275. : 600.;
        bRecordingCarousel = true;
        Disk(EColor::Steel,Pole+FVector(0,0,Floor+2),13,5);
        Disk(EColor::Gold,Pole+FVector(0,0,Floor+7),10,7);
        Tube(EColor::Steel,Pole+FVector(0,0,Floor+9),Pole+FVector(0,0,Base+43),8);
        Disk(EColor::Gold,Pole+FVector(0,0,Base+42),5.5,6);
        for (double BoltSide : {-1.,1.})
        {
            Disk(EColor::Gold,Pole+Orientation.RotateVector(FVector(0,BoltSide*10,Floor+5)),2.1,3);
        }
        Tube(EColor::Steel,Pole+FVector(0,0,Ceiling-73),Pole+FVector(0,0,Ceiling),7.6);
        Disk(EColor::Gold,Pole+FVector(0,0,Ceiling+2),10,7);
        Disk(EColor::Gold,Pole+FVector(0,0,Ceiling-71),5.5,5);
        bRecordingCarousel = false;

        // The rod and grip follow the horse; the sleeves remain fixed to the rotating deck.
        constexpr double RodFoot = 7;
        const double RodTop = Ceiling-35-Base;
        if (auto* Rod = PlaceSceneryProp(Horse,TEXT("/Engine/BasicShapes/Cylinder"),
            LocalPole+FVector(0,0,(RodFoot+RodTop)*.5),0,1))
        {
            Rod->SetRelativeScale3D(FVector(.047,.047,(RodTop-RodFoot)/100));
            if (PoleFinish)
            {
                Rod->SetMaterial(0,PoleFinish);
            }
        }
        if (auto* Grip = PlaceSceneryProp(Horse,TEXT("/Engine/BasicShapes/Cylinder"),
            LocalPole + FVector(0,0,162*Scale),0,1))
        {
            Grip->SetRelativeScale3D(FVector(.063,.063,.22*Scale));
            Grip->SetMaterial(0,SteelSurface);
        }
        for (double Edge : {151.,173.})
        {
            if (auto* Cap = PlaceSceneryProp(Horse,TEXT("/Engine/BasicShapes/Cylinder"),
                LocalPole+FVector(0,0,Edge*Scale),0,1))
            {
                Cap->SetRelativeScale3D(FVector(.066,.066,.023));
                if (PoleFinish)
                {
                    Cap->SetMaterial(0,PoleFinish);
                }
            }
        }
    };
    for (int32 Index = 0; Index < 12; ++Index)
    {
        const double A = Index * UE_DOUBLE_TWO_PI / 12;
        Mount(A,Index%2 ? 480 : 610,132,1);
        const EColor Tack = Index % 2 ? EColor::Teal : EColor::Coral;
        const FVector Fascia = C + XY(A, 796) + FVector(0, 0, 653);
        const FRotator Face(0, FMath::RadiansToDegrees(A), 0);
        RoundedBox(EColor::Gold,Fascia,{13,247,46},Face);
        RoundedBox(Tack,Fascia+Face.Vector()*8,{9,229,35},Face);
        Form(EForm::Sphere,EColor::Gold,Fascia+Face.Vector()*15,{12,68,29},Face);
        Form(EForm::Sphere,EColor::Cream,Fascia+Face.Vector()*21,{7,48,19},Face);
        Beam(EColor::Gold,C+XY(A,768)+FVector(0,0,588),C+XY(A,188)+FVector(0,0,588),8);
        const FVector Lamp = C + XY(A, 756) + FVector(0,0,616);
        Disk(EColor::Gold, Lamp + FVector(0,0,8), 20, 14);
        Form(EForm::Sphere, EColor::IvoryLight, Lamp, {24,24,26});
        if (Index%3 == 0)
        {
            auto* Downlight = NewObject<USpotLightComponent>(this);
            Downlight->SetupAttachment(ParkRoot);
            Downlight->SetRelativeLocationAndRotation(C+XY(A,756)+FVector(0,0,600),FRotator(-90,0,0));
            Downlight->SetMobility(EComponentMobility::Movable);
            Downlight->SetIntensityUnits(ELightUnits::Lumens);
            Downlight->SetIntensity(295);
            Downlight->SetAttenuationRadius(550);
            Downlight->SetInnerConeAngle(31);
            Downlight->SetOuterConeAngle(57);
            Downlight->SetLightColor(FLinearColor(FColor(255,229,195)));
            Downlight->SetCastShadows(false);
            Downlight->RegisterComponent();
        }
        const FVector Inlay = C + XY(A,183);
        Box(EColor::Gold, Inlay + FVector(0,0,385), {12,83,309}, Face);
        Box(Index%2 ? EColor::Teal : EColor::Coral,
            Inlay + Face.Vector()*7 + FVector(0,0,385), {9,71,291}, Face);
        Form(EForm::Sphere, EColor::Gold,
            Inlay + Face.Vector()*11 + FVector(0,0,484), {13,36,36}, Face);
        for (double Offset : {-92.0,-61.0,61.0,92.0})
        {
            const FVector Bulb = Fascia+Face.RotateVector(FVector(16,Offset,0));
            RoundedBox(EColor::Gold,Bulb,{7,17,18},Face);
            Form(EForm::Sphere,EColor::IvoryLight,Bulb+Face.Vector()*4,{8,10,11});
        }
    }
    // The upper rail carries its own painted panels and lights underneath the crown.
    Hoop(EColor::Gold,C+FVector(0,0,1213),FVector::ForwardVector,FVector::RightVector,741,12);
    for (int32 Bay = 0; Bay < 24; ++Bay)
    {
        const double A = Bay*UE_DOUBLE_TWO_PI/24;
        const FVector Along = XY(A,1);
        const FRotator Face = Along.Rotation();
        const FVector Crest = C + Along*735 + FVector(0,0,1201);
        RoundedBox(EColor::Gold,Crest,{15,188,66},Face);
        RoundedBox(Bay%2 ? EColor::Coral : EColor::Teal,Crest+Along*9,{13,174,54},Face);
        Form(EForm::Sphere,EColor::Gold,Crest+Along*18,{13,72,39},Face);
        Form(EForm::Sphere,EColor::Cream,Crest+Along*23,{8,47,23},Face);
        Form(EForm::Sphere,EColor::IvoryLight,Crest + Face.RotateVector(FVector(15,-75,-3)),{9,12,12});
        Form(EForm::Sphere,EColor::IvoryLight,Crest + Face.RotateVector(FVector(15,75,-3)),{9,12,12});
        if (Bay%2 == 0)
        {
            Beam(EColor::Cream,C+Along*728+FVector(0,0,1240),C+Along*49+FVector(0,0,1512),10);
            const FVector A1 = C+Along*765+FVector(0,0,671);
            const FVector B1 = C+XY(A+UE_DOUBLE_TWO_PI/12,765)+FVector(0,0,671);
            if (Bay != 2)
            {
                Fence(A1,B1,89);
            }
        }
        if (Bay%3 == 0)
        {
            Form(EForm::Sphere,EColor::IvoryLight,C+Along*684+FVector(0,0,1155),{23,23,26});
        }
    }
    for (int32 Index = 0; Index < 10; ++Index)
    {
        const double A = Index*UE_DOUBLE_TWO_PI/10;
        Mount(A,Index%2 ? 418 : 536,681,.84f);
    }
    for (int32 Section = -4; Section <= 4; ++Section)
    {
        if (Section == 0)
        {
            continue;
        }
        const double A = Section * 0.197 + UE_DOUBLE_PI;
        const FVector From = C + XY(A,925) + FVector(0,0,22);
        const FVector To = C + XY(A+0.172,925) + FVector(0,0,22);
        Fence(From, To, 92);
    }
    const FVector Door = C + FVector(-956,-78,31);
    Box(EColor::Wood, Door+FVector(77,0,15), {134,178,15});
    Box(EColor::Wood, Door+FVector(29,0,-5), {88,178,12});
    for (double Side : {-1.0,1.0})
    {
        const FVector Pillar = Door + FVector(0,Side*105,0);
        Disk(EColor::Paving, Pillar+FVector(0,0,12), 26, 28);
        Disk(EColor::Wood, Pillar+FVector(0,0,121), 19, 211);
        Disk(EColor::Gold, Pillar+FVector(0,0,226), 23, 12);
        Form(EForm::Sphere,EColor::IvoryLight,Pillar+FVector(0,0,244),{24,24,33});
    }
    Sign(Door + FVector(-12,0,228), TEXT("旋转木马"));
    BuildCarouselForecourt(C);
    Views[5] = {C + FVector(-1580,-295,181), C + FVector(10,0,530)};
}

void AOutdoorParkMode::BuildSwingRide(FVector C)
{
    using namespace OutdoorParkLayout;
    ChairsCenter = C;
    Disk(EColor::Concrete, C + FVector(0,0,35), 1380, 69);
    Disk(EColor::Paving, C + FVector(0,0,74), 1109, 19);
    BuildFountain(C, true);
    Disk(EColor::Cream, C + FVector(0,0,90), 288, 38);
    Disk(EColor::Sand, C + FVector(0,0,112), 270, 11);
    Disk(EColor::Steel, C + FVector(0,0,126), 189, 42);
    Disk(EColor::Teal, C + FVector(0,0,623), 127, 961);
    for (double Height : {174.0, 410.0, 788.0, 1060.0})
    {
        Disk(EColor::Gold, C + FVector(0,0,Height), 132, 12);
    }
    for (int32 Strip = 0; Strip < 8; ++Strip)
    {
        const double A = Strip * UE_DOUBLE_TWO_PI / 8;
        const FVector Face = C + XY(A,129);
        const FRotator Along(0, FMath::RadiansToDegrees(A), 0);
        RoundedBox(EColor::Coral, Face + FVector(0,0,604), {12,44,828}, Along);
        RoundedBox(EColor::Gold, Face + FVector(0,0,610), {19,13,791}, Along);
    }
    ChairRotor = NewObject<USceneComponent>(this);
    ChairRotor->SetupAttachment(ParkRoot);
    ChairRotor->SetRelativeLocation(C);
    ChairRotor->RegisterComponent();
    bRecordingChairCanopy = true;
    const FVector CanopyBase = C-FVector(0,0,FlightChairRise);
    Disk(EColor::Steel,CanopyBase+FVector(0,0,1014),151,174);
    Disk(EColor::Gold,CanopyBase+FVector(0,0,951),155,21);
    Disk(EColor::Teal,CanopyBase+FVector(0,0,1064),157,22);
    BuildFlightChairCanopy();
    if (auto* Deck = PlaceSceneryProp(ChairRotor,TEXT("/Engine/BasicShapes/Cylinder"),
        CanopyBase-ChairsCenter+FVector(0,0,1132),0,1))
    {
        Deck->SetRelativeScale3D(FVector(14.24,14.24,.64));
        if (Surface)
        {
            auto* Paint = UMaterialInstanceDynamic::Create(Surface,Deck);
            Paint->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.33f,.37f,.35f));
            Paint->SetScalarParameterValue(TEXT("Roughness"),.68f);
            Deck->SetMaterial(0,Paint);
        }
    }
    Disk(EColor::Teal, CanopyBase+FVector(0,0,1096),214,19);
    Hoop(EColor::Steel, CanopyBase+FVector(0,0,1083),FVector::ForwardVector,FVector::RightVector,209,13,48);
    Hoop(EColor::Teal, CanopyBase+FVector(0,0,1089),FVector::ForwardVector,FVector::RightVector,471,12,64);
    Hoop(EColor::Steel, CanopyBase+FVector(0,0,1089),FVector::ForwardVector,FVector::RightVector,674,25,72);
    Hoop(EColor::Teal, CanopyBase + FVector(0,0,1117), FVector::ForwardVector, FVector::RightVector, 685, 32);
    Hoop(EColor::Gold, CanopyBase + FVector(0,0,1179), FVector::ForwardVector, FVector::RightVector, 723, 15);
    Hoop(EColor::Gold, CanopyBase + FVector(0,0,1107), FVector::ForwardVector, FVector::RightVector, 721, 12);
    Disk(EColor::Gold, CanopyBase + FVector(0,0,1354), 85, 27);
    Disk(EColor::Teal, CanopyBase + FVector(0,0,1374), 67, 17);
    for (int32 Index = 0; Index < 16; ++Index)
    {
        const double A = (Index + .5) * UE_DOUBLE_TWO_PI / 16;
        const FVector Edge = CanopyBase + XY(A,709) + FVector(0,0,1143);
        const FRotator Facing = XY(A, 1).Rotation();
        const EColor Band[] = {EColor::Teal, EColor::Coral, EColor::Gold, EColor::Blue};
        RoundedBox(Band[Index % UE_ARRAY_COUNT(Band)], Edge, {24,266,63}, Facing);
        for (double Across : {-82.0,0.0,82.0})
        {
            const FVector Lamp = Edge + Facing.RotateVector(FVector(18,Across,0));
            Form(EForm::Sphere, EColor::IvoryLight, Lamp, {16,19,19});
        }
    }
    // Each spoke ends at a fixed clevis. The seat linkage pivots about the transverse pin.
    for (int32 Index = 0; Index < 16; ++Index)
    {
        const double Angle = Index*UE_DOUBLE_TWO_PI/16;
        const FVector Along = XY(Angle,1);
        const FVector Across(-Along.Y,Along.X,0);
        const FRotator Facing = Along.Rotation();
        const FVector Hanger = CanopyBase+Along*688+FVector(0,0,1090);
        const FVector Web = CanopyBase+Along*425+FVector(0,0,1091);
        RoundedBox(EColor::Teal,Web,{505,32,21},Facing);
        RoundedBox(EColor::Steel,Web-FVector(0,0,12),{505,48,7},Facing);
        RoundedBox(EColor::Steel,Hanger+FVector(0,0,15),{134,94,12},Facing);
        for (double Side : {-1.0,1.0})
        {
            RoundedBox(EColor::Teal,Hanger+Across*(Side*42)+FVector(0,0,4),{72,10,33},Facing);
        }
        Tube(EColor::Gold,Hanger-Across*52,Hanger+Across*52,16);
        for (double RadialOffset : {-45.0,45.0})
        {
            for (double TangentialOffset : {-34.0,34.0})
            {
                const FVector Bolt = Hanger+Along*RadialOffset+Across*TangentialOffset+FVector(0,0,8);
                Form(EForm::Cylinder,EColor::Steel,Bolt,{10,10,7},Facing);
            }
        }
    }
    bRecordingChairCanopy = false;
    for (int32 Index = 0; Index < 16; ++Index)
    {
        const double A = Index * UE_DOUBLE_TWO_PI / 16;
        const FVector Top = CanopyBase + XY(A,688) + FVector(0,0,1090);
        const FVector Seat = Top + FVector(0,0,-785);
        const FRotator Along(0,FMath::RadiansToDegrees(A),0);
        const FVector Across = Along.RotateVector(FVector(0,32,0));
        const FVector AcrossDirection = Across.GetSafeNormal();
        const FVector Forward = Along.Vector();
        RecordingChair = FlightChairs.Add({Top, {}});
        RoundedBox(EColor::Steel,Top-FVector(0,0,9),{38,62,24},Along);
        Tube(EColor::Gold,Top-Across*.88-FVector(0,0,13),Top+Across*.88-FVector(0,0,13),9);
        for (double Side : {-1.0,1.0})
        {
            const FVector Edge = Seat + Across*Side;
            const FVector Anchor = Top + Across*(Side*.66);
            const FVector Joint = Anchor - FVector(0,0,19);
            Hoop(EColor::Steel, Joint, AcrossDirection, FVector::UpVector, 7.3, 3.1, 9);
            const FVector Suspension = Joint-FVector(0,0,7);
            const FVector FrontMount = Edge+Forward*23+FVector(0,0,8);
            const FVector RearMount = Edge-Forward*26+FVector(0,0,34);
            for (const FVector& Mount : {FrontMount,RearMount})
            {
                const FVector Axis = Suspension-Mount;
                Form(EForm::FlightChain,EColor::Steel,(Suspension+Mount)*.5,{84,84,Axis.Size()},
                    FRotationMatrix::MakeFromZ(Axis).Rotator());
                Tube(EColor::Gold,Mount-AcrossDirection*7,Mount+AcrossDirection*7,8);
            }
            Tube(EColor::Steel,FrontMount,Edge+Forward*26+FVector(0,0,30),5.6);
            Tube(EColor::Steel, Edge - Forward*28, Edge - Forward*31 + FVector(0,0,56), 5.6);
            Tube(EColor::Steel, Edge - Forward*27 + FVector(0,0,30), Edge + Forward*26 + FVector(0,0,30), 5.1);
            RoundedBox(EColor::Teal, Edge + Forward*5 + FVector(0,0,31), {33,9,10}, Along);
        }
        const FVector Hinge = Seat-Forward*6+FVector(0,0,32);
        for (double Side : {-1.0,1.0})
        {
            const FVector Joint = Hinge+Across*Side;
            Tube(EColor::Steel,Joint-AcrossDirection*6,Joint+AcrossDirection*6,11);
        }
        const int32 FirstBar = FlightChairs[RecordingChair].Parts.Num();
        const FVector Handle = Seat+Forward*31+FVector(0,0,32);
        for (double Side : {-1.0,1.0})
        {
            Tube(EColor::Steel,Hinge+Across*Side,Handle+Across*Side,6);
        }
        Tube(EColor::Steel,Handle-Across,Handle+Across,6.0);
        Tube(EColor::Gold,Handle-Across*.57,Handle+Across*.57,9);
        FlightChairRestraints.Add({FirstBar,FlightChairs[RecordingChair].Parts.Num(),Hinge,AcrossDirection});
        RoundedBox(EColor::SeatVinyl,Seat+Forward*2+FVector(0,0,14),{44,46,6},Along);
        const EColor SeatColors[] = {EColor::Coral, EColor::Teal, EColor::Gold, EColor::Blue};
        Form(EForm::ChairShell, SeatColors[Index % UE_ARRAY_COUNT(SeatColors)], Seat, FVector(100), Along);
    }
    RecordingChair = INDEX_NONE;
    const FVector Queue = FlightChairShelter;
    Pavilion(Queue, {449,368}, 265, EColor::Teal);
    for (double X : {-101.,101.})
    {
        const FVector Bench = Queue+FVector(X,-104,24);
        RoundedBox(EColor::Wood,Bench+FVector(0,0,43),{146,41,8});
        RoundedBox(EColor::Wood,Bench+FVector(0,-17,75),{146,8,34});
        for (double Side : {-1.,1.})
        {
            Box(EColor::Steel,Bench+FVector(Side*56,0,21),{7,34,42});
            Tube(EColor::Steel,Bench+FVector(Side*56,-17,38),Bench+FVector(Side*56,-17,87),6);
        }
    }
    Sign(Queue + FVector(-208,0,205), TEXT("飞椅"));
    Box(EColor::Concrete, C + FVector(-1480,0,17), {205,382,32});
    Box(EColor::Concrete, C + FVector(-1406,0,34), {60,340,19});
    Box(EColor::Concrete, C + FVector(-1375,0,52), {59,340,19});
    Box(EColor::Concrete, C + FVector(-1342,0,70), {59,340,19});
    Box(EColor::Steel, C + FVector(-1190,0,82), {342,331,13});
    for (double Side : {-1.0,1.0})
    {
        Fence(C + FVector(-1340,Side*158,89), C + FVector(-1038,Side*158,89), 100);
        Fence(C + FVector(-1300,Side*263,38), C + FVector(-1110,Side*905,38), 101);
        Tube(EColor::Gold, C + FVector(-1340,Side*158,189), C + FVector(-1038,Side*158,189), 5.5);
        for (int32 Mark = 0; Mark < 7; ++Mark)
        {
            Box(EColor::Gold, C + FVector(-1345,Side*(12 + Mark*22),89), {21,10,1.4}, FRotator(0,27,0));
        }
    }
    BuildFlightChairStation(C);
    ChairTime = 0;
    UpdateFlightChairs(float(FlightChairDuration)+.01f);
    Views[6] = {C + FVector(-2210,-345,181), C + FVector(0,0,664)};
}

void AOutdoorParkMode::BuildFlightChairCanopy()
{
    auto* Canopy = NewObject<UProceduralMeshComponent>(this);
    Canopy->SetupAttachment(ChairRotor);
    Canopy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    constexpr int32 Panels = 16;
    constexpr int32 RadialSteps = 7;
    constexpr int32 WidthSteps = 8;
    constexpr double Radius = 726;
    const auto Point = [&](double Panel, double Along, double Across)
    {
        const double Angle = (Panel + Across) * UE_DOUBLE_TWO_PI / Panels;
        const double T = Radius * Along;
        const double Scallop = 18 * FMath::Square(FMath::Sin(UE_PI*Across)) * FMath::Pow(Along,1.6);
        return XY(Angle, T) + FVector(0,0,1166-OutdoorParkLayout::FlightChairRise
            +174*(1-FMath::Pow(Along,1.68))+Scallop);
    };
    const FLinearColor Tints[] = {{.47f,.079f,.043f}, {.82f,.55f,.22f}, {.062f,.30f,.28f}, {.83f,.70f,.49f}};
    for (int32 Finish = 0; Finish < UE_ARRAY_COUNT(Tints); ++Finish)
    {
        TArray<FVector> Vertices, Normals;
        TArray<FVector2D> UVs;
        TArray<int32> Indices;
        for (int32 Panel = Finish; Panel < Panels; Panel += UE_ARRAY_COUNT(Tints))
        {
            for (int32 Row = 0; Row <= RadialSteps; ++Row)
            {
                const double T = FMath::Lerp(.04, 1.0, double(Row) / RadialSteps);
                for (int32 Column = 0; Column <= WidthSteps; ++Column)
                {
                    const double V = double(Column) / WidthSteps;
                    const FVector P = Point(Panel, T, V);
                    const FVector Normal = FVector::CrossProduct(Point(Panel,T+.003,V)-P, Point(Panel,T,V+.003)-P);
                    Vertices.Add(P);
                    Normals.Add(Normal.GetSafeNormal());
                    UVs.Emplace(T, V);
                    if (Row > 0 && Column > 0)
                    {
                        const int32 D = Vertices.Num() - 1;
                        const int32 B = D - WidthSteps - 1;
                        Indices.Append({B-1, B, D, B-1, D, D-1});
                    }
                }
            }
        }
        Canopy->CreateMeshSection_LinearColor(Finish, Vertices, Indices, Normals, UVs, {}, {}, false);
        if (Surface)
        {
            auto* Paint = UMaterialInstanceDynamic::Create(Surface, Canopy);
            Paint->SetVectorParameterValue(TEXT("Tint"), Tints[Finish]);
            Paint->SetScalarParameterValue(TEXT("Roughness"), .51f);
            Canopy->SetMaterial(Finish, Paint);
        }
    }
    Canopy->RegisterComponent();
    for (int32 Panel = 0; Panel < Panels; ++Panel)
    {
        FVector Last = ChairsCenter + Point(Panel,.11,0);
        for (int32 Step = 1; Step <= 7; ++Step)
        {
            const FVector Here = ChairsCenter + Point(Panel,FMath::Lerp(.11,1.0,Step/7.0),0);
            Tube(EColor::Gold, Last, Here, 7.2);
            Last = Here;
        }
    }
}

void AOutdoorParkMode::StartFlightChairs()
{
    ChairBoardingView = ViewCamera->GetActorTransform();
    bFlightChairSeated = true;
    ChairTime = 0;
    PlayParkCue(TEXT("ParkCarousel"),ChairsCenter+FVector(0,0,340),.44f,1.23f);
    if (ReturnLabel && RideHint)
    {
        ReturnLabel->SetText(FText::FromString(TEXT("返回站台")));
        SetRideHintAvailable(false);
    }
    UpdateFlightChairs(0);
}

void AOutdoorParkMode::UpdateFlightChairs(float DeltaSeconds)
{
    using namespace OutdoorParkLayout;
    if (ChairTime < 0)
    {
        return;
    }
    ChairTime = FMath::Min(ChairTime+DeltaSeconds,FlightChairDuration);
    const double Phase = FMath::Clamp((ChairTime-FlightChairLoadingSeconds)/FlightChairTurnSeconds,0.0,1.0);
    const double OpenAmount = 1-FMath::SmoothStep(0.0,FlightChairLoadingSeconds,ChairTime)
        + FMath::SmoothStep(FlightChairDuration-FlightChairUnloadSeconds,FlightChairDuration,ChairTime);
    PositionFlightChairGates(OpenAmount);
    const double Turn = UE_DOUBLE_TWO_PI * 2 * FMath::SmoothStep(0.0, 1.0, Phase);
    const double Speed = 4*Phase*(1-Phase);
    const double Tilt = FMath::DegreesToRadians(29.0)*FMath::Square(Speed);
    const FVector Rise(0,0,FlightChairRise*FMath::Square(FMath::Sin(UE_DOUBLE_PI*Phase)));
    const FQuat Rotation(FVector::UpVector, Turn);
    ChairRotor->SetRelativeLocationAndRotation(ChairsCenter+Rise,Rotation);
    TSet<UInstancedStaticMeshComponent*> Changed;
    for (int32 Index = 0; Index < FlightChairs.Num(); ++Index)
    {
        const FHangingAssembly& Chair = FlightChairs[Index];
        const FRideRestraint& Bar = FlightChairRestraints[Index];
        const FQuat Raise(Bar.Axis,FMath::DegreesToRadians(-74*OpenAmount));
        const FVector Radial = (Chair.Hanger - ChairsCenter).GetSafeNormal2D();
        const FQuat Swing(FVector::CrossProduct(FVector::UpVector, Radial), -Tilt);
        for (int32 Piece = 0; Piece < Chair.Parts.Num(); ++Piece)
        {
            const FRidePart& Part = Chair.Parts[Piece];
            FVector Location = Part.Rest.GetLocation();
            FQuat Orientation = Part.Rest.GetRotation();
            if (Piece >= Bar.FirstPart && Piece < Bar.EndPart)
            {
                Location = Bar.Hinge+Raise.RotateVector(Location-Bar.Hinge);
                Orientation = Raise*Orientation;
            }
            const FVector SwingPosition = Chair.Hanger+Swing.RotateVector(Location-Chair.Hanger);
            const FTransform Pose(Rotation*Swing*Orientation,
                ChairsCenter+Rise+Rotation.RotateVector(SwingPosition-ChairsCenter),Part.Rest.GetScale3D());
            Part.Mesh->UpdateInstanceTransform(Part.Instance, Pose, false, false, true);
            Changed.Add(Part.Mesh);
        }
    }
    for (auto* Mesh : Changed)
    {
        Mesh->MarkRenderStateDirty();
    }
    if (bFlightChairSeated && ChairTime < FlightChairDuration)
    {
        const FVector Hanger = FlightChairs[FlightChairBoardingSeat].Hanger;
        const FVector Radial = (Hanger - ChairsCenter).GetSafeNormal2D();
        const FQuat Swing(FVector::CrossProduct(FVector::UpVector, Radial), -Tilt);
        const FVector SeatEye = Hanger + Swing.RotateVector(Radial * 7 + FVector(0,0,-709));
        FVector Eye = ChairsCenter+Rise+Rotation.RotateVector(SeatEye-ChairsCenter);
        Eye.Z -= bWasXR ? ControlEyeHeight : 0;
        const double Heading = Rotation.RotateVector(Radial).Rotation().Yaw + 11;
        ViewCamera->SetActorLocationAndRotation(Eye, FRotator(0, Heading, 0));
        PositionRideControls();
    }
    if (ChairTime >= FlightChairDuration)
    {
        ChairTime = -1;
        if (bFlightChairSeated)
        {
            bFlightChairSeated = false;
            ViewCamera->SetActorTransform(ChairBoardingView);
            PositionRideControls();
            if (ReturnLabel)
            {
                ReturnLabel->SetText(FText::FromString(TEXT("回广场")));
            }
        }
        if (SelectedView == 6 && RideHint)
        {
            SetRideHintAvailable(true);
            RideHint->SetText(FText::FromString(TEXT("再转一次")));
        }
    }
}

void AOutdoorParkMode::BuildSwingForecourt(FVector Origin, double HalfWidth)
{
    // Visitors enter from negative X. Keep the queue, exit and booth
    // outside the moving assembly so each can be read from the approach.
    Box(EColor::Concrete, Origin + FVector(-245,0,7), {512, 2*HalfWidth, 21});
    const double QueueY = -HalfWidth + 160;
    for (int32 Lane = 0; Lane < 4; ++Lane)
    {
        const double X = -475 + 116 * Lane;
        Fence(Origin + FVector(X,QueueY-139,16), Origin + FVector(X,QueueY+183,16), 96);
        if (Lane < 3)
        {
            const double EndY = Lane % 2 ? QueueY + 183 : QueueY - 139;
            Fence(Origin + FVector(X,EndY,16), Origin + FVector(X+116,EndY,16), 96);
        }
    }
    const FVector Booth = Origin + FVector(-75, HalfWidth-186, 0);
    RoundedBox(EColor::Concrete, Booth + FVector(0,0,124), {202,219,238});
    Box(EColor::Teal, Booth + FVector(0,0,248), {235,259,25});
    RoundedBox(EColor::Steel, Booth + FVector(-103,0,169), {9,166,83});
    Box(EColor::Water, Booth + FVector(-108,0,172), {8,145,72});
    RoundedBox(EColor::Wood, Booth + FVector(-119,0,126), {36,191,8});
    for (int32 Plank = -5; Plank <= 5; ++Plank)
    {
        Box(EColor::Wood, Booth + FVector(-103,Plank*19,67), {6,18.5,106});
    }
    for (double Side : {-1.0,1.0})
    {
        Box(EColor::Wood, Booth + FVector(-104,Side*103,131), {12,12,222});
        Box(EColor::Steel, Booth + FVector(-109,Side*81,172), {10,5,88});
    }
    Box(EColor::Wood, Booth + FVector(-104,0,226), {8,214,21});
    for (double Offset : {-76.0,0.0,76.0})
    {
        Box(EColor::Teal, Booth + FVector(-114,Offset,172), {9,6,80});
    }
    Box(EColor::Gold, Origin + FVector(-87,0,19), {19,298,4});
}

void AOutdoorParkMode::BuildPirateShip(FVector C)
{
    constexpr double Axle = 1360;
    for (double X : {-270.0, 270.0})
    {
        for (double Side : {-1.0, 1.0})
        {
            const FVector Foot(X, 735 * Side, 105);
            Box(EColor::Concrete, C + Foot - FVector(0,0,53), {190,210,106});
            Box(EColor::Steel, C + Foot, {106,120,16});
            const FVector Lower = C + Foot;
            const FVector Upper = C + FVector(X,0,Axle);
            Tube(EColor::Teal, Lower, Upper, 60);
            const FVector Axis = (Upper - Lower).GetSafeNormal();
            for (double T : {0.06, 0.47, 0.81})
            {
                const FVector Joint = FMath::Lerp(Lower, Upper, T);
                Tube(EColor::Steel, Joint - Axis * 4, Joint + Axis * 4, 70);
            }
            for (double DX : {-43.0, 43.0})
            {
                for (double DY : {-48.0, 48.0})
                {
                    Disk(EColor::Steel, Lower + FVector(DX,DY,12), 6, 8);
                }
            }
        }
        Tube(EColor::Teal, C + FVector(X,-430,622), C + FVector(X,430,622), 30);
        for (double Side : {-1.0, 1.0})
        {
            Tube(EColor::Steel, C + FVector(X,Side*422,622), C + FVector(X,0,882), 13);
        }
        Tube(EColor::Steel, C + FVector(X-50,0,Axle), C + FVector(X+50,0,Axle), 136);
    }
    Tube(EColor::Steel, C + FVector(-332,0,Axle), C + FVector(332,0,Axle), 89);
    Form(EForm::Cylinder, EColor::Gold, C + FVector(-65,0,Axle), {179,179,165}, FRotator(90,0,0));
    for (double Side : {-1.0, 1.0})
    {
        const double DeckX = Side * 374;
        for (int32 Board = -23; Board <= 23; ++Board)
        {
            Box(EColor::Wood, C + FVector(DeckX,Board*24,182), {248,23.4,10});
        }
        for (double Edge : {-1.0, 1.0})
        {
            Box(EColor::Steel, C + FVector(DeckX+Edge*110,0,167), {13,1130,20});
            for (double Y : {-492.0,-246.0,0.0,246.0,492.0})
            {
                const FVector Leg = C + FVector(DeckX+Edge*110,Y,0);
                Box(EColor::Concrete, Leg + FVector(0,0,31), {64,62,62});
                Box(EColor::Wood, Leg + FVector(0,0,111), {24,24,100});
            }
        }
        for (int32 Step = 0; Step < 7; ++Step)
        {
            const FVector Tread = C + FVector(Side * (517 + Step * 29), 0, 168 - Step * 21);
            Box(EColor::Wood, Tread, {32,230,13});
            RoundedBox(EColor::Steel,Tread+FVector(Side*12,0,6),{8,230,3});
            for (double Y : {-86.,-43.,0.,43.,86.})
            {
                Disk(EColor::Steel,Tread+FVector(Side*9,Y,7.8),1.6,1);
            }
        }
        for (double Y : {-109.,109.})
        {
            const FVector Top = C+FVector(Side*501,Y,268);
            const FVector Bottom = C+FVector(Side*688,Y,115);
            Tube(EColor::Teal,Top,Bottom,6);
            Tube(EColor::Gold,Top,Top+(Bottom-Top).GetSafeNormal()*19,6.3);
            for (double Along : {0.,.49,1.})
            {
                const FVector Rail = FMath::Lerp(Top,Bottom,Along);
                Tube(EColor::Teal,Rail-FVector(0,0,86),Rail,5.6);
                RoundedBox(EColor::Steel,Rail-FVector(0,0,85),{13,12,4});
            }
        }
        for (double Y : {-86.0,86.0})
        {
            Beam(EColor::Wood, C + FVector(Side*505,Y,154), C + FVector(Side*700,Y,6), 14);
        }
        Fence(C + FVector(Side*498,-890,20), C + FVector(Side*498,-180,20));
        Fence(C + FVector(Side*498,180,20), C + FVector(Side*498,Side < 0 ? 694 : 890,20));
    }
    for (double Y : {-905.0,905.0})
    {
        Fence(C + FVector(-522,Y,20), C + FVector(522,Y,20));
    }
    SwingRides[0].Pivot = C + FVector(0,0,Axle);
    SwingRides[0].SeatEye = C + FVector(-56, -174, 338);
    RecordingSwing = 0;
    for (double Side : {-1.0, 1.0})
    {
        for (double X : {-137.0, 137.0})
        {
            const FVector Lug = C + FVector(X,Side*435,268);
            Tube(EColor::Steel, C + FVector(X,0,Axle-16), Lug, 17);
            Tube(EColor::Gold, Lug-FVector(13,0,0), Lug+FVector(13,0,0), 38);
        }
    }
    PirateHull = NewObject<USceneComponent>(this);
    PirateHull->SetupAttachment(ParkRoot);
    PirateHull->RegisterComponent();
    RecordingSwing = INDEX_NONE;

    struct FDeckFinish
    {
        const TCHAR* Slot;
        UMaterialInterface* Parent;
        FLinearColor Tint;
        float Roughness;
    };
    auto* WeatheredMetal = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/PirateWeatheredCopper"));
    const FDeckFinish Finishes[] = {
        {TEXT("CopperWeathered"),WeatheredMetal ? WeatheredMetal : SteelSurface.Get(),{.51f,.30f,.16f},.66f},
        {TEXT("SeatPiping"),Surface.Get(),{.28f,.14f,.07f},.83f},
        {TEXT("HullWood"),OakSurface.Get(),{.54f,.33f,.19f},.86f},
        {TEXT("HullWoodAged"),OakSurface.Get(),{.41f,.28f,.19f},.97f},
        {TEXT("DeckWood"),OakSurface.Get(),{.76f,.63f,.45f},.94f},
        {TEXT("Paint"),Surface.Get(),{.018f,.098f,.097f},.53f},
        {TEXT("Metal"),SteelSurface.Get(),{.17f,.20f,.21f},.48f},
        {TEXT("Brass"),SteelSurface.Get(),{.51f,.32f,.11f},.52f},
        {TEXT("Pad"),Surface.Get(),{.128f,.059f,.034f},.72f},
        {TEXT("Grip"),Surface.Get(),{.023f,.028f,.030f},.80f},
    };
    TMap<FName,UMaterialInstanceDynamic*> DeckFinishes;
    for (const FDeckFinish& Finish : Finishes)
    {
        UMaterialInterface* Parent = Finish.Parent ? Finish.Parent : Surface.Get();
        if (Parent)
        {
            auto* Paint = UMaterialInstanceDynamic::Create(Parent,this);
            Paint->SetVectorParameterValue(TEXT("Tint"),Finish.Tint);
            Paint->SetScalarParameterValue(TEXT("Roughness"),Finish.Roughness);
            DeckFinishes.Add(FName(Finish.Slot),Paint);
        }
    }
    const auto FinishPart = [&](UStaticMeshComponent* Part)
    {
        if (Part)
        {
            const TArray<FName> Slots = Part->GetMaterialSlotNames();
            for (int32 Index = 0; Index < Slots.Num(); ++Index)
            {
                if (UMaterialInstanceDynamic* const* Paint = DeckFinishes.Find(Slots[Index]))
                {
                    Part->SetMaterial(Index,*Paint);
                }
            }
        }
    };
    FinishPart(PlaceSceneryProp(PirateHull,TEXT("/Game/RealScenery/PirateShip/PirateGondola"),C,0,1));
    for (double Side : {-1.0,1.0})
    {
        for (double Row : {71.0,175.0,279.0})
        {
            const FVector Hinge = C + FVector(0,Side*Row,252);
            auto* Bar = PlaceSceneryProp(PirateHull,TEXT("/Game/RealScenery/PirateShip/PirateLapBar"),
                Hinge,Side < 0 ? 180 : 0,1);
            if (Bar)
            {
                const double Width = Row == 279.0 ? .90 : 1;
                Bar->SetRelativeScale3D(FVector(Width,1,1));
                FinishPart(Bar);
                PirateLapBars.Add(Bar);
            }
        }
    }
    BuildPirateStationTrim(C,Axle);
    SetPirateLapBars(76);
    BuildSwingForecourt(C+FVector(-590,0,0),710);
    // The exit follows the outside of the queue and opens onto its own path.
    Box(EColor::Paving, C + FVector(-745, 807, 8), {638,218,17});
    Box(EColor::Paving, C + FVector(-425, 680, 8), {185,242,17});
    Fence(C + FVector(-1020,695,16), C + FVector(-492,695,16), 94);
    Fence(C + FVector(-1020,919,16), C + FVector(-492,919,16), 94);
    const FVector ExitPost = C+FVector(-1240,690,0);
    Tube(EColor::Steel,ExitPost+FVector(0,0,18),ExitPost+FVector(0,0,142),12);
    Sign(ExitPost+FVector(0,0,142),TEXT("出口"),FRotator(0,12,0),.78);
    const FVector BoardPost = C+FVector(-805,-470,0);
    Tube(EColor::Steel,BoardPost+FVector(0,0,18),BoardPost+FVector(0,0,165),12);
    RideEntranceLabels[7] = Sign(BoardPost+FVector(0,0,165),TEXT("登上海盗船"),FRotator(0,168,0),.78);
    Pavilion(C + FVector(-632,-770,0), {520,370}, 258, EColor::Teal);
    Sign(C + FVector(-753,-735,222), TEXT("海盗船"));
    const FVector Approach = C + FVector(-1515,-285,0);
    const FRotator ApproachHeading(0,12,0);
    const auto ApproachPoint = [&](double X, double Y, double Z)
    {
        return Approach + ApproachHeading.RotateVector(FVector(X,Y,Z));
    };
    Box(EColor::Paving, ApproachPoint(0,0,4), {850,440,16}, ApproachHeading);
    for (double Side : {-1.0,1.0})
    {
        Box(EColor::Concrete, ApproachPoint(0,Side*217,11), {850,11,4}, ApproachHeading);
    }
    for (const FVector2D& Drain : {FVector2D(-238,-187),FVector2D(262,189)})
    {
        Box(EColor::Steel, ApproachPoint(Drain.X,Drain.Y,12.2), {63,26,1.6}, ApproachHeading);
        for (int32 Slot = -5; Slot <= 5; ++Slot)
        {
            Box(EColor::DarkLeaf, ApproachPoint(Drain.X+Slot*4.8,Drain.Y,13.2),
                {2.0,17,1.1}, ApproachHeading);
        }
    }

    // The existing beds follow the approach. Keep the raised borders outside the clear width.
    GardenBed(ApproachPoint(65,-378,0), {278,102}, FRotator(0,16,0), 7605, false);
    GardenBed(ApproachPoint(126,385,0), {289,117}, FRotator(0,7,0), 7617, false);
    Tree(ApproachPoint(276,-393,40),.50,false);
    Tree(ApproachPoint(331,396,40),.70,false);
    const auto& Walkup = OutdoorParkLayout::PirateWalkup;
    Views[7] = {Walkup[UE_ARRAY_COUNT(Walkup)-1]+FVector(0,0,181), C+FVector(0,-150,340)};
}

void AOutdoorParkMode::SetPirateLapBars(double OpenDegrees)
{
    const bool bBoarding = OpenDegrees >= 75;
    if (PirateBoardingSign && bBoarding != (PirateLapBarAngle >= 75))
    {
        PirateBoardingSign->SetText(FText::FromString(bBoarding ? TEXT("可以登船") : TEXT("暂停登船")));
        PirateBoardingSign->SetTextRenderColor(bBoarding ? FColor(211,246,218) : FColor(255,206,131));
    }
    PirateLapBarAngle = OpenDegrees;
    const double Close = 1.0-OpenDegrees/76.0;
    const double Stow = FMath::SmoothStep(.42,1.0,Close);
    const double DeckGateOpening = 1.0-FMath::SmoothStep(0.0,.66,Close);
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(PirateGangways); ++Index)
    {
        if (auto* Gangway = PirateGangways[Index].Get())
        {
            Gangway->SetRelativeLocation(PirateGangwayDeployed[Index]+FVector((Index == 0 ? -44 : 44)*Stow,0,0));
        }
        if (auto* Gate = PirateDeckGates[Index].Get())
        {
            Gate->SetRelativeRotation(FRotator(0,(Index == 0 ? 90 : -90)*DeckGateOpening,0));
        }
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(PirateBoardingGates); ++Index)
    {
        if (auto* Gate = PirateBoardingGates[Index].Get())
        {
            const double Side = Index == 0 ? -1 : 1;
            Gate->SetRelativeRotation(FRotator(0,Side*90*OpenDegrees/76,0));
        }
    }
    for (UStaticMeshComponent* Bar : PirateLapBars)
    {
        // The imported bar projects along local -Y with its pivot at the bearings.
        const double Yaw = Bar->GetRelativeLocation().Y < SwingRides[0].Pivot.Y ? UE_DOUBLE_PI : 0;
        const FQuat FaceInward(FVector::UpVector,Yaw);
        const FQuat Lift(FVector::ForwardVector,FMath::DegreesToRadians(-OpenDegrees));
        Bar->SetRelativeRotation(FaceInward * Lift);
    }
}

void AOutdoorParkMode::BuildGiantPendulum(FVector C)
{
    const FVector Pivot = C + FVector(0,0,2580);
    // The rotor is wide enough that the support legs must sit outside its swept width.
    constexpr double FrameHalfSpan = 564.0;
    constexpr double PlatformHalfWidth = 504.0;
    for (double X : {-FrameHalfSpan, FrameHalfSpan})
    {
        for (double Side : {-1.0, 1.0})
        {
            const FVector Foot = C + FVector(X,Side * 1030,85);
            Box(EColor::Concrete, Foot - FVector(0,0,40), {245,261,80});
            Box(EColor::Steel, Foot, {141,151,17});
            for (double DX : {-57.0,57.0})
            {
                for (double DY : {-61.0,61.0})
                {
                    Disk(EColor::Gold,Foot+FVector(DX,DY,13),9,10);
                }
            }
            const FVector Bearing = Pivot + FVector(X,0,0);
            Tube(EColor::Teal, Foot, Bearing, 90);
            const FVector Axis = (Bearing-Foot).GetSafeNormal();
            for (double T : {0.08,0.39,0.73,0.95})
            {
                const FVector Ring = FMath::Lerp(Foot,Bearing,T);
                Tube(EColor::Steel, Ring-Axis*6, Ring+Axis*6, 109);
            }
        }
        Beam(EColor::Teal, C + FVector(X,-661,970), C + FVector(X,661,970), 54);
    }
    Tube(EColor::Steel, Pivot+FVector(-615,0,0), Pivot+FVector(615,0,0), 106);
    for (double Side : {-1.0,1.0})
    {
        const FVector Motor = Pivot+FVector(Side*519,0,0);
        Tube(EColor::Coral,Motor-FVector(126,0,0),Motor+FVector(126,0,0),170);
        Tube(EColor::Steel,Motor-FVector(135,0,0),Motor-FVector(116,0,0),179);
        Tube(EColor::Steel,Motor+FVector(116,0,0),Motor+FVector(135,0,0),179);
        for (int32 Rib = -3; Rib <= 3; ++Rib)
        {
            const FVector Collar = Motor + FVector(Rib*25,0,0);
            Tube(EColor::Gold,Collar-FVector(4,0,0),Collar+FVector(4,0,0),176);
        }
    }
    BuildPendulumServiceAccess(C);
    const FRotator Swing = FRotator::ZeroRotator;
    const FVector ArmEnd = C + FVector(0,0,OutdoorParkLayout::GiantPendulumGondolaRest);
    SwingRides[1].Pivot = Pivot;
    SwingRides[1].SeatEye = ArmEnd + FVector(-392,0,106);
    RecordingSwing = 1;
    Tube(EColor::Gold,Pivot,ArmEnd,88);
    for (double Position : {.08,.23,.71,.91})
    {
        const FVector Joint = FMath::Lerp(Pivot,ArmEnd,Position);
        Tube(EColor::Steel,Joint-FVector(0,0,12),Joint+FVector(0,0,12),101);
    }
    // The drive enclosure follows the swing arm. The lower flange belongs to the rotating seat disk.
    Disk(EColor::Teal,ArmEnd+FVector(0,0,76),106,101);
    Disk(EColor::Steel,ArmEnd+FVector(0,0,121),118,19);
    Disk(EColor::Steel,ArmEnd+FVector(0,0,47),135,25);
    Disk(EColor::Gold,ArmEnd+FVector(0,0,54),139,6);
    for (int32 Bolt = 0; Bolt < 12; ++Bolt)
    {
        const double Angle = Bolt*UE_DOUBLE_TWO_PI/12;
        Disk(EColor::Steel,ArmEnd+XY(Angle,122)+FVector(0,0,59),5.4,9);
    }
    for (double Side : {-1.0,1.0})
    {
        const FRotator Facing(0, Side < 0 ? 180 : 0, 0);
        RoundedBox(EColor::Steel,ArmEnd+FVector(Side*101,0,90),{12,89,52},Facing);
        for (int32 Slot = -2; Slot <= 2; ++Slot)
        {
            RoundedBox(EColor::Teal,ArmEnd+FVector(Side*108,0,90+Slot*7),{3,66,2.6},Facing);
        }
    }
    SwingRides[1].GondolaCenter = ArmEnd;
    SwingRides[1].FirstGondolaPart = SwingRides[1].Parts.Num();
    Disk(EColor::Coral,ArmEnd-FVector(0,0,17),410,59);
    Disk(EColor::Teal,ArmEnd-FVector(0,0,37),413,17);
    Disk(EColor::Steel, ArmEnd - FVector(0,0,52), 347, 24);
    Disk(EColor::Gold, ArmEnd + FVector(0,0,14), 404, 10);
    Disk(EColor::Teal, ArmEnd + FVector(0,0,27), 254, 30);
    Disk(EColor::Steel, ArmEnd + FVector(0,0,47), 138, 18);
    for (int32 Spoke = 0; Spoke < 12; ++Spoke)
    {
        const double A = Spoke * UE_DOUBLE_TWO_PI / 12;
        const FVector Underside = ArmEnd-FVector(0,0,60);
        Beam(EColor::Coral,Underside+XY(A,154),Underside+XY(A,401),21);
        Disk(EColor::Gold,Underside+XY(A,386)-FVector(0,0,11),5,4);
        const FVector Seam = ArmEnd+XY(A,411)-FVector(0,0,16);
        RoundedBox(EColor::Steel,Seam,{7,7,41},XY(A,1).Rotation());
    }
    for (int32 Index = 0; Index < 24; ++Index)
    {
        const double A = Index * UE_DOUBLE_TWO_PI / 24;
        const FVector Offset = XY(A,356);
        const FQuat Facing = Swing.Quaternion() * FRotator(0, FMath::RadiansToDegrees(A), 0).Quaternion();
        const FVector Seat = ArmEnd + Swing.RotateVector(Offset);
        const FVector Ahead = Facing.GetForwardVector();
        const FVector Across = Facing.GetRightVector();
        const FRotator Rotation = Facing.Rotator();
        RoundedBox(EColor::Steel,Seat-FVector(0,0,29),{103,69,24},Rotation);
        RoundedBox(EColor::Coral,Seat+Ahead*3-FVector(0,0,11),{76,58,22},Rotation);
        RoundedBox(EColor::Coral,Seat-Ahead*37+FVector(0,0,22),{25,64,94},Rotation);
        RoundedBox(EColor::SeatVinyl,Seat-Ahead*23+FVector(0,0,46),{16,49,49},Rotation);
        RoundedBox(EColor::SeatVinyl,Seat+Ahead*5+FVector(0,0,1),{69,50,13},Rotation);
        for (double Side : {-1.0,1.0})
        {
            const FVector Bolster = Seat-Ahead*17+Across*(Side*23)+FVector(0,0,33);
            RoundedBox(EColor::SeatVinyl,Bolster,{22,11,42},Rotation);
        }
        RoundedBox(EColor::Blue,Seat-Ahead*18+FVector(0,0,62),{21,43,23},Rotation);
        const FVector Hinge = Seat-Ahead*28+FVector(0,0,63);
        for (double Side : {-1.0,1.0})
        {
            const FVector Bearing = Hinge+Across*Side*28;
            RoundedBox(EColor::Steel,Seat-Ahead*30+Across*Side*31+FVector(0,0,43),{38,9,50},Rotation);
            Tube(EColor::Steel,Bearing-Across*5,Bearing+Across*5,17);
            Tube(EColor::Gold,Bearing+Across*Side*5,Bearing+Across*Side*7,9.5);
            const FVector Bracket = Seat-Ahead*24+Across*Side*27-FVector(0,0,37);
            Tube(EColor::Steel,Bracket,Bracket-Ahead*63-FVector(0,0,16),8.5);
        }
        const int32 FirstRestraintPart = SwingRides[1].Parts.Num();
        for (double Side : {-1.0,1.0})
        {
            const FVector Shoulder = Hinge+Across*Side*25;
            const FVector Bend = Seat+Ahead*30+Across*Side*25+FVector(0,0,45);
            const FVector End = Seat+Ahead*44+Across*Side*24+FVector(0,0,19);
            Tube(EColor::Gold,Shoulder,Bend,8);
            Tube(EColor::SeatVinyl,FMath::Lerp(Shoulder,Bend,.26),Bend,16);
            Tube(EColor::Steel,FMath::Lerp(Bend,End,.28),FMath::Lerp(Bend,End,.82),10);
            Tube(EColor::Gold,Bend,End,7);
        }
        Tube(EColor::Steel,Seat+Ahead*44-Across*22+FVector(0,0,19),
            Seat+Ahead*44+Across*22+FVector(0,0,19),11);
        Tube(EColor::SeatVinyl,Seat+Ahead*44-Across*13+FVector(0,0,19),
            Seat+Ahead*44+Across*13+FVector(0,0,19),15);
        const FVector Latch = Seat+Ahead*45+FVector(0,0,10);
        RoundedBox(EColor::Steel,Latch,{15,18,10},Rotation);
        RoundedBox(EColor::Coral,Latch+Ahead*8,{2.8,11,4.7},Rotation);
        for (double Side : {-1.,1.})
        {
            Disk(EColor::Steel,Latch+Across*Side*6+FVector(0,0,5.1),1.55,1);
        }
        PendulumRestraints.Add({FirstRestraintPart,SwingRides[1].Parts.Num(),Hinge,Across});
        const FVector Rim = ArmEnd+XY(A,414)-FVector(0,0,20);
        RoundedBox(EColor::Steel,Rim,{17,41,28},Rotation);
        Box(EColor::IvoryLight,Rim+Ahead*9,{4,22,12},Rotation);
    }
    RecordingSwing = INDEX_NONE;
    Box(EColor::Concrete, C + FVector(0,0,49), {PlatformHalfWidth*2,1325,101});
    for (double Side : {-1.0,1.0})
    {
        const FVector Edge = C + FVector(Side*PlatformHalfWidth,0,102);
        for (int32 Panel = -5; Panel <= 5; ++Panel)
        {
            Box(Panel%2 == 0 ? EColor::Steel : EColor::Teal, Edge+FVector(0,Panel*116,-8), {12,112,35});
        }
    }
    for (int32 Panel = -9; Panel <= 9; ++Panel)
    {
        const double Z = OutdoorParkLayout::GiantPendulumDeckTop;
        const double Y = Panel*68;
        RoundedBox(EColor::Steel,C+FVector(0,Y,Z-4),{PlatformHalfWidth*2-4,66.3,8});
        for (double Side : {-1.0,1.0})
        {
            Box(EColor::Gold,C+FVector(Side*479,Y,Z+1),{7,48,2});
            Disk(EColor::Concrete,C+FVector(Side*497,Y-22,Z+1.5),2.2,3);
        }
    }
    for (double Y : {-1580.0,1580.0})
    {
        Fence(C + FVector(-897,Y,16), C + FVector(897,Y,16));
    }
    Fence(C+FVector(897,-1580,16),C+FVector(897,1580,16));
    Fence(C+FVector(-897,-1580,16),C+FVector(-897,-150,16));
    Fence(C+FVector(-897,150,16),C+FVector(-897,1580,16));
    BuildPendulumStation(C);
    ApplySwingPose(1,0);
    Pavilion(C + FVector(-936,-1210,0), {490,455}, 275, EColor::Teal);
    Box(EColor::Concrete,C+FVector(-847,0,22),{85,298,20});
    for (int32 Stripe = -5; Stripe <= 5; ++Stripe)
    {
        Box(EColor::Gold,C+FVector(-848,Stripe*23,34),{45,11,4},FRotator(0,32,0));
    }
    BuildSwingForecourt(C + FVector(-903,0,0), 855);
    Sign(C + FVector(-1120,-1210,211), TEXT("大摆锤"));
    for (double X : {-1613.0,-1367.0})
    {
        Fence(C+FVector(X,292,22),C+FVector(X,930,22),95);
    }
    Sign(C+FVector(-2084,1190,200),TEXT("大摆锤"),FRotator(0,150,0),1.06);
    const FVector Gate = C+FVector(-918,-206,0);
    Box(EColor::Steel,Gate+FVector(0,0,101),{17,17,158});
    RideEntranceLabels[8] = Sign(Gate+FVector(0,0,190),TEXT("登上座椅"),FRotator(0,164,0),.80);
    Views[8] = {C+FVector(-1290,32,181),C+FVector(-20,32,474)};
}

void AOutdoorParkMode::BuildDropTower(FVector C)
{
    constexpr double DeckTop = 105;
    constexpr double Crown = 5620;
    Disk(EColor::Concrete,C+FVector(0,0,48),780,90);
    Disk(EColor::Steel,C+FVector(0,0,101),442,8);
    for (double X : {-1.0,1.0})
    {
        for (double Y : {-1.0,1.0})
        {
            const FVector Base = C + FVector(123*X, 123*Y, DeckTop);
            Box(EColor::Steel, Base, {70, 70, 9});
            for (double BoltX : {-24.0, 24.0})
            {
                for (double BoltY : {-24.0, 24.0})
                {
                    Disk(EColor::Gold, Base + FVector(BoltX, BoltY, 7), 4, 7);
                }
            }
            const FVector Column = C+FVector(123*X,123*Y,(Crown+103)*.5);
            Box(EColor::Coral,Column,{47,47,Crown-103});
            Box(EColor::Gold,Column+FVector(-30,0,0),{12,24,Crown-127});
            for (double Z : {378.0,2290.0,4230.0})
            {
                Box(EColor::Steel,C+FVector(123*X,123*Y,Z),{66,66,18});
            }
        }
    }
    for (int32 Step = 0; Step < 28; ++Step)
    {
        const double Z = 174 + Step*191;
        for (double Y : {-1.0,1.0})
        {
            Beam(EColor::Teal, C + FVector(-124,Y*125,Z), C + FVector(124,Y*125,Z + 176), 15);
            Beam(EColor::Teal, C + FVector(124,Y*125,Z), C + FVector(-124,Y*125,Z + 176), 15);
        }
        for (double X : {-1.0,1.0})
        {
            const double Side = Step%2 == 0 ? 1 : -1;
            Beam(EColor::Teal,C+FVector(X*125,-Side*124,Z),C+FVector(X*125,Side*124,Z+176),13);
        }
        if (Step%2 == 0)
        {
            for (double Side : {-1.0,1.0})
            {
                Beam(EColor::Steel,C+FVector(-126,Side*126,Z),C+FVector(126,Side*126,Z),11);
                Beam(EColor::Steel,C+FVector(Side*126,-126,Z),C+FVector(Side*126,126,Z),11);
            }
        }
    }
    BuildTowerDriveHead(C,Crown);
    for (double X : {-114.0,114.0})
    {
        Tube(EColor::Steel,C+FVector(X,0,175),C+FVector(X,0,Crown-36),13);
        for (int32 Bay = 0; Bay < 14; ++Bay)
        {
            const double Z = 310+Bay*381;
            Box(EColor::Steel,C+FVector(X,0,Z),{42,24,15});
        }
    }
    // Reddish brake fins occupy only the low end of the guide track.
    for (double Side : {-1.0,1.0})
    {
        for (int32 Brake = 0; Brake < 12; ++Brake)
        {
            RoundedBox(EColor::Coral,C+FVector(0,Side*147,272+Brake*112),{34,29,85});
        }
    }
    bRecordingTower = true;
    const FVector Gondola = C + FVector(0,0,135);
    Disk(EColor::Coral, Gondola, 380, 73);
    Disk(EColor::Gold,Gondola+FVector(0,0,53),352,26);
    Disk(EColor::Steel,Gondola-FVector(0,0,38),311,28);
    for (double Side : {-1.0,1.0})
    {
        RoundedBox(EColor::Steel,Gondola+FVector(Side*153,0,103),{65,100,135});
        for (double Height : {48.0,152.0})
        {
            const FVector Axle = Gondola+FVector(Side*131,0,Height);
            Tube(EColor::Gold,Axle-FVector(38,0,0),Axle+FVector(38,0,0),10);
            Tube(EColor::Steel,Axle-FVector(11,0,0),Axle+FVector(11,0,0),23);
        }
    }
    for (int32 Index = 0; Index < 12; ++Index)
    {
        const double A = UE_DOUBLE_TWO_PI * Index / 12;
        const FVector Seat = Gondola + XY(A, 295) + FVector(0,0,76);
        const FRotator Facing(0, FMath::RadiansToDegrees(A), 0);
        RoundedBox(EColor::Steel, Seat, {103,96,41}, Facing);
        RoundedBox(EColor::Coral,Seat+Facing.Vector()*8+FVector(0,0,18),{72,77,19},Facing);
        RoundedBox(EColor::Teal, Seat - Facing.Vector() * 37 + FVector(0,0,51), {25,81,100}, Facing);
        RoundedBox(EColor::SeatVinyl,Seat-Facing.Vector()*25+FVector(0,0,73),{24,54,51},Facing);
        RoundedBox(EColor::SeatVinyl,Seat-Facing.Vector()*16+FVector(0,0,97),{16,45,24},Facing);
        const FVector Across = Facing.RotateVector(FVector::RightVector);
        const FVector Hinge = Seat-Facing.Vector()*29+FVector(0,0,96);
        Tube(EColor::Steel,Hinge-Across*36,Hinge+Across*36,14);
        for (double Side : {-1.0,1.0})
        {
            Tube(EColor::Gold,Hinge+Across*Side*32,Hinge+Across*Side*37,16);
        }
        const FVector Outer = Gondola+XY(A,380)+FVector(0,0,8);
        RoundedBox(EColor::Steel,Outer,{22,72,38},Facing);
        Box(EColor::IvoryLight,Outer+Facing.Vector()*13,{4,43,15},Facing);
        const int32 FirstPart = TowerSeats.Num();
        const FVector Grip = Seat+Facing.Vector()*50+FVector(0,0,33);
        Tube(EColor::SeatVinyl,Grip-Across*29,Grip+Across*29,8);
        for (double Side : {-1.0, 1.0})
        {
            const FVector Joint = Hinge+Across*Side*30;
            const FVector Shoulder = Joint+Facing.Vector()*32-FVector(0,0,12);
            const FVector Hand = Grip+Across*Side*29;
            Tube(EColor::Gold,Joint,Shoulder,9);
            Tube(EColor::Gold,Shoulder,Hand,9);
            const FVector PadTop = FMath::Lerp(Shoulder,Hand,.06);
            const FVector PadBottom = FMath::Lerp(Shoulder,Hand,.69);
            Tube(EColor::SeatVinyl,PadTop,PadBottom,16.5);
            Form(EForm::Sphere,EColor::SeatVinyl,PadTop,FVector(16.5));
            Form(EForm::Sphere,EColor::SeatVinyl,PadBottom,FVector(16.5));
            Tube(EColor::Gold,Hand-Across*Side*3,Hand+Across*Side*4,10);
            Tube(EColor::Steel,Hand,Hand+Across*Side*10+FVector(0,0,5),9);
        }
        TowerRestraints.Add({FirstPart,TowerSeats.Num(),Hinge,Across});
    }
    bRecordingTower = false;
    Fence(C + FVector(-800,-750,23), C + FVector(-800,-173,23));
    Fence(C + FVector(-800,173,23), C + FVector(-800,750,23));
    Box(EColor::Paving, C + FVector(-1100,0,11), {602,331,22});
    const FVector Gate = C+FVector(-854,221,0);
    RoundedBox(EColor::Concrete,Gate+FVector(0,0,25),{46,43,31});
    Tube(EColor::Steel,Gate+FVector(0,0,40),Gate+FVector(0,0,267),11);
    RideEntranceLabels[9] = Sign(Gate+FVector(0,0,268),TEXT("登上座椅"),FRotator(0,180,0),1.1);
    BuildTowerStation(C);
    MoveTower(0,OutdoorParkLayout::DropTowerOpenRestraint);
    for (double Side : {-1.0,1.0})
    {
        const FVector Lower = C+FVector(-1032,Side*146,125);
        const FVector Upper = C+FVector(-748,Side*146,288);
        Tube(EColor::Teal,Lower,Upper,8);
        for (double Along : {0.0,.5,1.0})
        {
            const FVector Spot = FMath::Lerp(Lower,Upper,Along);
            Tube(EColor::Teal,Spot-FVector(0,0,101),Spot,6);
        }
    }
    // Covered switchback and a clear boarding aisle beside the tower.
    const FVector Queue = C + FVector(-950, 620, 0);
    for (int32 Lane = 0; Lane < 4; ++Lane)
    {
        const FVector Start = Queue + FVector(-245 + (Lane % 2) * 85, -180 + Lane * 120, 24);
        Fence(Start, Start + FVector(405, 0, 0), 94);
    }
    Sign(C+FVector(-1430,230,211),TEXT("跳楼机"),FRotator(0,180,0),1.18);
    Views[9] = {C+FVector(-1375,-198,181),C+FVector(0,0,525)};
}

void AOutdoorParkMode::MoveTower(double Height, double RestraintAngle)
{
    TowerHeight = Height;
    TSet<UInstancedStaticMeshComponent*> Changed;
    int32 Restraint = 0;
    for (int32 Index = 0; Index < TowerSeats.Num(); ++Index)
    {
        const FRidePart& Part = TowerSeats[Index];
        FTransform Pose = Part.Rest;
        if (TowerRestraints.IsValidIndex(Restraint))
        {
            const FRideRestraint& Bar = TowerRestraints[Restraint];
            if (Index >= Bar.FirstPart)
            {
                const FQuat Raise(Bar.Axis,FMath::DegreesToRadians(-RestraintAngle));
                Pose.SetLocation(Bar.Hinge+Raise.RotateVector(Pose.GetLocation()-Bar.Hinge));
                Pose.SetRotation(Raise*Pose.GetRotation());
                Restraint += Index+1 == Bar.EndPart ? 1 : 0;
            }
        }
        Pose.AddToTranslation(FVector(0, 0, Height));
        Part.Mesh->UpdateInstanceTransform(Part.Instance, Pose, false, false, true);
        Changed.Add(Part.Mesh);
    }
    for (auto* Mesh : Changed)
    {
        Mesh->MarkRenderStateDirty();
    }
}

void AOutdoorParkMode::StartTower()
{
    TowerTime = 0;
    if (ReturnLabel)
    {
        ReturnLabel->SetText(FText::FromString(TEXT("返回站台")));
    }
    if (RideHint)
    {
        SetRideHintAvailable(false);
    }
    UpdateTower(0);
}

bool AOutdoorParkMode::CanReleaseTower() const
{
    return TowerTime >= OutdoorParkLayout::DropTowerLiftEnd
        && TowerTime < OutdoorParkLayout::DropTowerReleaseTime;
}

void AOutdoorParkMode::UpdateTower(float DeltaSeconds)
{
    using namespace OutdoorParkLayout;
    if (TowerTime < 0)
    {
        return;
    }
    const double Previous = TowerTime;
    TowerTime += DeltaSeconds;

    const double DropSeconds = TowerTime-DropTowerReleaseTime;
    if (Previous < DropTowerLoadingTime && TowerTime >= DropTowerLoadingTime)
    {
        PlayParkCue(TEXT("ParkLatch"),DropTowerSeatEye,.57f);
    }
    if (Previous < DropTowerReleaseTime && DropSeconds >= 0)
    {
        PlayParkCue(TEXT("ParkLatch"),DropTowerSeatEye+FVector(0,0,DropTowerHeight),.70f,1.11f);
    }
    if (Previous < DropTowerReleaseTime+DropTowerFreeFallSeconds && DropSeconds >= DropTowerFreeFallSeconds)
    {
        PlayParkCue(TEXT("ParkBrake"),DropTowerSeatEye+FVector(0,0,DropTowerBrakeDistance),.83f);
    }
    const double SinceStop = DropSeconds-DropTowerFreeFallSeconds-DropTowerBrakeSeconds;
    if (SinceStop >= DropTowerUnloadTime)
    {
        SetView(9);
        if (RideHint)
        {
            RideHint->SetText(FText::FromString(TEXT("再来一次")));
        }
        return;
    }

    if (RideHint && Previous < DropTowerLiftEnd && CanReleaseTower())
    {
        RideHint->SetText(FText::FromString(TEXT("放行")));
        SetRideHintAvailable(true);
    }
    if (DropSeconds >= 0 && bRideHintAvailable)
    {
        SetRideHintAvailable(false);
    }
    double Height = DropTowerHeight * FMath::SmoothStep(DropTowerLoadingTime,DropTowerLiftEnd,TowerTime);
    if (DropSeconds >= 0 && DropSeconds < DropTowerFreeFallSeconds)
    {
        Height = DropTowerHeight - DropTowerGravity*DropSeconds*DropSeconds*.5;
    }
    else if (DropSeconds >= DropTowerFreeFallSeconds)
    {
        const double Remaining = FMath::Clamp(-SinceStop/DropTowerBrakeSeconds,0.0,1.0);
        Height = DropTowerBrakeDistance*Remaining*Remaining;
    }
    const double OpenAmount = 1-FMath::SmoothStep(0.0,DropTowerLoadingTime,TowerTime)
        + FMath::SmoothStep(0.0,DropTowerUnloadTime,SinceStop);
    PositionTowerGates(OpenAmount);
    MoveTower(Height,DropTowerOpenRestraint*OpenAmount);
    ViewCamera->SetActorLocationAndRotation(DropTowerSeatEye+FVector(0,0,Height-(bWasXR ? 155 : 0)),FRotator(0,180,0));
    PositionRideControls();
}

void AOutdoorParkMode::StartCarousel(int32 Horse)
{
    CarouselTime = 0;
    PlayParkCue(TEXT("ParkCarousel"),CarouselDrive->GetRelativeLocation()+FVector(0,0,130),.61f);
    CarouselMountedHorse = CarouselHorses.IsValidIndex(Horse) ? Horse : INDEX_NONE;
    if (RideHint)
    {
        SetRideHintAvailable(CarouselMountedHorse == INDEX_NONE);
        RideHint->SetText(FText::FromString(TEXT("旋转中")));
    }
    if (ReturnLabel && CarouselMountedHorse != INDEX_NONE)
    {
        ReturnLabel->SetText(FText::FromString(TEXT("返回站台")));
    }
    UpdateCarousel(0);
}

void AOutdoorParkMode::StopCarousel()
{
    if (CarouselTime < 0)
    {
        return;
    }
    CarouselTime = -1;
    CarouselMountedHorse = INDEX_NONE;
    PositionCarouselBoardingGates(1);
    CarouselDrive->SetRelativeRotation(FRotator::ZeroRotator);
    for (int32 Index = 0; Index < CarouselHorses.Num(); ++Index)
    {
        FVector Mount = CarouselHorses[Index]->GetRelativeLocation();
        Mount.Z = CarouselRestHeights[Index];
        CarouselHorses[Index]->SetRelativeLocation(Mount);
    }
}

void AOutdoorParkMode::UpdateCarousel(float DeltaSeconds)
{
    if (CarouselTime < 0)
    {
        return;
    }
    CarouselTime = FMath::Min(CarouselTime+DeltaSeconds,CarouselDuration);
    if (CarouselTime >= CarouselDuration)
    {
        if (WalkupRide == 5 && CarouselMountedHorse != INDEX_NONE)
        {
            GoBack();
        }
        else
        {
            SetView(5);
        }
        return;
    }
    const double SpinEnd = CarouselLoadingSeconds+CarouselRunSeconds;
    const double OpenAmount = 1-FMath::SmoothStep(0.0,CarouselLoadingSeconds,CarouselTime)
        +FMath::SmoothStep(SpinEnd,CarouselDuration,CarouselTime);
    PositionCarouselBoardingGates(OpenAmount);
    const double Turns = 2*FMath::SmoothStep(CarouselLoadingSeconds,SpinEnd,CarouselTime);
    CarouselDrive->SetRelativeRotation(FRotator(0,-360*Turns,0));
    for (int32 Index = 0; Index < CarouselHorses.Num(); ++Index)
    {
        USceneComponent* Horse = CarouselHorses[Index].Get();
        const double Rest = (Index%3-1)*1.19;
        FVector Mount = Horse->GetRelativeLocation();
        Mount.Z = CarouselRestHeights[Index] + 16*(FMath::Sin(Rest+Turns*UE_DOUBLE_TWO_PI*4)-FMath::Sin(Rest));
        Horse->SetRelativeLocation(Mount);
    }
    if (CarouselMountedHorse != INDEX_NONE)
    {
        const FTransform Horse = CarouselHorses[CarouselMountedHorse]->GetComponentTransform();
        const FRotator Forward(0,Horse.Rotator().Yaw-90,0);
        const FVector Eye = Horse.TransformPosition(FVector(22,29,CarouselMountedHorse < 12 ? 176 : 152));
        ViewCamera->SetActorLocationAndRotation(Eye - FVector(0,0,bWasXR ? ControlEyeHeight : 0),Forward);
        PositionRideControls();
    }
}
