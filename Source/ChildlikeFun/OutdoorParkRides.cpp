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
    Fence(Station + FVector(-660,348,23), Station + FVector(610,348,23));
    const FVector Route[] = {
        C + FVector(-2700,-780,48), C + FVector(-1930,-780,55), C + FVector(-1200,-780,98),
        C + FVector(200,-925,1700), C + FVector(1120,-655,2350), C + FVector(2100,420,940),
        C + FVector(1930,1270,397), C + FVector(420,1840,760), C + FVector(-660,1250,1020),
        C + FVector(-1200,660,525), C + FVector(-1000,260,140), C + FVector(-550,225,134),
        C + FVector(-140,190,300), C + FVector(4,155,710), C + FVector(-176,120,1120),
        C + FVector(-550,85,1275), C + FVector(-944,50,1090), C + FVector(-1094,15,690),
        C + FVector(-940,-20,295), C + FVector(-550,-55,128), C + FVector(340,-110,89),
        C + FVector(1320,-920,160), C + FVector(230,-1750,74), C + FVector(-1820,-1630,63),
        C + FVector(-2790,-1120,50), C + FVector(-2700,-780,48)};
    CoasterPath = SmoothPath(Route, 11);
    const TArray<FVector>& Rail = CoasterPath;
    CoasterDistances.Add(0);
    for (int32 Index = 1; Index < Rail.Num(); ++Index)
    {
        CoasterDistances.Add(CoasterDistances.Last() + FVector::Distance(Rail[Index - 1], Rail[Index]));
    }
    Track(Rail, 108, EColor::Teal, true, 16);
    for (int32 Row = 0; Row < UE_ARRAY_COUNT(CoasterCars); ++Row)
    {
        const FVector Car = Station + FVector(-410 + Row * 213, 0, 106);
        FCoasterCar& Rig = CoasterCars[Row];
        Rig.StartDistance = Car.X - Route[0].X;
        Rig.RestFrame = SampleCoaster(Rig.StartDistance);
        RecordingCar = Row;
        Box(EColor::Steel, Car + FVector(-6,0,-24), {174,132,30});
        Form(EForm::Sphere, EColor::Coral, Car + FVector(24,0,3), {161,154,84});
        Form(EForm::Sphere, EColor::Cream, Car + FVector(43,0,13), {137,151,32});
        for (double Side : {-1.0, 1.0})
        {
            Form(EForm::Sphere, EColor::Coral, Car + FVector(-29, Side * 60, 23), {131,51,69});
            Form(EForm::Sphere, EColor::Steel, Car + FVector(-45, Side * 34, 65), {39,58,102}, FRotator(8,0,0));
            Beam(EColor::Gold, Car + FVector(37,Side*57,25), Car + FVector(37,Side*57,65), 9);
            for (double Axle : {-56.0, 55.0})
            {
                const FVector Wheel = Car + FVector(Axle, Side * 65, -46);
                Form(EForm::Cylinder, EColor::Steel, Wheel, {35,35,16}, FRotator(0,0,90));
                Form(EForm::Cylinder, EColor::Gold, Wheel + FVector(0,Side*9,0), {13,13,4}, FRotator(0,0,90));
            }
        }
        Beam(EColor::Steel, Car + FVector(37,-57,65), Car + FVector(37,57,65), 13);
    }
    RecordingCar = INDEX_NONE;
    for (int32 Index = 0; Index < 11; ++Index)
    {
        const double X = -610 + Index * 116;
        for (double Side : {-1.0, 1.0})
        {
            const FVector Edge = Station + FVector(X,Side * 150,25);
            Box(EColor::Gold, Edge, {62,18,4});
        }
    }
    for (double X : {-440.0, 0.0, 440.0})
    {
        Disk(EColor::Steel, Station + FVector(X,0,416), 44, 22);
        Form(EForm::Sphere, EColor::IvoryLight, Station + FVector(X,0,397), {57,57,25});
    }
    for (int32 Index = 28; Index < 83; Index += 2)
    {
        Form(EForm::Sphere, EColor::Glow, Rail[Index] + FVector(0,0,143), {31, 31, 31}, FRotator::ZeroRotator, true);
    }
    Sign(Station + FVector(-660, -190, 282), TEXT("过山车"));
    Views[1] = {Station + FVector(-730, -228, 181), Station + FVector(475, 28, 140)};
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
    return FTransform(FMath::Lerp(Incoming.GetSafeNormal(), Outgoing.GetSafeNormal(), Alpha).Rotation(), Point);
}

void AOutdoorParkMode::UpdateCoaster(float DeltaSeconds)
{
    if (!bCoasterActive)
    {
        return;
    }
    const FCoasterCar& Lead = CoasterCars[UE_ARRAY_COUNT(CoasterCars) - 1];
    const double Length = CoasterDistances.Last();
    const FTransform Current = SampleCoaster(Lead.StartDistance + CoasterDistance);
    const double Launch = FMath::SmoothStep(0.0, 640.0, CoasterDistance);
    const double Braking = FMath::SmoothStep(0.0, 1250.0, Length - CoasterDistance);
    const double Downhill = FMath::Clamp(-Current.GetRotation().GetForwardVector().Z, 0.0, 1.0);
    const double Speed = FMath::Lerp(210.0, 600.0 + 820.0 * Downhill, Launch * Braking);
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

    TSet<UInstancedStaticMeshComponent*> Changed;
    for (const FCoasterCar& Car : CoasterCars)
    {
        const FTransform Frame = SampleCoaster(Car.StartDistance + CoasterDistance);
        for (const FRidePart& Part : Car.Parts)
        {
            Part.Mesh->UpdateInstanceTransform(Part.Instance, Part.Rest.GetRelativeTransform(Car.RestFrame) * Frame,
                false, false, true);
            Changed.Add(Part.Mesh);
        }
    }
    for (UInstancedStaticMeshComponent* Mesh : Changed)
    {
        Mesh->MarkRenderStateDirty();
    }

    const FTransform Seat = SampleCoaster(Lead.StartDistance + CoasterDistance);
    const FVector Eye = Seat.TransformPosition(FVector(43, 0, 222));
    const FRotator RailHeading = Seat.Rotator();
    const FRotator Heading(bWasXR ? 0 : FMath::Clamp(RailHeading.Pitch, -12.0, 12.0), RailHeading.Yaw, 0);
    ViewCamera->SetActorLocationAndRotation(Eye - FVector(0, 0, bWasXR ? 155 : 0), Heading);
    if (RideHint && ReturnLabel)
    {
        const FRotator Facing(0, Heading.Yaw + 180, 0);
        RideHint->SetWorldLocationAndRotation(Eye + Heading.RotateVector(FVector(217, -45, -57)), Facing);
        ReturnLabel->SetWorldLocationAndRotation(Eye + Heading.RotateVector(FVector(217, 51, -57)), Facing);
    }
}

void AOutdoorParkMode::StopCoaster()
{
    if (!bCoasterActive)
    {
        return;
    }
    TSet<UInstancedStaticMeshComponent*> Changed;
    for (const FCoasterCar& Car : CoasterCars)
    {
        for (const FRidePart& Part : Car.Parts)
        {
            Part.Mesh->UpdateInstanceTransform(Part.Instance, Part.Rest, false, false, true);
            Changed.Add(Part.Mesh);
        }
    }
    for (UInstancedStaticMeshComponent* Mesh : Changed)
    {
        Mesh->MarkRenderStateDirty();
    }
    bCoasterActive = false;
    CoasterDistance = 0;
}

void AOutdoorParkMode::BuildFerrisWheel(FVector C)
{
    const FVector Hub = C + FVector(0,0,2120);
    constexpr double Radius = 1740;
    Pavilion(C + FVector(-710,0,0), {450, 1930}, 390, EColor::Coral);
    for (double Side : {-1.0, 1.0})
    {
        Beam(EColor::Cream, C + FVector(-380, Side * 735, 0), Hub + FVector(-150, 0, 0), 63);
        Beam(EColor::Cream, C + FVector(380, Side * 735, 0), Hub + FVector(150, 0, 0), 63);
        Hoop(EColor::Cream, Hub + FVector(Side * 96,0,0), FVector::RightVector, FVector::UpVector, Radius, 19, 64);
        Hoop(EColor::Gold, Hub + FVector(Side * 101,0,0), FVector::RightVector, FVector::UpVector, Radius - 46, 9, 64);
    }
    Form(EForm::Sphere, EColor::Coral, Hub, {370, 370, 370});
    const EColor Cabins[] = {EColor::Teal, EColor::Coral, EColor::Gold, EColor::Blue};
    for (int32 Index = 0; Index < 8; ++Index)
    {
        const double A = UE_DOUBLE_TWO_PI * Index / 8.0;
        const FVector Hanger = Hub + FVector(0, Radius * FMath::Cos(A), Radius * FMath::Sin(A));
        for (double Side : {-1.0, 1.0})
        {
            Beam(EColor::Steel, Hub + FVector(Side * 136,0,0), Hanger + FVector(Side * 96,0,0), 12);
        }
        Beam(EColor::Steel, Hanger, Hanger - FVector(0,0,94), 17);
        const FVector Cabin = Hanger - FVector(0,0,225);
        Form(EForm::Sphere, Cabins[Index % 4], Cabin - FVector(0,0,44), {187, 199, 106});
        Form(EForm::Sphere, Cabins[Index % 4], Cabin + FVector(0,0,100), {187, 199, 68});
        Box(EColor::Cream, Cabin - FVector(0,0,40), {162, 179, 15});
        Box(EColor::Teal, Cabin + FVector(37,0,-12), {66,169,23});
        Beam(EColor::Steel, Cabin + FVector(-84,-82,-7), Cabin + FVector(-84,82,-7), 7);
        for (double X : {-1.0, 1.0})
        {
            for (double Y : {-1.0, 1.0})
            {
                Beam(EColor::Cream, Cabin + FVector(78 * X, 82 * Y, -35), Cabin + FVector(78 * X, 82 * Y, 100), 11);
            }
        }
    }
    ConstellationNodes = {C + FVector(-2460, -1520, 3100), C + FVector(-2590, -570, 3550),
        C + FVector(-2850, 520, 3060)};
    for (const FVector& Point : ConstellationNodes)
    {
        Form(EForm::Sphere, EColor::Glow, Point, {67,67,67}, FRotator::ZeroRotator, true);
    }
    for (int32 Step = 0; Step < 48; ++Step)
    {
        const double A = UE_DOUBLE_TWO_PI * Step / 48.0;
        Form(EForm::Sphere, EColor::IvoryLight, Hub + FVector(-108, Radius * FMath::Cos(A), Radius * FMath::Sin(A)), {23,27,27});
    }
    Views[2] = {Hub + FVector(0,0,Radius - 185), FVector(-2450, 1800, 1540)};
}

void AOutdoorParkMode::BuildLogFlume(FVector C)
{
    const FVector Rock = C + FVector(720,480,0);
    Disk(EColor::Cream, C + FVector(-710,-190,40), 1250, 95);
    Disk(EColor::Water, C + FVector(-710,-190,92), 1160, 14);
    Pavilion(C + FVector(-1540,700,0), {970,540}, 340, EColor::Coral);
    for (int32 Index = 0; Index < 19; ++Index)
    {
        const double A = Index * 2.396;
        const FVector Offset = XY(A, 170 + Index * 26);
        Form(EForm::Sphere, Index % 3 == 0 ? EColor::Wood : EColor::Sand,
            Rock + Offset + FVector(0,0,225 + FMath::Abs(FMath::Sin(A)) * 380),
            {380, 370, 400 + FMath::Abs(FMath::Cos(A)) * 525});
    }
    FVector RampA = Rock + FVector(-110, -390, 815);
    FVector RampB = C + FVector(-650, -340, 106);
    const FVector Delta = RampB - RampA;
    Box(EColor::Water, (RampA + RampB) / 2, {Delta.Size(), 183, 22}, Delta.Rotation());
    for (double Side : {-1.0,1.0})
    {
        Beam(EColor::Wood, RampA + FVector(0, Side * 108,32), RampB + FVector(0, Side * 108,32), 29);
    }
    const FVector Boat = RampB - FVector(235, 0, -23);
    Form(EForm::Sphere, EColor::Wood, Boat, {337, 115, 88});
    for (int32 Seat = 0; Seat < 3; ++Seat)
    {
        Box(EColor::Coral, Boat + FVector(Seat * 76 - 65,0,45), {28,84,45});
    }
    Fence(C + FVector(-1970,-1300,0), C + FVector(-1970,620,0));
    for (int32 Index = 0; Index < 46; ++Index)
    {
        const double A = UE_DOUBLE_PI * Index / 45.0;
        Form(EForm::Sphere, EColor::Glow, Boat + FVector(-250, FMath::Cos(A) * 420, 390 * FMath::Sin(A)),
            {43, 43, 32}, FRotator::ZeroRotator, true);
    }
    Views[3] = {C + FVector(-2530, -790, 174), C + FVector(150, 155, 420)};
}

void AOutdoorParkMode::BuildBumperCars(FVector C)
{
    Box(EColor::Paving, C + FVector(0,0,10), {2120,2670,20});
    Pavilion(C, {1500, 2400}, 515, EColor::Coral);
    Box(EColor::Steel, C + FVector(0,0,28), {1390,2260,17});
    for (double Side : {-1.0,1.0})
    {
        Fence(C + FVector(-760, 1195 * Side, 23), C + FVector(760,1195 * Side, 23));
        for (int32 Index = 0; Index < 10; ++Index)
        {
            const double Y = -1100 + Index * 245;
            Beam(EColor::Steel, C + FVector(-730,Y,492), C + FVector(730,Y,492), 6);
        }
    }
    for (int32 Index = 0; Index < 7; ++Index)
    {
        const double A = (Index + 0.3) * UE_DOUBLE_TWO_PI / 7;
        const FVector Car = C + XY(A, 545) * FVector(0.82, 1.72, 1) + FVector(0,0,78);
        const FRotator Rotation(0, FMath::RadiansToDegrees(A) + 65, 0);
        PlaceSceneryProp(ParkRoot, TEXT("/Game/RealScenery/BumperCar/BumperCar/StaticMeshes/BumperCar"),
            Car - FVector(0,0,41), Rotation.Yaw, 1.0f);
        Beam(EColor::Steel, Car - Rotation.Vector() * 61, Car - Rotation.Vector() * 61 + FVector(0,0,417), 5);
    }
    for (int32 Index = 0; Index < 20; ++Index)
    {
        const FVector Point = C + XY(Index * 0.15, 540) + FVector(0,0,44);
        Form(EForm::Sphere, EColor::Glow, Point, {47,47,15}, FRotator::ZeroRotator, true);
    }
    Views[4] = {C + FVector(-1150, -320, 172), C + FVector(140,75,178)};
}

void AOutdoorParkMode::BuildCarousel(FVector C)
{
    Disk(EColor::Cream, C + FVector(0,0,37), 865, 70);
    Disk(EColor::Wood, C + FVector(0,0,91), 750, 41);
    Disk(EColor::Coral, C + FVector(0,0,370), 183, 558);
    Disk(EColor::Gold, C + FVector(0,0,658), 775, 62);
    // A sewn canopy sags between the ribs and ends in a scalloped valance.
    auto* Canopy = NewObject<UProceduralMeshComponent>(this);
    Canopy->SetupAttachment(ParkRoot);
    Canopy->SetRelativeLocation(C);
    Canopy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    const double Radius[] = {22, 140, 360, 590, 790, 795};
    const double Height[] = {976, 885, 786, 718, 682, 650};
    const FColor CanvasColors[] = {FColor(185,61,55), FColor(241,209,151)};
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
                        Faces.Append({I-10,I-9,I,I-10,I,I-1});
                    }
                }
            }
        }
        Canopy->CreateMeshSection_LinearColor(Stripe, Points, Faces, Normals, UV, {}, {}, false);
        auto* Canvas = UMaterialInstanceDynamic::Create(Surface, Canopy);
        Canvas->SetVectorParameterValue(TEXT("Tint"), FLinearColor(CanvasColors[Stripe]));
        Canvas->SetScalarParameterValue(TEXT("Roughness"), 0.88f);
        Canopy->SetMaterial(Stripe, Canvas);
    }
    Canopy->RegisterComponent();
    Form(EForm::Sphere, EColor::Gold, C + FVector(0,0,1002), {104, 104, 104});
    Hoop(EColor::Cream, C + FVector(0,0,638), FVector::ForwardVector, FVector::RightVector, 779, 32);
    CarouselDrive = NewObject<USceneComponent>(this);
    CarouselDrive->SetupAttachment(ParkRoot);
    CarouselDrive->SetRelativeLocation(C);
    CarouselDrive->RegisterComponent();
    for (int32 Index = 0; Index < 12; ++Index)
    {
        const double A = Index * UE_DOUBLE_TWO_PI / 12;
        const FVector Foot = C + XY(A, Index % 2 ? 480 : 610);
        const FRotator Along(0, FMath::RadiansToDegrees(A) + 90, 0);
        bRecordingCarousel = true;
        Beam(EColor::Gold, Foot + FVector(0,0,117), Foot + FVector(0,0,628), 13);
        PlaceSceneryProp(CarouselDrive, TEXT("/Game/RealScenery/CarouselHorse/CarouselHorse/StaticMeshes/CarouselHorse"),
            Foot - C + FVector(0,0,132), Along.Yaw - 90, 1.0f);
        const EColor Tack = Index % 2 ? EColor::Teal : EColor::Coral;
        bRecordingCarousel = false;
        const FVector Fascia = C + XY(A, 776) + FVector(0, 0, 649);
        const FRotator Face(0, FMath::RadiansToDegrees(A), 0);
        Box(Tack, Fascia, {17, 260, 42}, Face);
        Form(EForm::Sphere, EColor::Gold, Fascia + Face.Vector() * 12, {12, 62, 31}, Face);
        Beam(EColor::Cream, C + XY(A, 776) + FVector(0, 0, 686),
            C + XY(A, 52) + FVector(0, 0, 969), 10);
        const FVector Lamp = C + XY(A, 758) + FVector(0,0,666);
        Form(EForm::Sphere, EColor::Gold, Lamp, {53,53,46});
        Form(EForm::Sphere, EColor::Glow, C + XY(A, 910 + Index * 9) + FVector(0,0,750 + Index * 43),
            {38,38,38}, FRotator::ZeroRotator, true);
    }
    Views[5] = {C + FVector(-1420, -300, 177), C + FVector(10,0,490)};
}

void AOutdoorParkMode::BuildSwingRide(FVector C)
{
    Disk(EColor::Cream, C + FVector(0,0,36), 1290, 70);
    Disk(EColor::Sand, C + FVector(0,0,74), 1210, 19);
    Disk(EColor::Coral, C + FVector(0,0,605), 136, 1110);
    Disk(EColor::Teal, C + FVector(0,0,1140), 725, 99);
    Form(EForm::Cone, EColor::Cream, C + FVector(0,0,1255), {1430,1430,210});
    Hoop(EColor::Gold, C + FVector(0,0,1106), FVector::ForwardVector, FVector::RightVector, 710, 20);
    for (int32 Index = 0; Index < 16; ++Index)
    {
        const double A = Index * UE_DOUBLE_TWO_PI / 16;
        const FVector Top = C + XY(A, 688) + FVector(0,0,1090);
        const FVector Seat = C + XY(A - 0.17, 1120) + FVector(0,0,420);
        const FRotator Along(0, FMath::RadiansToDegrees(A) - 9, 0);
        const FVector Edge = Along.Vector() * 33;
        Beam(EColor::Steel, Top + Edge * 0.45, Seat + Edge, 6);
        Beam(EColor::Steel, Top - Edge * 0.45, Seat - Edge, 6);
        Box(Index % 2 ? EColor::Coral : EColor::Teal, Seat, {81,63,19}, Along);
        Box(EColor::Cream, Seat + Edge + FVector(0,0,33), {10,62,71}, Along);
    }
    for (int32 Index = 0; Index < 26; ++Index)
    {
        const double A = Index * 0.14;
        Form(EForm::Sphere, EColor::Glow, C + XY(A, 1530) + FVector(0,0,470 + Index * 20), {37,37,37},
            FRotator::ZeroRotator, true);
    }
    Views[6] = {C + FVector(-1740,-250,184), C + FVector(0,0,600)};
}

void AOutdoorParkMode::BuildSwingForecourt(FVector Origin, double HalfWidth)
{
    // Visitors enter from negative X. Keep the queue, exit and booth
    // outside the moving assembly so each can be read from the approach.
    Box(EColor::Cream, Origin + FVector(-245,0,7), {512, 2*HalfWidth, 21});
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
    Box(EColor::Cream, Booth + FVector(0,0,124), {202,219,238});
    Box(EColor::Teal, Booth + FVector(0,0,248), {235,259,25});
    Box(EColor::Steel, Booth + FVector(-103,0,169), {9,166,83});
    Box(EColor::Water, Booth + FVector(-108,0,172), {8,145,72});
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
            Box(EColor::Cream, C + Foot - FVector(0,0,53), {190,210,106});
            Box(EColor::Steel, C + Foot, {106,120,16});
            Beam(EColor::Teal, C + Foot, C + FVector(X,0,Axle), 73);
        }
        Beam(EColor::Teal, C + FVector(X,-430,622), C + FVector(X,430,622), 46);
    }
    Beam(EColor::Teal, C + FVector(-305,0,Axle), C + FVector(305,0,Axle), 105);
    Form(EForm::Cylinder, EColor::Gold, C + FVector(-65,0,Axle), {179,179,165}, FRotator(90,0,0));
    constexpr double HalfHull = 697;
    for (double Side : {-1.0, 1.0})
    {
        Box(EColor::Cream, C + FVector(Side*330,0,126), {377,1130,126});
        for (int32 Step = 0; Step < 7; ++Step)
        {
            Box(EColor::Cream, C + FVector(Side * (547 + Step * 25), 0, 112 - Step * 15), {28,277,32});
        }
        Fence(C + FVector(Side*498,-890,20), C + FVector(Side*498,-180,20));
        Fence(C + FVector(Side*498,180,20), C + FVector(Side*498,890,20));
    }
    for (double Y : {-905.0,905.0})
    {
        Fence(C + FVector(-522,Y,20), C + FVector(522,Y,20));
    }
    constexpr int32 HullLengthSteps = 32;
    constexpr int32 HullCrossSteps = 12;
    TArray<FVector> HullVertices, HullNormals;
    TArray<int32> HullTriangles;
    TArray<FVector2D> HullUV;
    SwingRides[0].Pivot = C + FVector(0,0,Axle);
    SwingRides[0].SeatEye = C + FVector(-56, 48, 319);
    RecordingSwing = 0;
    for (double Side : {-1.0, 1.0})
    {
        Beam(EColor::Gold, C + FVector(0,0,Axle-60), C + FVector(0,Side*470,266), 61);
    }
    for (int32 Station = 0; Station <= HullLengthSteps; ++Station)
    {
        const double U = double(Station) / HullLengthSteps;
        const double T = 2.0 * U - 1.0;
        const double Y = T * HalfHull;
        const double Breadth = 197.0 * FMath::Sqrt(FMath::Max(0.0001, 1.0 - T*T));
        const double Height = 84 + T*T * 155;
        for (int32 Perimeter = 0; Perimeter <= HullCrossSteps; ++Perimeter)
        {
            const double V = double(Perimeter) / HullCrossSteps;
            HullVertices.Add(C + FVector(Breadth * FMath::Cos(UE_DOUBLE_PI * V), Y,
                Height + 91 * (1.0 - FMath::Sin(UE_DOUBLE_PI * V))));
            HullNormals.Add(FVector(FMath::Cos(UE_DOUBLE_PI * V), 0.65 * T, -FMath::Sin(UE_DOUBLE_PI * V)).GetSafeNormal());
            HullUV.Add({U * 3, V});
            if (Station && Perimeter)
            {
                const int32 D = HullVertices.Num() - 1;
                const int32 B = D - HullCrossSteps - 1;
                HullTriangles.Append({B-1, D, B, B-1, D-1, D});
            }
        }
        if (Station)
        {
            const int32 End = HullVertices.Num() - 1;
            const int32 Stride = HullCrossSteps + 1;
            Beam(EColor::Gold, HullVertices[End - Stride], HullVertices[End], 8);
            Beam(EColor::Gold, HullVertices[End - Stride - HullCrossSteps], HullVertices[End - HullCrossSteps], 8);
        }
    }
    auto* Hull = NewObject<UProceduralMeshComponent>(this);
    Hull->SetupAttachment(ParkRoot);
    Hull->CreateMeshSection_LinearColor(0, HullVertices, HullTriangles, HullNormals, HullUV, {}, {}, false);
    if (OakSurface)
    {
        auto* Varnish = UMaterialInstanceDynamic::Create(OakSurface, Hull);
        Varnish->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.64f, 0.25f, 0.13f));
        Hull->SetMaterial(0, Varnish);
    }
    Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Hull->RegisterComponent();
    PirateHull = Hull;
    for (int32 Row = -4; Row <= 4; ++Row)
    {
        const double Y = Row * 104.0;
        const double Rise = 62.0 * FMath::Square(Y / 450);
        Box(EColor::Coral, C + FVector(0,Y,186+Rise), {295,60,27});
        Box(EColor::Wood, C + FVector(0,Y+26,221+Rise), {295,16,68});
        Beam(EColor::Steel, C + FVector(-148,Y-21,237+Rise), C + FVector(148,Y-21,237+Rise), 8);
    }
    RecordingSwing = INDEX_NONE;
    BuildSwingForecourt(C + FVector(-590,0,0), 710);
    Pavilion(C + FVector(-632,-770,0), {520,370}, 258, EColor::Teal);
    Sign(C + FVector(-753,-735,222), TEXT("海盗船"));
    Views[7] = {C + FVector(-2110, -38, 171), C + FVector(0, 0, 694)};
}

void AOutdoorParkMode::BuildGiantPendulum(FVector C)
{
    const FVector Pivot = C + FVector(0,0,2150);
    for (double X : {-363.0, 363.0})
    {
        for (double Side : {-1.0, 1.0})
        {
            const FVector Foot = C + FVector(X,Side * 1030,85);
            Box(EColor::Cream, Foot - FVector(0,0,40), {245,261,80});
            Box(EColor::Steel, Foot, {141,151,17});
            Beam(EColor::Teal, Foot, Pivot + FVector(X,0,0), 98);
        }
        Beam(EColor::Teal, C + FVector(X,-587,970), C + FVector(X,587,970), 54);
    }
    Beam(EColor::Steel, Pivot + FVector(-415,0,0), Pivot + FVector(415,0,0), 215);
    Form(EForm::Cylinder, EColor::Gold, Pivot + FVector(-180,0,0), {304,304,259}, FRotator(90,0,0));
    const FRotator Swing = FRotator::ZeroRotator;
    const FVector ArmEnd = Pivot + Swing.RotateVector({0,0,-1720});
    SwingRides[1].Pivot = Pivot;
    SwingRides[1].SeatEye = ArmEnd + FVector(-348,0,69);
    RecordingSwing = 1;
    Beam(EColor::Gold, Pivot, ArmEnd, 105);
    SwingRides[1].GondolaCenter = ArmEnd;
    SwingRides[1].FirstGondolaPart = SwingRides[1].Parts.Num();
    Form(EForm::Cylinder, EColor::Coral, ArmEnd, {836,836,111}, Swing);
    Form(EForm::Cylinder, EColor::Steel, ArmEnd + Swing.RotateVector({0,0,-45}), {683,683,49}, Swing);
    for (int32 Index = 0; Index < 24; ++Index)
    {
        const double A = Index * UE_DOUBLE_TWO_PI / 24;
        const FVector Offset = XY(A,356);
        const FQuat Facing = Swing.Quaternion() * FRotator(0, FMath::RadiansToDegrees(A), 0).Quaternion();
        const FVector Seat = ArmEnd + Swing.RotateVector(Offset);
        Box(EColor::Steel, Seat - Facing.GetUpVector() * 38, {99,61,29}, Facing.Rotator());
        Box(EColor::Coral, Seat - Facing.GetForwardVector() * 40, {25,59,96}, Facing.Rotator());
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
    Box(EColor::Cream, C + FVector(0,0,57), {731,1325,117});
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
    Disk(EColor::Cream, C + FVector(0,0,48), 780, 90);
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
    bRecordingTower = true;
    const FVector Gondola = C + FVector(0,0,135);
    Disk(EColor::Coral, Gondola, 380, 73);
    Disk(EColor::Gold, Gondola + FVector(0,0,53), 352, 26);
    for (int32 Index = 0; Index < 12; ++Index)
    {
        const double A = UE_DOUBLE_TWO_PI * Index / 12;
        const FVector Seat = Gondola + XY(A, 295) + FVector(0,0,76);
        const FRotator Facing(0, FMath::RadiansToDegrees(A), 0);
        Box(EColor::Steel, Seat, {103,96,41}, Facing);
        Box(EColor::Teal, Seat - Facing.Vector() * 37 + FVector(0,0,51), {25,81,100}, Facing);
        for (double Side : {-1.0, 1.0})
        {
            const FVector Shoulder = Seat + Facing.RotateVector(FVector(-25, Side * 28, 74));
            Beam(EColor::Gold, Shoulder, Shoulder + Facing.Vector() * 43 - FVector(0, 0, 48), 7);
        }
    }
    bRecordingTower = false;
    for (int32 Index = 0; Index < 12; ++Index)
    {
        const double A = UE_DOUBLE_TWO_PI * Index / 12;
        Form(EForm::Sphere, EColor::Glow, C + XY(A + Index * 0.19, 722) + FVector(0,0,380+Index*176),
            {46,46,76}, FRotator::ZeroRotator, true);
    }
    Fence(C + FVector(-800, -750, 0), C + FVector(-800, 750, 0));
    // Covered switchback and a clear boarding aisle beside the tower.
    const FVector Queue = C + FVector(-950, 620, 0);
    Pavilion(Queue, {620, 520}, 250, EColor::Teal);
    for (int32 Lane = 0; Lane < 4; ++Lane)
    {
        const FVector Start = Queue + FVector(-245 + (Lane % 2) * 85, -180 + Lane * 120, 24);
        Fence(Start, Start + FVector(405, 0, 0), 94);
    }
    Views[9] = {C + FVector(-2660,-390,181), C + FVector(0,0,1450)};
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

void AOutdoorParkMode::UpdateCarousel(float DeltaSeconds)
{
    if (CarouselTime < 0)
    {
        return;
    }
    CarouselTime += DeltaSeconds;
    CarouselDrive->SetRelativeRotation(FRotator(0, 360 * FMath::SmoothStep(0.0, 12.0, CarouselTime), 0));
    if (CarouselTime >= 12)
    {
        CarouselTime = -1;
        if (RideHint)
        {
            RideHint->SetText(FText::FromString(TEXT("再来一次")));
        }
    }
}
