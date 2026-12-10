#include "OutdoorParkMode.h"
#include "OutdoorParkLayout.h"

#include "Camera/CameraActor.h"
#include "Components/StaticMeshComponent.h"

namespace
{
using namespace OutdoorParkLayout;

struct FRivalCourseSample
{
    FVector Position;
    FVector Velocity;
};

FRivalCourseSample SampleRivalCourse(FVector Center,int32 Index,int32 Count,double Time)
{
    const double Rate = .415+Index*.028;
    const double Angle = Time*Rate+Index*UE_DOUBLE_TWO_PI/Count;
    const double X = 319+Index*22;
    const double Y = 579+Index*24;
    return {
        Center+FVector(X*FMath::Cos(Angle),Y*FMath::Sin(Angle),BumperDrivingFloorZ),
        FVector(-Rate*X*FMath::Sin(Angle),Rate*Y*FMath::Cos(Angle),0)
    };
}
}

void AOutdoorParkMode::PositionBumperRivals()
{
    for (int32 Index = 0; Index < BumperRivals.Num(); ++Index)
    {
        const auto Course = SampleRivalCourse(BumperCenter,Index,BumperRivals.Num(),BumperTime);
        BumperRivals[Index]->SetRelativeLocationAndRotation(Course.Position+BumperRivalOffsets[Index],
            Course.Velocity.Rotation());
    }
}

void AOutdoorParkMode::PositionBumperBoardGate()
{
    if (BumperBoardGate)
    {
        const FVector Rail(-(BumperWallX+BumperRailHalfDepth),0,52);
        const FVector Stowed(-18,2*BumperGateHalfWidth+43,0);
        BumperBoardGate->SetRelativeLocation(BumperCenter+Rail+(bBumperDriving ? FVector::ZeroVector : Stowed));
    }
}

void AOutdoorParkMode::PositionBumperSteeringWheel()
{
    if (BumperSteeringWheel)
    {
        const FQuat Shaft = FRotator(-42,0,0).Quaternion();
        const FQuat Steering(FVector::ForwardVector,FMath::DegreesToRadians(BumperSteeringAngle));
        BumperSteeringWheel->SetRelativeRotation(Shaft*Steering);
    }
}

void AOutdoorParkMode::UpdateBumperCar(float DeltaSeconds)
{
    if (!bBumperDriving || !BumperCar)
    {
        return;
    }
    FVector Position = BumperCar->GetRelativeLocation();
    double Yaw = BumperCar->GetRelativeRotation().Yaw;
    const bool bBraking = bAimingReturn || AimDirection.Z < -.31;
    const double Elapsed = FMath::Clamp(double(DeltaSeconds),0.0,.12);
    const int32 Steps = FMath::Max(1,FMath::CeilToInt(Elapsed*90.0));
    const double Step = Elapsed/Steps;
    double Strongest = 0;
    FVector Contact = Position;
    const auto RecordImpact = [&](double Impact,FVector Point)
    {
        if (Impact > Strongest)
        {
            Strongest = Impact;
            Contact = Point;
        }
    };

    for (int32 Substep = 0; Substep < Steps && Step > 0; ++Substep)
    {
        BumperTime += Step;
        const double Error = FMath::FindDeltaAngleDegrees(Yaw,AimDirection.Rotation().Yaw);
        const double Turn = bBraking ? 0 : FMath::Clamp(Error/40.0,-1.0,1.0);
        BumperSteeringAngle = FMath::FInterpTo(BumperSteeringAngle,Turn*75,Step,8.0);
        Yaw += Turn*55*Step;
        const FVector Forward = FRotator(0,Yaw,0).Vector();
        const double TargetSpeed = bBraking ? 0 : FMath::Lerp(225.0,148.0,FMath::Abs(Turn));
        BumperVelocity = FMath::VInterpTo(BumperVelocity,Forward*TargetSpeed,Step,bBraking ? 10.f : 3.9f);
        Position += BumperVelocity*Step;

        const auto ResolveRim = [&](FVector Other,FVector Axis,FVector OtherVelocity,int32 Rival)
        {
            // Two short flat capsules match the length and width of the rubber bumpers.
            const FVector A = Forward*BumperRimHalfSpan;
            const FVector B = Axis*BumperRimHalfSpan;
            FVector OnCar, OnOther;
            FMath::SegmentDistToSegmentSafe(Position-A,Position+A,Other-B,Other+B,OnCar,OnOther);
            const FVector Gap = OnCar-OnOther;
            const double Distance = Gap.Size2D();
            const double Overlap = 2*BumperRimRadius-Distance;
            if (Overlap <= 0)
            {
                return;
            }
            const FVector Separation = (Position-Other).GetSafeNormal2D();
            const FVector Normal = Distance > UE_SMALL_NUMBER ? Gap.GetSafeNormal2D()
                : Separation.IsNearlyZero() ? -Forward : Separation;
            const bool bMoving = Rival != INDEX_NONE;
            const double CarShare = bMoving ? .66 : 1.0;
            Position += Normal*(Overlap*CarShare);
            const double Impact = FMath::Max(0.0,-FVector::DotProduct(BumperVelocity-OtherVelocity,Normal));
            const double Impulse = Impact*(bMoving ? .70 : 1.34);
            BumperVelocity += Normal*Impulse;
            if (bMoving)
            {
                BumperRivalOffsets[Rival] = (BumperRivalOffsets[Rival]-Normal*(Overlap*(1-CarShare))).GetClampedToMaxSize(78);
                BumperRivalVelocities[Rival] = (BumperRivalVelocities[Rival]-Normal*Impulse).GetClampedToMaxSize(320);
            }
            RecordImpact(Impact,(OnCar+OnOther)*.5+FVector(0,0,16));
        };

        for (int32 Index = 0; Index < BumperRivals.Num(); ++Index)
        {
            FVector& Offset = BumperRivalOffsets[Index];
            FVector& Kick = BumperRivalVelocities[Index];
            Kick += (-20*Offset-6.2*Kick)*Step;
            Offset = (Offset+Kick*Step).GetClampedToMaxSize(78);
            const auto Rival = SampleRivalCourse(BumperCenter,Index,BumperRivals.Num(),BumperTime);
            ResolveRim(Rival.Position+Offset,Rival.Velocity.GetSafeNormal2D(),Rival.Velocity+Kick,Index);
        }
        for (const UStaticMeshComponent* Parked : BumperParked)
        {
            ResolveRim(Parked->GetRelativeLocation(),Parked->GetRelativeRotation().Vector(),
                FVector::ZeroVector,INDEX_NONE);
        }
        const double Walls[] = {BumperWallX,BumperWallY};
        for (int32 Axis = 0; Axis < 2; ++Axis)
        {
            const double Limit = Walls[Axis]-BumperRimRadius-FMath::Abs(Forward[Axis])*BumperRimHalfSpan;
            const double Local = Position[Axis]-BumperCenter[Axis];
            if (FMath::Abs(Local) > Limit)
            {
                Position[Axis] = BumperCenter[Axis]+FMath::Clamp(Local,-Limit,Limit);
                if (BumperVelocity[Axis]*Local > 0)
                {
                    FVector Point = Position+FVector(0,0,16);
                    Point[Axis] = BumperCenter[Axis]+FMath::Sign(Local)*Walls[Axis];
                    RecordImpact(FMath::Abs(BumperVelocity[Axis]),Point);
                    BumperVelocity[Axis] *= -.39;
                }
            }
        }
    }
    PositionBumperRivals();
    if (Strongest > 43 && BumperTime-LastBumperCueTime > .24)
    {
        const float Volume = float(.25+.47*FMath::Min(1.0,Strongest/245.0));
        PlayParkCue(TEXT("ParkRubberImpact"),Contact,Volume);
        LastBumperCueTime = BumperTime;
    }
    const FRotator Facing(0,Yaw,0);
    BumperCar->SetRelativeLocationAndRotation(Position,Facing);
    PositionBumperSteeringWheel();
    const FVector Eye = Position+Facing.RotateVector(FVector(-40,0,82));
    const FRotator HeadRest(bWasXR ? 0 : -6,Yaw,0);
    ViewCamera->SetActorLocationAndRotation(Eye-FVector(0,0,bWasXR ? ControlEyeHeight : 0),HeadRest);
    PositionRideControls();
}
