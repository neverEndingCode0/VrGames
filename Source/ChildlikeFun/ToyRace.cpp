#include "ToyScene.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Font.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

#if PLATFORM_ANDROID
#include "OpenXRBlueprintFunctionLibrary.h"
#endif

namespace
{
const FVector RaceCenter(940.0, 1780.0, 0.0);
constexpr double TrackHalfWidth = 49.0;
constexpr int32 RaceSamplesPerCorner = 16;
constexpr int32 RaceGateCount = 4;
}

FVector UChildlikeToyScene::GetRaceView()
{
    return RaceCenter + FVector(-750, -150, 503);
}

FVector UChildlikeToyScene::GetRaceCenter()
{
    return RaceCenter;
}

void UChildlikeToyScene::BuildRaceCourse()
{
    RaceRoot = Pivot(FVector::ZeroVector, SceneRoot);
    const FVector2D Corners[] = {{-421,-223},{-419,196},{-246,317},{66,318},
        {302,270},{429,108},{258,-58},{157,11},{62,-119},{-73,-106},{-190,-292}};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Corners); ++Index)
    {
        const int32 Total = UE_ARRAY_COUNT(Corners);
        const FVector2D& A = Corners[Index];
        const FVector2D& B = Corners[(Index + 1) % Total];
        const FVector2D TangentA = (B - Corners[(Index + Total - 1) % Total]) * 0.46;
        const FVector2D TangentB = (Corners[(Index + 2) % Total] - A) * 0.46;
        for (int32 Sample = 0; Sample < RaceSamplesPerCorner; ++Sample)
        {
            const FVector2D Point = FMath::CubicInterp(A, TangentA, B, TangentB, double(Sample) / RaceSamplesPerCorner);
            RaceCenterline.Add(RaceCenter + FVector(Point.X, Point.Y, 0));
        }
    }

    UMaterialInterface* Turf = Surface(FColor(64, 102, 84), 0.98f);
    UMaterialInterface* Asphalt = Surface(FColor(47, 57, 61), 0.94f);
    if (auto* Texture = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/ParkGround/M_Asphalt.M_Asphalt")))
    {
        auto* FinishMaterial = Finish(Texture,FColor(135,146,148),.89f);
        FinishMaterial->SetScalarParameterValue(TEXT("Tiling"),1.0f/92.0f);
        Asphalt = FinishMaterial;
    }
    UMaterialInterface* PaintRed = Surface(FColor(207, 61, 47), 0.61f);
    UMaterialInterface* PaintWhite = Surface(FColor(240, 232, 211), 0.70f);
    UMaterialInterface* Rail = Surface(FColor(54, 90, 103), 0.61f);
    UMaterialInterface* Wood = Surface(FColor(147, 100, 66), 0.85f, 0.0f, true);
    UMaterialInterface* Amber = Surface(FColor(247, 178, 68), 0.41f);
    UMaterialInterface* Rubber = Surface(FColor(28, 35, 39), 0.87f);
    UMaterialInterface* Concrete = Surface(FColor(136, 143, 140), 0.91f);
    UMaterialInterface* Plaster = Surface(FColor(220, 218, 205), 0.94f);
    UMaterialInterface* Window = Surface(FColor(101, 160, 169), 0.46f);

    Box(RaceRoot, RaceCenter + FVector(-53, 0, -76), FVector(1740, 1430, 22), Concrete);
    Box(RaceRoot, RaceCenter + FVector(739, 0, 202), FVector(16, 1425, 570), Plaster);
    Box(RaceRoot, RaceCenter + FVector(739, 0, -8), FVector(18, 1427, 119), Rail);
    for (double Side : {-1.0, 1.0})
    {
        Box(RaceRoot, RaceCenter + FVector(-48, 708 * Side, 202), FVector(1580, 16, 570), Plaster);
        Box(RaceRoot, RaceCenter + FVector(-48, 699 * Side, -8), FVector(1582, 5, 119), Rail);
    }
    for (int32 WindowIndex = 0; WindowIndex < 5; ++WindowIndex)
    {
        const double Y = (WindowIndex - 2) * 225.0;
        Box(RaceRoot, RaceCenter + FVector(729, Y, 251), FVector(9, 194, 140), Rail);
        for (double Wing : {-1.0, 1.0})
        {
            Box(RaceRoot, RaceCenter + FVector(723, Y + Wing * 46.5, 251), FVector(4, 88, 127), Window);
        }
    }
    for (int32 Tier = 0; Tier < 3; ++Tier)
    {
        const double X = 507.0 + Tier * 27.0;
        const double SeatHeight = 22.0 + Tier * 18.0;
        Box(RaceRoot, RaceCenter + FVector(X, 33, SeatHeight - 27), FVector(25, 626, 48), Rail);
        Box(RaceRoot, RaceCenter + FVector(X, 33, SeatHeight), FVector(27, 628, 4.5),
            Tier == 1 ? PaintWhite : PaintRed);
        for (double End : {-1.0, 1.0})
        {
            Box(RaceRoot, RaceCenter + FVector(X, 33 + 319 * End, SeatHeight - 12), FVector(24, 10, 42), Rubber);
        }
    }
    auto* Arena = Box(RaceRoot, RaceCenter - FVector(0, 0, 4.0), FVector(1210, 944, 8.0), Turf, true);
    SetContactMaterial(Arena, 0.88f, 0.11f);
    RaceSolids.Add(Arena);
    Box(RaceRoot, RaceCenter - FVector(0, 0, 36), FVector(1234, 969, 62), Wood);

    const int32 PointCount = RaceCenterline.Num();
    const auto RightAt = [&](int32 Index)
    {
        const FVector Forward = (RaceCenterline[(Index + 1) % PointCount]
            - RaceCenterline[(Index + PointCount - 1) % PointCount]).GetSafeNormal2D();
        return FVector::CrossProduct(FVector::UpVector, Forward);
    };
    const auto Ribbon = [&](double Inner, double Outer, double Height, int32 Stripe, UMaterialInterface* Material)
    {
        TArray<FVector> Vertices, Normals;
        TArray<int32> Triangles;
        TArray<FVector2D> UVs;
        for (int32 Index = 0; Index < PointCount; ++Index)
        {
            if (Stripe != INDEX_NONE && (Index / 2) % 2 != Stripe)
            {
                continue;
            }
            const int32 Next = (Index + 1) % PointCount;
            const FVector Lift(0, 0, Height);
            const int32 Base = Vertices.Num();
            Vertices.Append({RaceCenterline[Index] + RightAt(Index) * Inner + Lift,
                RaceCenterline[Index] + RightAt(Index) * Outer + Lift,
                RaceCenterline[Next] + RightAt(Next) * Inner + Lift,
                RaceCenterline[Next] + RightAt(Next) * Outer + Lift});
            Normals.Append({FVector::UpVector, FVector::UpVector, FVector::UpVector, FVector::UpVector});
            UVs.Append({{0, 0}, {1, 0}, {0, 1}, {1, 1}});
            Triangles.Append({Base, Base + 1, Base + 2, Base + 1, Base + 3, Base + 2});
        }
        auto* Mesh = NewObject<UProceduralMeshComponent>(GetOwner());
        Mesh->SetupAttachment(RaceRoot);
        Mesh->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, {}, {}, false);
        Mesh->SetMaterial(0, Material);
        Mesh->SetCastShadow(false);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->RegisterComponent();
    };
    Ribbon(-TrackHalfWidth, TrackHalfWidth, 0.12, INDEX_NONE, Asphalt);
    for (double Side : {-1.0, 1.0})
    {
        const double Inner = FMath::Min(Side * TrackHalfWidth, Side * (TrackHalfWidth + 9.0));
        const double Outer = FMath::Max(Side * TrackHalfWidth, Side * (TrackHalfWidth + 9.0));
        Ribbon(Inner, Outer, 0.26, 0, PaintRed);
        Ribbon(Inner, Outer, 0.26, 1, PaintWhite);
        for (int32 Index = 0; Index < PointCount; Index += 4)
        {
            if (Side < 0.0 && (Index == 4 || Index == 8))
            {
                continue;
            }
            const int32 Next = (Index + 4) % PointCount;
            const FVector A = RaceCenterline[Index] + RightAt(Index) * (TrackHalfWidth + 15.0) * Side;
            const FVector B = RaceCenterline[Next] + RightAt(Next) * (TrackHalfWidth + 15.0) * Side;
            auto* Barrier = Box(RaceRoot, (A + B) * 0.5 + FVector(0, 0, 2.8),
                FVector(FVector::Dist2D(A, B) + 1.8, 3.8, 5.6), Rail, true);
            Barrier->SetRelativeRotation((B - A).Rotation());
            SetContactMaterial(Barrier, 0.28f, 0.06f);
            RaceSolids.Add(Barrier);
        }
    }

    const FVector Start = RaceCenterline[0];
    const FVector Across = RightAt(0);
    const FRotator LineFacing = (RaceCenterline[1] - Start).Rotation();
    for (int32 Row = 0; Row < 2; ++Row)
    {
        for (int32 Column = 0; Column < 14; ++Column)
        {
            const FVector Location = Start + Across * ((Column - 6.5) * 6.8)
                + LineFacing.Vector() * (Row * 4.5) + FVector(0, 0, 0.31);
            Box(RaceRoot, Location, FVector(4.4, 6.8, 0.03),
                (Column + Row) % 2 ? Asphalt : PaintWhite)->SetRelativeRotation(LineFacing);
        }
    }

    auto* Marker = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/InterfaceSurface.InterfaceSurface"));
    RaceGateWaiting = Surface(FColor(83,110,108),.61f);
    RaceGateActive = Finish(Marker ? Marker : Paint.Get(),FColor(255,199,75),.63f);
    RaceGatePassed = Finish(Marker ? Marker : Paint.Get(),FColor(104,214,159),.63f);
    for (int32 Sector = 0; Sector < RaceGateCount; ++Sector)
    {
        const int32 Point = Sector*PointCount/RaceGateCount;
        const FVector Center = RaceCenterline[Point];
        const FRotator Facing = (RaceCenterline[(Point+1)%PointCount]-Center).Rotation();
        const FVector Lateral = FVector::CrossProduct(FVector::UpVector,Facing.Vector());
        for (double Side : {-1.0,1.0})
        {
            const FVector Base = Center+Lateral*(Side*(TrackHalfWidth+21.0));
            Cylinder(RaceRoot,Base+FVector(0,0,2.0),6.5f,4.0f,Rubber);
            Box(RaceRoot,Base+FVector(0,0,10.4),{8,8,17},Rail)->SetRelativeRotation(Facing);
            auto* Lamp = Box(RaceRoot,Base+FVector(0,0,20.6),{8.5,8.5,5.3},RaceGateWaiting);
            Lamp->SetRelativeRotation(Facing);
            Lamp->SetCastShadow(false);
            RaceGateLights.Add(Lamp);
            if (Sector != 0)
            {
                auto* Stripe = Box(RaceRoot,Center+Lateral*(Side*(TrackHalfWidth-4.0))+FVector(0,0,.41),
                    {2.3,8,.09},PaintWhite);
                Stripe->SetRelativeRotation(Facing);
                Stripe->SetCastShadow(false);
            }
        }
    }

    // The pit apron sits off the racing line, alongside the main straight.
    const FVector Pit = RaceCenter + FVector(-317, -37, 0);
    Box(RaceRoot, Pit + FVector(0, 0, 0.28), FVector(51, 236, 0.52), Asphalt)->SetCastShadow(false);
    for (double End : {-1.0, 1.0})
    {
        Box(RaceRoot, Pit + FVector(-39.0, End * 79.0, 0.31), FVector(78, 29, 0.20), Asphalt)
            ->SetRelativeRotation(FRotator(0, End * 24.0, 0));
    }
    for (int32 Mark = 0; Mark < 11; ++Mark)
    {
        Box(RaceRoot, Pit + FVector(-38, (Mark - 5) * 17.2, 0.58),
            FVector(1.7, 8.4, 0.07), Amber)->SetCastShadow(false);
    }
    for (int32 Slot = 0; Slot < 4; ++Slot)
    {
        const FVector Position = Pit + FVector(8.0, -83.0 + Slot * 51.0, 0.0);
        Box(RaceRoot, Position + FVector(0, 0, 24), FVector(41, 47, 3.0), Rail);
        Box(RaceRoot, Position + FVector(19, 0, 11), FVector(3, 46, 22), Wood);
        Box(RaceRoot, Position + FVector(0, -22, 0.60), FVector(35, 0.9, 0.13), Amber)->SetCastShadow(false);
        Box(RaceRoot, Position + FVector(-20, -22, 11), FVector(2.8, 2.8, 22), Rail);
    }
    auto* Sign = NewObject<UTextRenderComponent>(GetOwner());
    Sign->SetupAttachment(RaceRoot);
    Sign->SetRelativeLocation(Pit + FVector(15, 0, 30));
    Sign->SetRelativeRotation(FRotator(0, 180, 0));
    Sign->SetText(FText::FromString(TEXT("维修区")));
    Sign->SetHorizontalAlignment(EHTA_Center);
    Sign->SetWorldSize(11.0f);
    if (UFont* Font = LoadObject<UFont>(nullptr, TEXT("/Game/Fonts/WorkshopChinese.WorkshopChinese")))
    {
        Sign->SetFont(Font);
    }
    Sign->SetTextRenderColor(FColor(253, 231, 185));
    Sign->SetCastShadow(false);
    Sign->RegisterComponent();

    RaceRemote = Pivot(FVector::ZeroVector, RaceRoot);
    Box(RaceRemote, FVector::ZeroVector, FVector(10.0, 17.6, 2.55), Rail);
    Box(RaceRemote, FVector(0, 0, -0.93), FVector(9.4, 17.0, 1.58), Rubber);
    Box(RaceRemote, FVector(3.5, 0, 1.39), FVector(2.4, 7.5, 0.24), Asphalt);
    Box(RaceRemote, FVector(3.2, 0, 1.55), FVector(0.69, 5.0, 0.16), Amber);
    RaceSteeringDial = Pivot(FVector(-0.5, 4.7, 1.45), RaceRemote);
    Cylinder(RaceSteeringDial, FVector::ZeroVector, 2.74f, 0.49f, Rubber);
    Box(RaceSteeringDial, FVector(1.37, 0, 0.34), FVector(1.3, 0.35, 0.17), PaintWhite);
    RaceThrottleLever = Pivot(FVector(-0.8, -4.36, 1.75), RaceRemote);
    Box(RaceThrottleLever, FVector::ZeroVector, FVector(2.2, 1.1, 1.50), Rubber);
    Box(RaceThrottleLever, FVector(0, 0, 0.94), FVector(3.5, 2.15, 0.66), PaintWhite);
}

void UChildlikeToyScene::SetRaceVisible(bool bVisible)
{
    RaceRoot->SetHiddenInGame(!bVisible, true);
    if (WorkshopBackdrop)
    {
        WorkshopBackdrop->SetHiddenInGame(bVisible, true);
    }
    for (UStaticMeshComponent* Solid : RaceSolids)
    {
        Solid->SetCollisionEnabled(bVisible ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    }
}

void UChildlikeToyScene::OpenRace()
{
    if (bRaceOpen)
    {
        return;
    }
    if (!RaceRoot)
    {
        BuildRaceCourse();
    }
    bRaceOpen = true;
    RaceTargetLaps = RaceLapGoal;
#if PLATFORM_ANDROID
    constexpr auto AlphaBlend = EOpenXREnvironmentBlendMode::AlphaBlend;
    bRaceRestoresPassthrough = UOpenXRBlueprintFunctionLibrary::GetEnvironmentBlendMode() == AlphaBlend;
    if (bRaceRestoresPassthrough)
    {
        UOpenXRBlueprintFunctionLibrary::SetEnvironmentBlendMode(EOpenXREnvironmentBlendMode::Opaque);
    }
#endif
    SetRaceVisible(true);
    ResetRace();
}

void UChildlikeToyScene::CloseRace()
{
    if (!bRaceOpen)
    {
        return;
    }
    bRaceOpen = false;
    SetRaceVisible(false);
    ReturnToTable(2);
#if PLATFORM_ANDROID
    if (bRaceRestoresPassthrough)
    {
        UOpenXRBlueprintFunctionLibrary::SetEnvironmentBlendMode(EOpenXREnvironmentBlendMode::AlphaBlend);
    }
#endif
}

void UChildlikeToyScene::ResetRace()
{
    PlaceCarOnCourse(0);
    RaceGate = 1;
    RaceLaps = RaceRecoveries = 0;
    RaceSeconds = RaceLapStartedAt = RaceLastLapSeconds = 0.0;
    bRaceClockRunning = bRaceUsedAssist = false;
    RefreshRaceGateLights();
}

void UChildlikeToyScene::PlaceCarOnCourse(int32 Point)
{
    SetCarWheelsSimulated(false);
    CarBody->SetSimulatePhysics(false);
    CarBody->AttachToComponent(SceneRoot, FAttachmentTransformRules::KeepWorldTransform);
    const FVector Start = RaceCenterline[Point] + FVector(0, 0, 3.2);
    const FVector Ahead = RaceCenterline[(Point+1)%RaceCenterline.Num()]-RaceCenterline[Point];
    CarBody->SetWorldLocationAndRotation(Start, Ahead.Rotation(),
        false, nullptr, ETeleportType::TeleportPhysics);
    CarBody->SetSimulatePhysics(true);
    CarBody->SetPhysicsLinearVelocity(FVector::ZeroVector);
    CarBody->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
    SetCarWheelsSimulated(true);
    PreviousRacePosition = Start;
}

void UChildlikeToyScene::SetRacePractice(bool bPractice)
{
    if (bRaceOpen && (!bRaceClockRunning || IsRaceFinished()))
    {
        RaceTargetLaps = bPractice ? 1 : RaceLapGoal;
        ResetRace();
    }
}

bool UChildlikeToyScene::RecoverRace()
{
    if (!bRaceOpen || IsRaceFinished())
    {
        return false;
    }
    const int32 Point = (RaceGate-1)*RaceCenterline.Num()/RaceGateCount;
    PlaceCarOnCourse(Point);
    if (bRaceClockRunning)
    {
        ++RaceRecoveries;
        RaceSeconds += RaceRecoveryPenalty;
        UE_LOG(LogTemp,Display,TEXT("CHILDLIKE RACE RECOVERED BEFORE GATE %d AT %.2f s"),RaceGate,RaceSeconds);
    }
    return true;
}

void UChildlikeToyScene::RefreshRaceGateLights()
{
    for (int32 Sector = 0; Sector < RaceGateCount; ++Sector)
    {
        const int32 Gate = Sector == 0 ? RaceGateCount : Sector;
        UMaterialInterface* Finish = IsRaceFinished() || Gate < RaceGate ? RaceGatePassed.Get()
            : Gate == RaceGate ? RaceGateActive.Get() : RaceGateWaiting.Get();
        RaceGateLights[Sector*2]->SetMaterial(0,Finish);
        RaceGateLights[Sector*2+1]->SetMaterial(0,Finish);
    }
}

void UChildlikeToyScene::DriveRace(float Dt, double Throttle, double Steering, bool bBrake, bool bAssist)
{
    if (!bRaceOpen)
    {
        return;
    }
    const FVector Position = CarBody->GetComponentLocation();
    const FVector Velocity = CarBody->GetPhysicsLinearVelocity();
    const FVector Forward = CarBody->GetForwardVector().GetSafeNormal2D();
    const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
    const double Speed = FVector::DotProduct(Velocity, Forward);
    double CurveSpeed = 285.0;
    if (Position.Z < -12.0)
    {
        RecoverRace();
        return;
    }
    if (bAssist && Throttle > 0.05)
    {
        bRaceUsedAssist |= !bBrake && !IsRaceFinished();
        int32 Nearest = 0;
        for (int32 Index = 1; Index < RaceCenterline.Num(); ++Index)
        {
            if (FVector::DistSquared2D(Position, RaceCenterline[Index])
                < FVector::DistSquared2D(Position, RaceCenterline[Nearest]))
            {
                Nearest = Index;
            }
        }
        const int32 Count = RaceCenterline.Num();
        int32 Lead = Nearest;
        double LeadDistance = 0.0;
        const double LookAhead = 29.0 + 0.098 * FMath::Abs(Speed);
        while (LeadDistance < LookAhead)
        {
            const int32 Next = (Lead + 1) % Count;
            LeadDistance += FVector::Dist2D(RaceCenterline[Lead], RaceCenterline[Next]);
            Lead = Next;
        }
        const FVector Look = RaceCenterline[Lead];
        const FVector Ahead = (Look - Position).GetSafeNormal2D();
        const double HeadingError = FMath::Atan2(FVector::CrossProduct(Forward, Ahead).Z, Forward | Ahead);
        const FVector RoadNow = (RaceCenterline[(Nearest + 2) % Count] - RaceCenterline[Nearest]).GetSafeNormal2D();
        const FVector RoadAhead = (RaceCenterline[(Lead + 2) % Count] - Look).GetSafeNormal2D();
        const double Corner = FMath::Max(FMath::Abs(HeadingError) * 2.3,
            FMath::Abs(FVector::CrossProduct(RoadNow, RoadAhead).Z) * 1.48);
        CurveSpeed = FMath::Lerp(252.0, 102.0, FMath::Min(Corner, 1.0));
        Steering = FMath::Clamp(HeadingError * 1.82, -1.0, 1.0);
        if (FMath::Abs(HeadingError) > 0.72 && FMath::Abs(Speed) < 48.0)
        {
            // Back away from a barrier while steering toward the next sector.
            Throttle = -0.43;
            Steering = -Steering;
        }
    }
    bBrake |= IsRaceFinished();
    const FVector Up = CarBody->GetUpVector();
    const FVector AngularVelocity = CarBody->GetPhysicsAngularVelocityInRadians();
    if (Position.Z < 13.0)
    {
        const FVector ChassisLean = FVector::CrossProduct(Up, FVector::UpVector);
        // The low chassis and suspension resist roll when a wheel strikes a kerb.
        CarBody->AddTorqueInRadians(ChassisLean * 920.0 - FVector(AngularVelocity.X, AngularVelocity.Y, 0) * 31.0);
    }
    if (Position.Z < 8.0 && Up.Z > 0.40)
    {
        const double Goal = bBrake ? 0.0 : Throttle * CurveSpeed;
        const double Push = FMath::Clamp((Goal - Speed) * 1.20, -172.0, 126.0);
        const double Skid = FMath::Clamp((Velocity | Right) * -1.30, -146.0, 146.0);
        CarBody->AddForceAtLocation(Forward * Push + Right * Skid, Position - FVector(0, 0, 1.04));
        const double YawSpeed = Steering * FMath::Clamp(Speed / 29.0, -4.2, 4.2);
        const double YawError = YawSpeed - AngularVelocity.Z;
        CarBody->AddTorqueInRadians(FVector(0, 0, FMath::Clamp(YawError * 440.0, -1680.0, 1680.0)));
    }

    bRaceClockRunning |= Throttle > 0.01 || FMath::Abs(Speed) > 12.0;
    if (bRaceClockRunning && !IsRaceFinished())
    {
        RaceSeconds += Dt;
        const int32 Gate = RaceGate * RaceCenterline.Num() / RaceGateCount % RaceCenterline.Num();
        const FVector Direction = (RaceCenterline[(Gate + 1) % RaceCenterline.Num()] - RaceCenterline[Gate]).GetSafeNormal2D();
        const FVector Center = RaceCenterline[Gate];
        const double Before = (PreviousRacePosition-Center) | Direction;
        const double After = (Position-Center) | Direction;
        const FVector Crossing = Before < 0.0 && After >= 0.0
            ? FMath::Lerp(PreviousRacePosition,Position,-Before/(After-Before)) : FVector::ZeroVector;
        if (Before < 0.0 && After >= 0.0 && Crossing.Z >= -4.0 && Crossing.Z < 12.0
            && FVector::DistSquared2D(Crossing,Center) < FMath::Square(TrackHalfWidth+8.0))
        {
#if !UE_BUILD_SHIPPING
            UE_LOG(LogTemp, Verbose, TEXT("CHILDLIKE RACE GATE %d AT %.2f s"), RaceGate, RaceSeconds);
#endif
            if (++RaceGate > RaceGateCount)
            {
                RaceGate = 1;
                ++RaceLaps;
                RaceLastLapSeconds = RaceSeconds - RaceLapStartedAt;
                RaceLapStartedAt = RaceSeconds;
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE RACE LAP %d AT %.2f s (lap %.2f s)"), RaceLaps, RaceSeconds, RaceLastLapSeconds);
            }
            RefreshRaceGateLights();
        }
    }
    PreviousRacePosition = Position;
}

void UChildlikeToyScene::PlaceRaceRemote(const FTransform& Pose, double Throttle, double Steering)
{
    RaceRemote->SetWorldTransform(Pose);
    RaceSteeringDial->SetRelativeRotation(FRotator(0, Steering * 42.0, 0));
    RaceThrottleLever->SetRelativeRotation(FRotator(Throttle * -21.0, 0, 0));
}
