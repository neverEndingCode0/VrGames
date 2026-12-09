#include "OutdoorParkMode.h"
#include "SceneryProp.h"
#include "Algo/BinarySearch.h"
#include "Camera/CameraActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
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
    Pavilion(Station, {1320, 650}, 395, EColor::Coral);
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
    CoasterPath = SmoothPath(Route, 11);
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
    BuildCoasterTrack(108,16);
    BuildCoasterTrain(Route[0].X,Station);

    // The lift channel runs between the rails. The raised walkway stays outside the cars.
    constexpr double LiftStart = 1460;
    constexpr double LiftEnd = 17510;
    for (double Along = LiftStart; Along < LiftEnd; Along += 110)
    {
        const FTransform A = SampleCoaster(Along);
        const FTransform B = SampleCoaster(FMath::Min(Along+110,LiftEnd));
        Tube(EColor::Steel,A.TransformPosition(FVector(0,0,-7)),B.TransformPosition(FVector(0,0,-7)),8);
        const FVector Deck = A.TransformPosition(FVector(0,-162,-9));
        Box(EColor::Steel,Deck,{112,75,7},A.Rotator());
        for (double Tread : {24.0,74.0})
        {
            const FTransform Step = SampleCoaster(FMath::Min(Along+Tread,LiftEnd));
            Box(EColor::Steel,Step.TransformPosition(FVector(0,-162,-1)),{4,71,3},Step.Rotator());
        }
        for (double Height : {34.0,77.0})
        {
            Tube(EColor::Teal,A.TransformPosition(FVector(0,-205,Height)),
                B.TransformPosition(FVector(0,-205,Height)),5);
        }
        if (FMath::Fmod(Along-LiftStart,220.0) < 1.0)
        {
            Tube(EColor::Steel,A.TransformPosition(FVector(0,-205,-9)),
                A.TransformPosition(FVector(0,-205,77)),6);
            Beam(EColor::Steel,A.TransformPosition(FVector(0,-7,-39)),
                A.TransformPosition(FVector(0,-198,-15)),12);
            Tube(EColor::Steel,A.TransformPosition(FVector(0,-55,-56)),
                A.TransformPosition(FVector(0,-142,-15)),6);
        }
    }
    for (int32 Index = 0; Index < 11; ++Index)
    {
        const double X = -610 + Index * 116;
        for (double Side : {-1.0, 1.0})
        {
            const FVector Edge = Station + FVector(X,Side * 150,25);
            Box(EColor::Gold, Edge, {62,18,4});
        }
    }
    for (double Side : {-1.0, 1.0})
    {
        for (int32 Board = 0; Board < 18; ++Board)
        {
            const double Y = (Board + 0.5) * 18.0;
            Box(EColor::Wood, Station + FVector(0,Side*Y,395+(325-Y)*0.25-14),
                {1395,17.5,4}, FRotator(0,0,Side*14));
        }
    }
    for (double X : {-440.0, 0.0, 440.0})
    {
        Disk(EColor::Steel, Station + FVector(X,0,416), 44, 22);
        Form(EForm::Sphere, EColor::IvoryLight, Station + FVector(X,0,397), {57,57,25});
        FixtureLight(Station + FVector(X,-22,379), 720, 465);
    }
    for (double Marker = 3200; Marker < CoasterDistances.Last() - 2800; Marker += 1850)
    {
        const FVector Position = SampleCoaster(Marker).GetLocation();
        Form(EForm::Sphere, EColor::Glow, Position + FVector(0,0,143), {44,44,44}, FRotator::ZeroRotator, true);
    }
    for (double Side : {-1.0, 1.0})
    {
        for (int32 Bay = 0; Bay < 4; ++Bay)
        {
            const double X = -414 + Bay * 213;
            for (double Edge : {-1.0, 1.0})
            {
                const FVector Post = Station + FVector(X+Edge*72,Side*173,24);
                Tube(EColor::Steel, Post, Post + FVector(0,0,76), 5);
                Disk(EColor::Steel, Post + FVector(0,0,2), 7, 4);
            }
            // Leave a clear opening opposite each car door. The short barrier
            // between bays keeps guests on the platform between openings.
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
            for (double Height : {43.0, 72.0})
            {
                auto* GateRail = PlaceSceneryProp(Gate, TEXT("/Engine/BasicShapes/Cube"), FVector(68,0,Height), 0, 1.0f);
                if (GateRail)
                {
                    GateRail->SetRelativeScale3D(FVector(1.35,0.035,0.045));
                    GateRail->SetMaterial(0, SteelSurface);
                }
            }
            auto* Upright = PlaceSceneryProp(Gate, TEXT("/Engine/BasicShapes/Cube"), FVector(130,0,58), 0, 1.0f);
            if (Upright)
            {
                Upright->SetRelativeScale3D(FVector(0.045,0.048,0.33));
                Upright->SetMaterial(0, SteelSurface);
            }
        }
    }
    SetCoasterGateAngle(75);
    BuildCoasterStationFront(Station);
    Sign(Station + FVector(482, -214, 242), TEXT("登车区"));
    for (double X : {-418.0, 10.0, 436.0})
    {
        const FVector Threshold = Station + FVector(X, -156, 25);
        Box(EColor::Steel, Threshold, {128, 13, 3});
        for (double Pin : {-48.0, 0.0, 48.0})
        {
            Disk(EColor::Gold, Threshold + FVector(Pin, 0, 2), 2.3, 2);
        }
    }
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
    const double Length = CoasterDistances.Last();
    const FTransform Current = SampleCoaster(Lead.StartDistance + CoasterDistance);
    const double Launch = FMath::SmoothStep(0.0, 640.0, CoasterDistance);
    const double Braking = FMath::SmoothStep(0.0, 2500.0, Length - CoasterDistance);
    const double Grade = Current.GetRotation().GetForwardVector().Z;
    const double Downhill = FMath::SmoothStep(0.0, .55, -Grade);
    const double Uphill = FMath::SmoothStep(.15, .65, Grade);
    const double Speed = FMath::Lerp(210.0, 1060.0 + 1420.0 * Downhill - 440.0 * Uphill, Launch * Braking);
    CoasterDistance += Speed * DeltaSeconds;
    if (CoasterDistance >= Length)
    {
        SetView(SelectedView);
        if (RideHint)
        {
            RideHint->SetText(FText::FromString(TEXT("已到站 · 再乘一圈")));
        }
        return;
    }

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
    SetCoasterGateAngle(75);
    SetCoasterRestraintAngle(CoasterRestraintOpen);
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
    Pavilion(C + FVector(-715,0,0), {665,2170}, 402, EColor::Coral);
    Sign(C + FVector(-1083,40,331), TEXT("摩天轮"));
    Box(EColor::Paving, C + FVector(-1120,0,15), {691,2170,28});
    for (double Lamp : {-776.0,0.0,776.0})
    {
        Disk(EColor::Steel, C + FVector(-733,Lamp,393), 33, 18);
        Disk(EColor::IvoryLight, C + FVector(-733,Lamp,381), 27, 9);
        FixtureLight(C + FVector(-733,Lamp,365), 530, 510);
    }
    const FVector RampStart = C + FVector(-1030,-235,29);
    const FVector RampEnd = C + FVector(-478,-235,109);
    const FVector Rise = RampEnd - RampStart;
    Box(EColor::Concrete, (RampStart+RampEnd)*.5, {Rise.Size()+20,438,25}, Rise.Rotation());
    for (double Side : {-1.0,1.0})
    {
        const FVector Edge(0,Side*203,88);
        Tube(EColor::Teal, RampStart+Edge, RampEnd+Edge, 7);
        for (int32 Post = 0; Post <= 4; ++Post)
        {
            const FVector Foot = FMath::Lerp(RampStart,RampEnd,Post/4.0) + FVector(0,Edge.Y,0);
            Tube(EColor::Steel, Foot, Foot+FVector(0,0,90), 5);
        }
    }
    Sign(C + FVector(-1033,691,186), TEXT("出口"));
    Fence(C + FVector(-1040,503,28), C + FVector(-568,503,28), 95);
    Fence(C + FVector(-1040,884,28), C + FVector(-568,884,28), 95);
    Box(EColor::Paving, C + FVector(-274,0,52), {420,1260,104});
    Box(EColor::Wood, C + FVector(-265,0,105), {425,1280,16});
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
        Fence(C + FVector(-470,Side*630,113), C + FVector(-48,Side*630,113), 92);
        for (int32 Step = 0; Step < 5; ++Step)
        {
            Box(EColor::Wood, C + FVector(-600 - Step*29,Side*410,102-Step*19), {34,150,16});
        }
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
        RoundedBox(EColor::Wood, Cabin + FVector(0,0,134), {212,155,11});
        for (double Side : {-1.0,1.0})
        {
            RoundedBox(EColor::Steel, Cabin + FVector(0,Side*78,-4), {144,12,53});
            RoundedBox(EColor::Cream, Cabin + FVector(0,Side*75,17), {151,35,16});
            RoundedBox(Finish, Cabin + FVector(0,Side*91,40), {152,15,57}, FRotator(0,0,Side*9));
            Tube(EColor::Steel, Cabin + FVector(-55,Side*72,102), Cabin + FVector(55,Side*72,102), 4.5);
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
            Box(EColor::Glazing, Door + FVector(0,0,78), {1.3,64,111});
            Tube(EColor::Steel, Door + FVector(0,-34,-25), Door + FVector(0,-34,137), 4.5);
            Tube(EColor::Steel, Door + FVector(0,34,-25), Door + FVector(0,34,137), 4.5);
            const FVector Latch = Door + FVector(0,-Side*30,52);
            RoundedBox(EColor::Steel, Latch, {5,12,36});
            for (double Height : {-11.0,11.0})
            {
                Tube(EColor::Steel, Latch + FVector(0,0,Height), Latch + FVector(9,0,Height), 3.4);
            }
            Tube(EColor::Gold, Latch + FVector(9,0,-11), Latch + FVector(9,0,11), 3.7);
        }
    }
    RecordingFerrisCabin = INDEX_NONE;
    ConstellationNodes = {C + FVector(-2360, -630, 4320), C + FVector(-2150, 280, 4530),
        C + FVector(-2570, 530, 4275)};
    for (const FVector& Point : ConstellationNodes)
    {
        Form(EForm::Sphere, EColor::Glow, Point, {67,67,67}, FRotator::ZeroRotator, true);
    }
    bRecordingFerrisRim = true;
    for (int32 Step = 0; Step < 48; ++Step)
    {
        const double A = UE_DOUBLE_TWO_PI * Step / 48.0;
        Form(EForm::Sphere, EColor::IvoryLight, Hub + FVector(-108, Radius * FMath::Cos(A), Radius * FMath::Sin(A)), {23,27,27});
    }
    bRecordingFerrisRim = false;
    Views[2] = {C + FVector(-1375,-235,188), C + FVector(-120,-42,305)};
    BuildFerrisForecourt(C);
    FerrisObservation = {Hub + FVector(0,0,Radius - 152), C + FVector(-7520,1280,3140)};
    SetFerrisPose(0);
}

void AOutdoorParkMode::SetFerrisPose(double Angle)
{
    const FQuat Rotation(FVector::ForwardVector, Angle);
    FerrisRotor->SetRelativeRotation(Rotation);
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
                Pose.AddToTranslation(FVector(0,60 * Side * FerrisDoorOpen,0));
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
    constexpr double ClosingSeconds = 1.5;
    const double Previous = FerrisTime;
    FerrisTime = FMath::Min(FerrisTime + DeltaSeconds, End);
    if (FerrisTime >= End)
    {
        SetView(2);
        return;
    }
    FerrisDoorOpen = 1 - FMath::SmoothStep(0.0,ClosingSeconds,FerrisTime);
    const double Ascent = FMath::SmoothStep(ClosingSeconds, FerrisRiseSeconds, FerrisTime);
    const double Descent = FMath::SmoothStep(DescendAt, End, FerrisTime);
    const double Angle = UE_DOUBLE_PI * (Ascent + Descent);
    SetFerrisPose(Angle);
    const FQuat Rotation(FVector::ForwardVector, Angle);
    const FVector Radius = FerrisObservation.Eye - FerrisHub + FVector(0,0,152);
    const FVector Eye = FerrisHub + Rotation.RotateVector(-Radius) - FVector(0,0,152);
    FRotator Facing = (FerrisObservation.LookAt - FerrisObservation.Eye).Rotation();
    if (bWasXR)
    {
        Facing.Pitch = 0;
    }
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
    Box(EColor::Water, Pool + FVector(0,0,24), {2074,752,28});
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
        Beam(EColor::Wood, Upper, Lower, 28);
        Tube(EColor::Steel, Upper + FVector(0,0,17), Lower + FVector(0,0,17), 7);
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
    const FVector Delta = Runout - Summit;
    Box(EColor::Water, (Summit + Runout) / 2, {Delta.Size(), 179, 18}, Delta.Rotation());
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
    const double Radius[] = {0.31, 0.82, 1.0, 1.0, 0.82, 0.33};
    const TArray<double> CrossSection = {-1.0, -0.94, -0.65, 0.0, 0.65, 0.94, 1.0, 0.84, 0.62, 0.0, -0.62, -0.84};
    const TArray<double> Depth = {18, -8, -31, -41, -31, -8, 18, 19, -5, -13, -5, 19};
    TArray<FVector> Vertices, Normals;
    TArray<int32> Indices;
    TArray<FVector2D> UVs;
    const int32 Columns = CrossSection.Num();
    for (int32 Row = 0; Row < UE_ARRAY_COUNT(Radius); ++Row)
    {
        for (int32 Column = 0; Column < Columns; ++Column)
        {
            Vertices.Emplace((Row-2.5)*62, 57*CrossSection[Column]*Radius[Row], Depth[Column]*Radius[Row]);
            UVs.Emplace(Row*0.35, Column*0.15);
            Normals.Add(FVector::ZeroVector);
            if (Row > 0)
            {
                const int32 A = (Row-1)*Columns+Column;
                const int32 B = (Row-1)*Columns+(Column+1)%Columns;
                Indices.Append({A, A+Columns, B+Columns, A, B+Columns, B});
            }
        }
    }
    for (int32 I = 0; I < Indices.Num(); I += 3)
    {
        const int32 A = Indices[I], B = Indices[I+1], D = Indices[I+2];
        const FVector Normal = FVector::CrossProduct(Vertices[D]-Vertices[A], Vertices[B]-Vertices[A]);
        Normals[A] += Normal;
        Normals[B] += Normal;
        Normals[D] += Normal;
    }
    for (FVector& Normal : Normals)
    {
        Normal.Normalize();
    }
    FlumeBoat->CreateMeshSection_LinearColor(0, Vertices, Indices, Normals, UVs, {}, {}, false);
    FlumeBoat->SetMaterial(0, OakSurface);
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
    BuildFlumeSpray();
    Views[3] = {C + FVector(-2400, -605, 177), C + FVector(-350, -215, 420)};
}

void AOutdoorParkMode::StartFlume(bool bRide)
{
    FlumeTime = 0;
    bFlumeRiding = bRide;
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
    const FVector Eye = Boat.GetLocation() + FRotator(0,BoatHeading.Yaw,0).RotateVector(FVector(77,0,115));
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
    FlumeTime += DeltaSeconds;
    const double Climb = FlumeTime - FlumeCruiseSeconds;
    const double Transfer = Climb - FlumeLiftSeconds;
    const double Descent = Transfer - FlumeTurnSeconds;
    const double Coast = Descent - FlumeDropSeconds;
    const FRotator LiftDirection = (FlumeLiftEnd-FlumeLiftStart).Rotation();
    const FRotator DropDirection = (FlumeSplash-FlumeStart).Rotation();
    if (Climb < 0)
    {
        FlumeBoat->SetRelativeTransform(SampleFlumeCourse(FlumeCruise, FlumeCruiseDistances,
            FlumeTime/FlumeCruiseSeconds));
    }
    else if (Transfer < 0)
    {
        const double Progress = Climb/FlumeLiftSeconds;
        FlumeBoat->SetRelativeLocationAndRotation(FMath::Lerp(FlumeLiftStart,FlumeLiftEnd,Progress), LiftDirection);
    }
    else if (Descent < 0)
    {
        FlumeBoat->SetRelativeTransform(SampleFlumeCourse(FlumeTurn, FlumeTurnDistances,
            Transfer/FlumeTurnSeconds));
    }
    else if (Coast < 0)
    {
        const double Progress = FMath::Square(Descent/FlumeDropSeconds);
        FlumeBoat->SetRelativeLocationAndRotation(FMath::Lerp(FlumeStart,FlumeSplash,Progress), DropDirection);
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
        if (T >= 1)
        {
            if (bFlumeRiding)
            {
                SetView(3);
                return;
            }
            FlumeTime = -1;
            if (RideHint)
            {
                SetRideHintAvailable(true);
                RideHint->SetText(FText::FromString(TEXT("再放一艘")));
            }
            PositionRideControls();
        }
    }
    if (bFlumeRiding)
    {
        FollowFlumeBoat(DeltaSeconds);
    }
}

void AOutdoorParkMode::BuildBumperCars(FVector C)
{
    BumperCenter = C;
    Box(EColor::Concrete, C + FVector(0,0,10), {2120,2670,20});
    BuildBumperPavilion(C);
    Box(EColor::Steel, C + FVector(0,0,26), {1390,2260,18});
    if (auto* Floor = PlaceSceneryProp(ParkRoot,TEXT("/Engine/BasicShapes/Plane"),C+FVector(0,0,37),0,1.0f))
    {
        Floor->SetRelativeScale3D(FVector(13.9,22.6,1));
        Floor->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/ParkBumperFloor.ParkBumperFloor")));
    }
    for (double Side : {-1.0,1.0})
    {
        const FVector A = C + FVector(-690,Side*1115,69);
        const FVector B = C + FVector(690,Side*1115,69);
        Tube(EColor::Teal, A, B, 29);
        Tube(EColor::Steel, A + FVector(0,0,24), B + FVector(0,0,24), 7);
        Fence(A - FVector(0,0,46), B - FVector(0,0,46));
        Fence(C + FVector(Side*690,-1115,23), C + FVector(Side*690,-342,23));
        Fence(C + FVector(Side*690,342,23), C + FVector(Side*690,1115,23));
        for (int32 Tile = -9; Tile <= 9; ++Tile)
        {
            Box(EColor::Gold, C + FVector(Side*662,Tile*110,37), {15,59,3});
        }
        for (int32 Index = 0; Index < 9; ++Index)
        {
            const double Y = -984 + Index*246;
            Tube(EColor::Steel, C + FVector(-730,Y,484), C + FVector(730,Y,484), 5);
            Tube(EColor::Steel, C + FVector(Side*690,Y,-8), C + FVector(Side*690,Y,93), 13);
        }
    }
    for (int32 BeamIndex = -4; BeamIndex <= 4; ++BeamIndex)
    {
        const double X = BeamIndex*161;
        Tube(EColor::Steel, C + FVector(X,-1144,483), C + FVector(X,1144,483), 5);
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
        const FVector Car = C + FVector(-455 + (Index%3)*450, Side*1000, 37);
        DressBumperCar(PlaceSceneryProp(ParkRoot, CarMesh, Car, Side*90, 1.0f),Paints[Index]);
    }
    for (int32 Index = 0; Index < 4; ++Index)
    {
        if (auto* Car = PlaceSceneryProp(ParkRoot, CarMesh, C, 0, .98f))
        {
            DressBumperCar(Car,Paints[Index]);
            BumperRivals.Add(Car);
            BumperRivalOffsets.Add(FVector::ZeroVector);
        }
    }
    PositionBumperRivals();
    BumperCar = PlaceSceneryProp(ParkRoot, CarMesh, C + FVector(-370,0,37), 0, 1.0f);
    DressBumperCar(BumperCar,Paints[3]);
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
    if (auto* Stem = PlaceSceneryProp(Car,Cylinder,FVector(-78,30,246),0,1.0f))
    {
        Stem->SetRelativeScale3D(FVector(.045,.045,3.92));
        Stem->SetMaterial(0,SteelSurface);
    }
    if (auto* Contact = PlaceSceneryProp(Car,Cylinder,FVector(-78,30,441),0,1.0f))
    {
        Contact->SetRelativeScale3D(FVector(.13,.13,.08));
        Contact->SetMaterial(0,SteelSurface);
    }
}

void AOutdoorParkMode::StartBumperDrive()
{
    bBumperDriving = true;
    bBumperWalkupDriven = WalkupRide == 4;
    BumperVelocity = FVector::ZeroVector;
    AimDirection = FVector::ForwardVector;
    if (ReturnLabel && RideHint)
    {
        ReturnLabel->SetText(FText::FromString(TEXT("结束驾驶")));
        SetRideHintAvailable(true);
        RideHint->SetText(FText::FromString(TEXT("看向行驶方向")));
    }
    UpdateBumperCar(0);
}

void AOutdoorParkMode::PositionBumperRivals()
{
    for (int32 Index = 0; Index < BumperRivals.Num(); ++Index)
    {
        const double A = BumperTime*(.415+Index*.028) + Index*UE_DOUBLE_TWO_PI/BumperRivals.Num();
        const double Sin = FMath::Sin(A);
        const double Cos = FMath::Cos(A);
        const FVector Location = BumperCenter + FVector((319+Index*22)*Cos, (579+Index*24)*Sin, 37)
            + BumperRivalOffsets[Index];
        BumperRivals[Index]->SetRelativeLocationAndRotation(Location, FVector(-351*Sin,619*Cos,0).Rotation());
    }
}

void AOutdoorParkMode::UpdateBumperCar(float DeltaSeconds)
{
    if (!bBumperDriving || !BumperCar)
    {
        return;
    }
    const double Step = FMath::Clamp(double(DeltaSeconds),0.0,.05);
    const FVector Position = BumperCar->GetRelativeLocation();
    const double CurrentYaw = BumperCar->GetRelativeRotation().Yaw;
    const double Steering = FMath::FindDeltaAngleDegrees(CurrentYaw, AimDirection.Rotation().Yaw);
    const double Yaw = bAimingReturn ? CurrentYaw : CurrentYaw + FMath::Clamp(Steering, -55*Step, 55*Step);
    FVector Next = Position;
    if (!bAimingReturn)
    {
        BumperTime += Step;
        for (FVector& Offset : BumperRivalOffsets)
        {
            Offset *= FMath::Exp(-Step*2.8);
        }
        PositionBumperRivals();
        const FVector Forward = FRotator(0,Yaw,0).Vector();
        BumperVelocity = FMath::VInterpTo(BumperVelocity, Forward*225, Step, 3.9);
        Next += BumperVelocity*Step;
        for (int32 Index = 0; Index < BumperRivals.Num(); ++Index)
        {
            const FVector Gap = Next-BumperRivals[Index]->GetRelativeLocation();
            const double Distance = Gap.Size2D();
            constexpr double Rim = 151;
            if (Distance < Rim)
            {
                const FVector Normal = Distance > UE_SMALL_NUMBER ? Gap/Distance : -Forward;
                Next += Normal*(Rim-Distance);
                const double Impact = FMath::Max(0.0,-FVector::DotProduct(BumperVelocity,Normal));
                BumperVelocity += Normal*(Impact*1.42);
                BumperRivalOffsets[Index] = (BumperRivalOffsets[Index] - Normal*(Impact*.22))
                    .GetClampedToMaxSize(70);
            }
        }
        const FVector Limits(530,800,0);
        for (int32 Axis = 0; Axis < 2; ++Axis)
        {
            const double Local = Next[Axis]-BumperCenter[Axis];
            if (FMath::Abs(Local) > Limits[Axis])
            {
                Next[Axis] = BumperCenter[Axis] + FMath::Clamp(Local,-Limits[Axis],Limits[Axis]);
                if (BumperVelocity[Axis]*Local > 0)
                {
                    BumperVelocity[Axis] *= -.42;
                }
            }
        }
    }
    else
    {
        BumperVelocity = FVector::ZeroVector;
    }
    const FRotator Facing(0,Yaw,0);
    BumperCar->SetRelativeLocationAndRotation(Next, Facing);
    const FVector Eye = Next + Facing.RotateVector(FVector(-40,0,82));
    const FRotator HeadRest(bWasXR ? 0 : -6, Yaw, 0);
    ViewCamera->SetActorLocationAndRotation(Eye - FVector(0,0,bWasXR ? ControlEyeHeight : 0), HeadRest);
    PositionRideControls();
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
    bRecordingCarousel = false;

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
        PlaceSceneryProp(Horse,TEXT("/Game/RealScenery/CarouselHorse/CarouselHorse/StaticMeshes/CarouselHorse"),
            FVector::ZeroVector,0,Scale);
        bRecordingCarousel = true;
        const FVector Pole = Foot + Orientation.RotateVector(FVector(0,-39,0));
        Beam(EColor::Gold,Pole + FVector(0,0,Base-17),Pole + FVector(0,0,Base < 200 ? 600 : 1275),8);
        bRecordingCarousel = false;
    };
    for (int32 Index = 0; Index < 12; ++Index)
    {
        const double A = Index * UE_DOUBLE_TWO_PI / 12;
        Mount(A,Index%2 ? 480 : 610,132,1);
        const EColor Tack = Index % 2 ? EColor::Teal : EColor::Coral;
        const FVector Fascia = C + XY(A, 796) + FVector(0, 0, 653);
        const FRotator Face(0, FMath::RadiansToDegrees(A), 0);
        Box(Tack, Fascia, {10, 246, 41}, Face);
        Form(EForm::Sphere, EColor::Gold, Fascia + Face.Vector() * 12, {12, 62, 31}, Face);
        Beam(EColor::Gold,C+XY(A,768)+FVector(0,0,588),C+XY(A,188)+FVector(0,0,588),8);
        const FVector Lamp = C + XY(A, 756) + FVector(0,0,616);
        Disk(EColor::Gold, Lamp + FVector(0,0,8), 20, 14);
        Form(EForm::Sphere, EColor::IvoryLight, Lamp, {24,24,26});
        if (Index%3 == 0)
        {
            FixtureLight(C + XY(A,662) + FVector(0,0,566), 450, 390);
        }
        const FVector Inlay = C + XY(A,183);
        Box(EColor::Gold, Inlay + FVector(0,0,385), {12,83,309}, Face);
        Box(Index%2 ? EColor::Teal : EColor::Coral,
            Inlay + Face.Vector()*7 + FVector(0,0,385), {9,71,291}, Face);
        Form(EForm::Sphere, EColor::Gold,
            Inlay + Face.Vector()*11 + FVector(0,0,484), {13,36,36}, Face);
        for (double Offset : {-73.0,73.0})
        {
            const FVector Bulb = Fascia + Face.RotateVector(FVector(18,Offset,0));
            Form(EForm::Sphere,EColor::IvoryLight,Bulb,{9,13,13});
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
        RoundedBox(Bay%2 ? EColor::Coral : EColor::Teal,Crest,{17,185,62},Face);
        Form(EForm::Sphere,EColor::Gold,Crest + Along*12,{16,68,38},Face);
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
    ChairsCenter = C;
    Disk(EColor::Concrete, C + FVector(0,0,35), 1380, 69);
    Disk(EColor::Wood, C + FVector(0,0,74), 1109, 19);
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
    BuildFlightChairCanopy();
    Disk(EColor::Cream, C + FVector(0,0,1132), 712, 64);
    Hoop(EColor::Teal, C + FVector(0,0,1117), FVector::ForwardVector, FVector::RightVector, 685, 32);
    Hoop(EColor::Gold, C + FVector(0,0,1179), FVector::ForwardVector, FVector::RightVector, 723, 15);
    Hoop(EColor::Gold, C + FVector(0,0,1107), FVector::ForwardVector, FVector::RightVector, 721, 12);
    Disk(EColor::Gold, C + FVector(0,0,1354), 85, 27);
    Disk(EColor::Teal, C + FVector(0,0,1374), 67, 17);
    for (int32 Index = 0; Index < 16; ++Index)
    {
        const double A = (Index + .5) * UE_DOUBLE_TWO_PI / 16;
        const FVector Edge = C + XY(A,709) + FVector(0,0,1143);
        const FRotator Facing = XY(A, 1).Rotation();
        const EColor Band[] = {EColor::Teal, EColor::Coral, EColor::Gold, EColor::Blue};
        RoundedBox(Band[Index % UE_ARRAY_COUNT(Band)], Edge, {24,266,63}, Facing);
        for (double Across : {-82.0,0.0,82.0})
        {
            const FVector Lamp = Edge + Facing.RotateVector(FVector(18,Across,0));
            Form(EForm::Sphere, EColor::IvoryLight, Lamp, {16,19,19});
        }
    }
    bRecordingChairCanopy = false;
    for (int32 Index = 0; Index < 16; ++Index)
    {
        const double A = Index * UE_DOUBLE_TWO_PI / 16;
        const FVector Top = C + XY(A,688) + FVector(0,0,1090);
        const FVector Seat = Top + FVector(0,0,-785);
        const FRotator Along(0,FMath::RadiansToDegrees(A),0);
        const FVector Across = Along.RotateVector(FVector(0,32,0));
        const FVector AcrossDirection = Across.GetSafeNormal();
        const FVector Forward = Along.Vector();
        RecordingChair = FlightChairs.Add({Top, {}});
        RoundedBox(EColor::Steel, Top + FVector(0,0,12), {59,69,27}, Along);
        Tube(EColor::Gold, Top - Across, Top + Across, 12);
        for (double Side : {-1.0,1.0})
        {
            const FVector Edge = Seat + Across*Side;
            const FVector Anchor = Top + Across*(Side*.66);
            const FVector Joint = Anchor - FVector(0,0,19);
            Hoop(EColor::Steel, Joint, AcrossDirection, FVector::UpVector, 7.3, 3.1, 9);
            Tube(EColor::Steel, Joint - FVector(0,0,7), Edge + Forward*23 + FVector(0,0,8), 3.8);
            Tube(EColor::Steel, Joint - FVector(0,0,7), Edge - Forward*26 + FVector(0,0,34), 3.8);
            Tube(EColor::Steel, Edge - Forward*28, Edge - Forward*31 + FVector(0,0,56), 5.6);
            Tube(EColor::Steel, Edge - Forward*27 + FVector(0,0,30), Edge + Forward*26 + FVector(0,0,30), 5.1);
            RoundedBox(EColor::Teal, Edge + Forward*5 + FVector(0,0,31), {33,9,10}, Along);
        }
        Tube(EColor::Steel, Seat + Forward*29 - Across + FVector(0,0,31),
            Seat + Forward*29 + Across + FVector(0,0,31), 6.0);
        Tube(EColor::Gold, Seat + Forward*29 - Across*.43 + FVector(0,0,31),
            Seat + Forward*29 + Across*.43 + FVector(0,0,31), 8);
        const EColor SeatColors[] = {EColor::Coral, EColor::Teal, EColor::Gold, EColor::Blue};
        Form(EForm::ChairShell, SeatColors[Index % UE_ARRAY_COUNT(SeatColors)], Seat, FVector(100), Along);
    }
    RecordingChair = INDEX_NONE;
    const FVector Queue = C + FVector(-1150,-1090,0);
    Pavilion(Queue, {449,368}, 265, EColor::Teal);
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
    Sign(C + FVector(-1438,226,167), TEXT("登乘区"));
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
        return XY(Angle, T) + FVector(0,0,1166 + 174*(1 - FMath::Pow(Along,1.68)) + Scallop);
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
    if (ReturnLabel && RideHint)
    {
        ReturnLabel->SetText(FText::FromString(TEXT("返回站台")));
        SetRideHintAvailable(false);
    }
    UpdateFlightChairs(0);
}

void AOutdoorParkMode::UpdateFlightChairs(float DeltaSeconds)
{
    if (ChairTime < 0)
    {
        return;
    }
    constexpr double Duration = 18;
    ChairTime = FMath::Min(ChairTime + DeltaSeconds, Duration);
    const double Phase = ChairTime / Duration;
    const double Turn = UE_DOUBLE_TWO_PI * 2 * FMath::SmoothStep(0.0, 1.0, Phase);
    const double Tilt = FMath::DegreesToRadians(29.0) * FMath::Sin(UE_DOUBLE_PI * Phase);
    const FQuat Rotation(FVector::UpVector, Turn);
    ChairRotor->SetRelativeRotation(Rotation);
    TSet<UInstancedStaticMeshComponent*> Changed;
    for (const FHangingAssembly& Chair : FlightChairs)
    {
        const FVector Radial = (Chair.Hanger - ChairsCenter).GetSafeNormal2D();
        const FQuat Swing(FVector::CrossProduct(FVector::UpVector, Radial), -Tilt);
        for (const FRidePart& Part : Chair.Parts)
        {
            const FVector SwingPosition = Chair.Hanger + Swing.RotateVector(Part.Rest.GetLocation() - Chair.Hanger);
            FTransform Pose(Rotation * Swing * Part.Rest.GetRotation(),
                ChairsCenter + Rotation.RotateVector(SwingPosition - ChairsCenter), Part.Rest.GetScale3D());
            Part.Mesh->UpdateInstanceTransform(Part.Instance, Pose, false, false, true);
            Changed.Add(Part.Mesh);
        }
    }
    for (auto* Mesh : Changed)
    {
        Mesh->MarkRenderStateDirty();
    }
    if (bFlightChairSeated && Phase < 1)
    {
        const FVector Hanger = FlightChairs[0].Hanger;
        const FVector Radial = (Hanger - ChairsCenter).GetSafeNormal2D();
        const FQuat Swing(FVector::CrossProduct(FVector::UpVector, Radial), -Tilt);
        const FVector SeatEye = Hanger + Swing.RotateVector(Radial * 7 + FVector(0,0,-709));
        FVector Eye = ChairsCenter + Rotation.RotateVector(SeatEye - ChairsCenter);
        Eye.Z -= bWasXR ? ControlEyeHeight : 0;
        const double Heading = Rotation.RotateVector(Radial).Rotation().Yaw + 11;
        ViewCamera->SetActorLocationAndRotation(Eye, FRotator(0, Heading, 0));
        PositionRideControls();
    }
    if (Phase >= 1)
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
    for (double Y : {-141.0,141.0})
    {
        Box(EColor::Gold, Origin + FVector(-69,Y,57), {13,14,113});
    }
    Beam(EColor::Gold, Origin + FVector(-69,-141,103), Origin + FVector(-69,141,103), 11);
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
            Box(EColor::Steel, Tread + FVector(Side*13,0,6), {4,230,3});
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
    SwingRides[0].SeatEye = C + FVector(-56, -190, 347);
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
    PlaceSceneryProp(PirateHull, TEXT("/Game/RealScenery/PirateShip/PirateShip/StaticMeshes/PirateShip"),
        C + FVector(0, 0, 82), 0, 1.0f);
    RecordingSwing = INDEX_NONE;
    BuildSwingForecourt(C + FVector(-590,0,0), 710);
    // The exit follows the outside of the queue and opens onto its own path.
    Box(EColor::Paving, C + FVector(-745, 807, 8), {638,218,17});
    Box(EColor::Paving, C + FVector(-425, 680, 8), {185,242,17});
    Fence(C + FVector(-1020,695,16), C + FVector(-492,695,16), 94);
    Fence(C + FVector(-1020,919,16), C + FVector(-492,919,16), 94);
    Sign(C + FVector(-1032,808,142), TEXT("出口"));
    Sign(C + FVector(-1022,-432,136), TEXT("排队入口"));
    Pavilion(C + FVector(-632,-770,0), {520,370}, 258, EColor::Teal);
    Sign(C + FVector(-753,-735,222), TEXT("海盗船"));
    Box(EColor::Paving, C + FVector(-1515, -285, 4), {850, 440, 16}, FRotator(0, 12, 0));
    for (double Side : {-1.0, 1.0})
    {
        const FVector Bed = C + FVector(-1420, -284 + Side * 345, 0);
        for (int32 Segment = 0; Segment < 5; ++Segment)
        {
            const FVector Center = Bed + FVector((Segment-2)*118, (Segment-2)*25, 0);
            Box(EColor::Brick, Center + FVector(0,0,19), {122,145,38}, FRotator(0, 12, 0));
            Box(EColor::DarkLeaf, Center + FVector(0,0,39), {116,128,5}, FRotator(0, 12, 0));
            for (double Y : {-46.0, 34.0})
            {
                Shrub(Center + FVector(0,Y,41), 76 + (Segment%2)*14);
            }
        }
        Tree(Bed + FVector(228,46 + Side * 105,35), Side > 0 ? 0.74 : 0.48, false);
    }
    Views[7] = {C + FVector(-1980, -545, 235), C + FVector(0, 0, 640)};
}

void AOutdoorParkMode::BuildGiantPendulum(FVector C)
{
    const FVector Pivot = C + FVector(0,0,2150);
    for (double X : {-363.0, 363.0})
    {
        for (double Side : {-1.0, 1.0})
        {
            const FVector Foot = C + FVector(X,Side * 1030,85);
            Box(EColor::Concrete, Foot - FVector(0,0,40), {245,261,80});
            Box(EColor::Steel, Foot, {141,151,17});
            const FVector Bearing = Pivot + FVector(X,0,0);
            Tube(EColor::Teal, Foot, Bearing, 90);
            const FVector Axis = (Bearing-Foot).GetSafeNormal();
            for (double T : {0.08,0.39,0.73,0.95})
            {
                const FVector Ring = FMath::Lerp(Foot,Bearing,T);
                Tube(EColor::Steel, Ring-Axis*6, Ring+Axis*6, 109);
            }
        }
        Beam(EColor::Teal, C + FVector(X,-587,970), C + FVector(X,587,970), 54);
    }
    Beam(EColor::Steel, Pivot + FVector(-415,0,0), Pivot + FVector(415,0,0), 215);
    Form(EForm::Cylinder, EColor::Gold, Pivot + FVector(-180,0,0), {304,304,259}, FRotator(90,0,0));
    const FRotator Swing = FRotator::ZeroRotator;
    const FVector ArmEnd = Pivot + Swing.RotateVector({0,0,-1720});
    SwingRides[1].Pivot = Pivot;
    SwingRides[1].SeatEye = ArmEnd + FVector(-392,0,106);
    RecordingSwing = 1;
    Beam(EColor::Gold, Pivot, ArmEnd, 105);
    SwingRides[1].GondolaCenter = ArmEnd;
    SwingRides[1].FirstGondolaPart = SwingRides[1].Parts.Num();
    Disk(EColor::Coral, ArmEnd - FVector(0,0,17), 418, 68);
    Disk(EColor::Steel, ArmEnd - FVector(0,0,57), 347, 29);
    Disk(EColor::Gold, ArmEnd + FVector(0,0,19), 392, 7);
    for (int32 Index = 0; Index < 24; ++Index)
    {
        const double A = Index * UE_DOUBLE_TWO_PI / 24;
        const FVector Offset = XY(A,356);
        const FQuat Facing = Swing.Quaternion() * FRotator(0, FMath::RadiansToDegrees(A), 0).Quaternion();
        const FVector Seat = ArmEnd + Swing.RotateVector(Offset);
        RoundedBox(EColor::Steel, Seat - Facing.GetUpVector() * 38, {99,61,29}, Facing.Rotator());
        RoundedBox(EColor::Coral, Seat - Facing.GetForwardVector()*40 + FVector(0,0,20), {21,57,80}, Facing.Rotator());
        Form(EForm::Sphere, EColor::Steel, Seat - Facing.GetForwardVector()*29 + FVector(0,0,49), {15,49,32}, Facing.Rotator());
        const FVector Front = Seat + Facing.GetForwardVector() * 39;
        const FVector Across = Facing.GetRightVector() * 25;
        Beam(EColor::Gold, Front + Across + FVector(0,0,10), Front - Across + FVector(0,0,10), 10);
        for (double Side : {-1.0,1.0})
        {
            Beam(EColor::Gold, Front + Side * Across + FVector(0,0,10),
                Seat - Facing.GetForwardVector()*28 + Side * Across + FVector(0,0,60), 8);
        }
        Form(EForm::Sphere, EColor::Gold, Seat + Facing.GetUpVector() * 13, {21,28,19}, Facing.Rotator());
    }
    RecordingSwing = INDEX_NONE;
    Box(EColor::Concrete, C + FVector(0,0,49), {731,1325,101});
    for (double Side : {-1.0,1.0})
    {
        const FVector Edge = C + FVector(Side*366,0,102);
        for (int32 Panel = -5; Panel <= 5; ++Panel)
        {
            Box(Panel%2 == 0 ? EColor::Steel : EColor::Teal, Edge+FVector(0,Panel*116,-8), {12,112,35});
        }
    }
    for (int32 Board = -14; Board <= 14; ++Board)
    {
        Box(EColor::Wood, C + FVector(0,Board*45,104), {729,44,8});
    }
    for (int32 Step = 0; Step < 5; ++Step)
    {
        Box(EColor::Wood, C + FVector(-375-Step*26,0,96-Step*18), {35,215,13});
    }
    for (double Y : {-1580.0,1580.0})
    {
        Fence(C + FVector(-897,Y,16), C + FVector(897,Y,16));
    }
    for (double X : {-897.0,897.0})
    {
        Fence(C + FVector(X,-1580,16), C + FVector(X,1580,16));
    }
    Pavilion(C + FVector(-936,-1210,0), {490,455}, 275, EColor::Teal);
    BuildSwingForecourt(C + FVector(-903,0,0), 855);
    Sign(C + FVector(-1120,-1210,211), TEXT("大摆锤"));
    Views[8] = {C + FVector(-2870, 1300, 183), C + FVector(0,0,1020)};
}

void AOutdoorParkMode::BuildDropTower(FVector C)
{
    Disk(EColor::Concrete, C + FVector(0,0,48), 780, 90);
    Disk(EColor::Wood, C + FVector(0,0,99), 725, 12);
    Disk(EColor::Steel, C + FVector(0,0,107), 442, 11);
    for (double X : {-1.0,1.0})
    {
        for (double Y : {-1.0,1.0})
        {
            const FVector Base = C + FVector(123*X, 123*Y, 98);
            Box(EColor::Steel, Base, {70, 70, 9});
            for (double BoltX : {-24.0, 24.0})
            {
                for (double BoltY : {-24.0, 24.0})
                {
                    Disk(EColor::Gold, Base + FVector(BoltX, BoltY, 7), 4, 7);
                }
            }
            const FVector Column = C + FVector(123*X,123*Y,1535);
            Box(EColor::Coral, Column, {37,37,2890});
            Box(EColor::Gold, Column + FVector(-23,0,0), {12,22,2880});
        }
    }
    for (int32 Step = 0; Step < 18; ++Step)
    {
        const double Z = 147 + Step * 157;
        for (double Y : {-1.0,1.0})
        {
            Beam(EColor::Teal, C + FVector(-124,Y*125,Z), C + FVector(124,Y*125,Z + 145), 15);
            Beam(EColor::Teal, C + FVector(124,Y*125,Z), C + FVector(-124,Y*125,Z + 145), 15);
        }
    }
    Disk(EColor::Teal, C + FVector(0,0,3015), 255, 130);
    Form(EForm::Cone, EColor::Gold, C + FVector(0,0,3170), {492,492,260});
    for (double X : {-114.0,114.0})
    {
        Tube(EColor::Steel, C + FVector(X,0,175), C + FVector(X,0,2920), 12);
    }
    bRecordingTower = true;
    const FVector Gondola = C + FVector(0,0,135);
    Disk(EColor::Coral, Gondola, 380, 73);
    Disk(EColor::Gold, Gondola + FVector(0,0,53), 352, 26);
    for (int32 Index = 0; Index < 12; ++Index)
    {
        const double A = UE_DOUBLE_TWO_PI * Index / 12;
        const FVector Seat = Gondola + XY(A, 295) + FVector(0,0,76);
        const FRotator Facing(0, FMath::RadiansToDegrees(A), 0);
        RoundedBox(EColor::Steel, Seat, {103,96,41}, Facing);
        RoundedBox(EColor::Teal, Seat - Facing.Vector() * 37 + FVector(0,0,51), {25,81,100}, Facing);
        for (double Side : {-1.0, 1.0})
        {
            const FVector Shoulder = Seat + Facing.RotateVector(FVector(-25, Side * 28, 74));
            const FVector Knee = Shoulder + Facing.Vector()*43 - FVector(0,0,48);
            Tube(EColor::Gold, Shoulder, Knee, 8);
            Tube(EColor::Steel, Shoulder + Facing.Vector()*12 - FVector(0,0,13), Knee, 12);
        }
    }
    bRecordingTower = false;
    for (int32 Index = 0; Index < 12; ++Index)
    {
        const double A = UE_DOUBLE_TWO_PI * Index / 12;
        Form(EForm::Sphere, EColor::Glow, C + XY(A + Index * 0.19, 722) + FVector(0,0,380+Index*176),
            {46,46,76}, FRotator::ZeroRotator, true);
    }
    Fence(C + FVector(-800,-750,23), C + FVector(-800,-173,23));
    Fence(C + FVector(-800,173,23), C + FVector(-800,750,23));
    Box(EColor::Paving, C + FVector(-1100,0,11), {602,331,22});
    Sign(C + FVector(-854,177,158), TEXT("登乘区"));
    // Covered switchback and a clear boarding aisle beside the tower.
    const FVector Queue = C + FVector(-950, 620, 0);
    Pavilion(Queue, {620, 520}, 250, EColor::Teal);
    for (int32 Lane = 0; Lane < 4; ++Lane)
    {
        const FVector Start = Queue + FVector(-245 + (Lane % 2) * 85, -180 + Lane * 120, 24);
        Fence(Start, Start + FVector(405, 0, 0), 94);
    }
    Views[9] = {C + FVector(-2910,-920,187), C + FVector(0,0,1310)};
}

void AOutdoorParkMode::MoveTower(double Height)
{
    TSet<UInstancedStaticMeshComponent*> Changed;
    for (const FRidePart& Part : TowerSeats)
    {
        FTransform Pose = Part.Rest;
        Pose.AddToTranslation(FVector(0, 0, Height));
        Part.Mesh->UpdateInstanceTransform(Part.Instance, Pose, false, false, true);
        Changed.Add(Part.Mesh);
    }
    for (auto* Mesh : Changed)
    {
        Mesh->MarkRenderStateDirty();
    }
}

void AOutdoorParkMode::UpdateTower(float DeltaSeconds)
{
    if (TowerTime < 0)
    {
        return;
    }
    const double Previous = TowerTime;
    TowerTime += DeltaSeconds;
    if (TowerTime >= 14)
    {
        MoveTower(0);
        TowerTime = -1;
        if (RideHint) RideHint->SetText(FText::FromString(TEXT("再来一次")));
        return;
    }
    if (RideHint && Previous < 8 && TowerTime >= 8)
    {
        RideHint->SetText(FText::FromString(TEXT("捏合放行")));
    }
    const double Lift = FMath::SmoothStep(0.0, 8.0, TowerTime);
    const double Drop = FMath::SmoothStep(12.0, 14.0, TowerTime);
    MoveTower(2520 * Lift * (1 - Drop));
}

void AOutdoorParkMode::StartCarousel(int32 Horse)
{
    CarouselTime = 0;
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
    CarouselTime += DeltaSeconds;
    if (CarouselTime >= CarouselRunSeconds)
    {
        SetView(5);
        return;
    }
    const double Turns = 2 * FMath::SmoothStep(0.0,CarouselRunSeconds,CarouselTime);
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
