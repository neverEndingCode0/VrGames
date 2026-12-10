#include "ToyScene.h"

#include "Algo/AnyOf.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "ProceduralMeshComponent.h"

namespace
{
constexpr double AxleRadius = 0.52;
constexpr double InertiaPerMass = 8.1;
constexpr double MaxCord = 80.0;
constexpr double GripClearance = 3.15;
constexpr double YoYoRadius = 4.30;
constexpr double BearingDrag = 0.11;
}

UPrimitiveComponent* UChildlikeToyScene::GetRigidBody(int32 Index) const
{
    switch (Index)
    {
    case 1: return Top;
    case 2: return CarBody;
    case 3: return CubeBody;
    default: return nullptr;
    }
}

void UChildlikeToyScene::Grab(int32 Index, const FTransform& Grip, bool bKeepPose)
{
    if (Index == 0)
    {
        YoYoCues.Reset();
        ClearYoYoTrail();
        LatestYoYoGrip = Grip;
        YoYoAnchor = PreviousYoYoAnchor = Grip.GetLocation();
        YoYoWrist = Grip.GetRotation();
        PaidOutCord = YoYoSpin = YoYoRoll = TugWindow = 0.0;
        YoYoVelocity = YoYoAnchorVelocity = FVector::ZeroVector;
        YoYoState = EYoYoState::InHand;
        UpdateYoYo(0);
        return;
    }

    UPrimitiveComponent* Body = GetRigidBody(Index);
    if (!Body)
    {
        return;
    }
    if (Index == 2)
    {
        SetCarWheelsSimulated(false);
    }
    Body->SetSimulatePhysics(false);
    Body->AttachToComponent(SceneRoot, FAttachmentTransformRules::KeepWorldTransform);
    const FQuat Rotation = Index == 1 ? FRotator(0, Grip.Rotator().Yaw, 0).Quaternion() : Body->GetComponentQuat();
    const FVector Offset = Index == 1 ? FVector(0, 0, -10.7) : FVector(2.3, 0, 1.2);
    const FTransform Pose = bKeepPose ? Body->GetComponentTransform()
        : FTransform(Rotation, Grip.GetLocation() + Rotation.RotateVector(Offset));
    BodyToGrip = Pose.GetRelativeTransform(Grip);
    Body->SetWorldTransform(Pose, false, nullptr, ETeleportType::TeleportPhysics);
}

void UChildlikeToyScene::MoveGrip(int32 Index, const FTransform& Grip, FVector Velocity, double FingerRoll)
{
    if (Index == 0)
    {
        LatestYoYoGrip = Grip;
        if (IsYoYoTrickPlaying())
        {
            return;
        }
        YoYoAnchor = Grip.GetLocation();
        YoYoAnchorVelocity = Velocity;
        YoYoWrist = Grip.GetRotation();
    }
    else if (UPrimitiveComponent* Body = GetRigidBody(Index))
    {
        const FTransform Target = BodyToGrip * Grip;
        const FQuat Rotation = Index == 1 ? Target.GetRotation() * FQuat(FVector::UpVector, FingerRoll)
            : Target.GetRotation();
        Body->SetWorldLocationAndRotation(Target.GetLocation(), Rotation, true, nullptr, ETeleportType::TeleportPhysics);
    }
}

void UChildlikeToyScene::LetGo(int32 Index, const FTransform& Grip, FVector Velocity, FVector AngularVelocity)
{
    if (Index == 0)
    {
        YoYoCues.Reset();
        if (YoYoState == EYoYoState::InHand)
        {
            YoYoVelocity = Velocity;
        }
        YoYoState = EYoYoState::Detached;
        YoYoWrist = YoYo->GetComponentQuat();
        YoYoAxle = YoYoWrist.GetRightVector();
        YoYoRoll = TugWindow = 0;
        DrawYoYo();
        return;
    }
    UPrimitiveComponent* Body = GetRigidBody(Index);
    if (!Body)
    {
        return;
    }
    if (Index == 3)
    {
        ReleaseCubeDrag(true);
    }
    Body->SetSimulatePhysics(true);
    Body->WakeAllRigidBodies();
    Body->SetPhysicsMaxAngularVelocityInRadians(155.0f);
    const FVector CenterVelocity = Velocity
        + FVector::CrossProduct(AngularVelocity, Body->GetCenterOfMass() - Grip.GetLocation());
    Body->SetPhysicsLinearVelocity(CenterVelocity);
    Body->SetPhysicsAngularVelocityInRadians(AngularVelocity);
    if (Index == 1)
    {
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE TOP SPINDLE RELEASE %.0f RPM"),
            FMath::Abs(AngularVelocity | GetTopAxis()) * 60.0 / UE_DOUBLE_TWO_PI);
    }
    if (Index == 2)
    {
        SetCarWheelsSimulated(true, CenterVelocity, AngularVelocity);
    }
}

void UChildlikeToyScene::SetCarWheelsSimulated(bool bSimulated, FVector Velocity, FVector AngularVelocity)
{
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Wheels); ++Index)
    {
        UProceduralMeshComponent* Wheel = Wheels[Index];
        UPhysicsConstraintComponent* Axle = Axles[Index];
        if (!bSimulated)
        {
            Axle->BreakConstraint();
            Wheel->SetSimulatePhysics(false);
            Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Wheel->AttachToComponent(CarBody, FAttachmentTransformRules::KeepWorldTransform);
            Wheel->SetRelativeTransform(WheelMounts[Index]);
            continue;
        }

        Wheel->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Wheel->SetSimulatePhysics(true);
        Axle->SetConstrainedComponents(CarBody, NAME_None, Wheel, NAME_None);
        const FVector Offset = Wheel->GetCenterOfMass() - CarBody->GetCenterOfMass();
        Wheel->SetPhysicsLinearVelocity(Velocity + FVector::CrossProduct(AngularVelocity, Offset));
        Wheel->SetPhysicsAngularVelocityInRadians(AngularVelocity);
    }
}

bool UChildlikeToyScene::PushCar(FVector From, FVector To, FVector HandVelocity, float Dt)
{
    if (!CarBody->IsSimulatingPhysics() || HandVelocity.SizeSquared() < FMath::Square(0.75))
    {
        return false;
    }
    constexpr double FingerRadius = 1.7;
    FHitResult Hit;
    if (!GetWorld()->SweepSingleByObjectType(Hit, From, To, FQuat::Identity,
            FCollisionObjectQueryParams(ECC_PhysicsBody), FCollisionShape::MakeSphere(FingerRadius)))
    {
        return false;
    }
    UPrimitiveComponent* Contact = Hit.GetComponent();
    const bool bRoof = Contact == CarRoof;
    const bool bWheel = Algo::AnyOf(Wheels, [Contact](const auto& Wheel) { return Contact == Wheel; });
    if ((!bRoof && !bWheel && Contact != CarBody) || Hit.PenetrationDepth > 1.25)
    {
        return false;
    }
    const FVector Inward = -(Hit.bStartPenetrating ? Hit.Normal : Hit.ImpactNormal);
    const FVector Point = Hit.bStartPenetrating ? From + Inward * (FingerRadius - Hit.PenetrationDepth) : Hit.ImpactPoint;
    const FVector Relative = HandVelocity - (bWheel ? Contact : CarBody.Get())->GetPhysicsLinearVelocityAtPoint(Point);
    const double ClosingSpeed = FVector::DotProduct(Relative, Inward);
    constexpr double EffectiveHandMass = 0.18;
    constexpr double CarMass = 0.258;
    constexpr double ReducedMass = 1.0 / (1.0 / EffectiveHandMass + 1.0 / CarMass);
    double Impulse = FMath::Max(0.0, 1.11 * ClosingSpeed * ReducedMass);
    if (bRoof && FVector::DotProduct(-Inward, CarBody->GetUpVector()) > 0.5 && ClosingSpeed >= -2.0)
    {
        // A finger pressed against the roof transmits traction while the wheels roll beneath it.
        Impulse += 180.0 * Hit.PenetrationDepth * FMath::Clamp(Dt, 0.0f, 0.033f);
    }
    if (Impulse <= 0.0 || Inward.IsNearlyZero())
    {
        return false;
    }
    const FVector Shear = ((Relative - ClosingSpeed * Inward) * ReducedMass).GetClampedToMaxSize(0.56 * Impulse);
    CarBody->AddImpulseAtLocation(Inward * Impulse + Shear, Point);
    return true;
}

FVector UChildlikeToyScene::GetTopAxis() const
{
    return Top->GetUpVector();
}

float UChildlikeToyScene::GetTopRPM() const
{
    const FVector Axis = Top->GetUpVector();
    return FMath::Abs(FVector::DotProduct(Top->GetPhysicsAngularVelocityInRadians(), Axis)) * 60.0 / UE_DOUBLE_TWO_PI;
}

bool UChildlikeToyScene::IsTopSpinningOnTable() const
{
    const FVector Tip = Top->GetComponentLocation();
    return Top->IsSimulatingPhysics() && FMath::Abs(Tip.Z - TableHeight) < 1.2
        && FMath::Abs(Tip.X - TableX) < TableDepth * 0.5 && FMath::Abs(Tip.Y) < TableWidth * 0.5
        && GetTopAxis().Z > 0.88 && GetTopRPM() >= 120.0f;
}

bool UChildlikeToyScene::IsTopInTarget(bool bPrecision) const
{
    const double Radius = bPrecision ? TopPrecisionRadius : TopTargetRadius;
    return FVector::DistSquared2D(Top->GetComponentLocation(),GetTopTargetCenter()) <= FMath::Square(Radius);
}

float UChildlikeToyScene::GetCarSpeed() const
{
    return CarBody->GetPhysicsLinearVelocity().Size2D();
}

FVector UChildlikeToyScene::GetCarLocation() const
{
    return CarBody->GetComponentLocation();
}

FTransform UChildlikeToyScene::GetCarPose() const
{
    return CarBody->GetComponentTransform();
}

FTransform UChildlikeToyScene::GetGripForCarPose(const FTransform& Pose) const
{
    return BodyToGrip.Inverse() * Pose;
}

FTransform UChildlikeToyScene::GetRestGrip(int32 Index, const FQuat& HandRotation) const
{
    if (Index == 0)
    {
        return FTransform(HandRotation, TabletopPlacement(0) + FVector::UpVector * GripClearance);
    }
    return BodyToGrip.Inverse() * GetHomePose(Index);
}

FTransform UChildlikeToyScene::GetCarTablePlacement(bool bBeginning) const
{
    const double Y = bBeginning ? -24.0 : FMath::Clamp(GetCarLocation().Y, -30.0, 30.0);
    const double Yaw = bBeginning || CarBody->GetForwardVector().Y < 0.0 ? 90.0 : -90.0;
    return FTransform(FRotator(0, Yaw, 0), FVector(CarLaneX, Y, CarStart.Z + 0.25));
}

void UChildlikeToyScene::StageCarForTrial(bool bReverse, double StartOffset)
{
    FTransform Start = GetCarTablePlacement(true);
    FVector Location = Start.GetLocation();
    Location.Y = bReverse ? StartOffset : -StartOffset;
    Start.SetLocation(Location);
    if (bReverse)
    {
        Start.SetRotation(FRotator(0, -90, 0).Quaternion());
    }
    Grab(2, Start, true);
    CarBody->SetWorldTransform(Start, false, nullptr, ETeleportType::TeleportPhysics);
    LetGo(2, Start, FVector::ZeroVector, FVector::ZeroVector);
}

bool UChildlikeToyScene::IsCarOnTable() const
{
    const FVector Center = GetCarLocation();
    return FMath::Abs(Center.Z - CarStart.Z) < 2.0 && CarBody->GetUpVector().Z > 0.92
        && FMath::Abs(Center.X - TableX) < TableDepth * 0.5 - 6.0 && FMath::Abs(Center.Y) < TableWidth * 0.5 - 9.0;
}

bool UChildlikeToyScene::CanPushCarOnTable(double CoastDistance) const
{
    const FVector Forward = CarBody->GetForwardVector().GetSafeNormal2D();
    const FVector Coast = GetCarLocation() + Forward * CoastDistance;
    return IsCarOnTable() && FMath::Abs(Forward.Y) > 0.97
        && FMath::Abs(Coast.X - TableX) < TableDepth * 0.5 - 7.0 && FMath::Abs(Coast.Y) < TableWidth * 0.5 - 11.0;
}

float UChildlikeToyScene::GetCarWheelRPM() const
{
    return FMath::Abs(FVector::DotProduct(Wheels[0]->GetPhysicsAngularVelocityInRadians(),
        CarBody->GetRightVector())) * 60.0 / UE_DOUBLE_TWO_PI;
}

bool UChildlikeToyScene::IsYoYoInHand() const
{
    return YoYoState == EYoYoState::InHand;
}

bool UChildlikeToyScene::IsYoYoSleeping() const
{
    return YoYoState == EYoYoState::Sleeping;
}

bool UChildlikeToyScene::CanTugYoYo() const
{
    return IsYoYoSleeping() && YoYoSpin > 22.0;
}

float UChildlikeToyScene::GetYoYoExtension() const
{
    return PaidOutCord;
}

void UChildlikeToyScene::ReleaseYoYoSpool(FVector Velocity, FVector AngularVelocity)
{
    if (!IsYoYoTrickPlaying())
    {
        ReleaseYoYoAtGrip(Velocity, AngularVelocity);
    }
}

void UChildlikeToyScene::ReleaseYoYoAtGrip(FVector Velocity, FVector AngularVelocity)
{
    if (!IsYoYoInHand())
    {
        return;
    }
    YoYoState = EYoYoState::Unwinding;
    bLoggedYoYoRoll = false;
    YoYoVelocity = Velocity;
    YoYoAxle = YoYoWrist.GetRightVector();
    const double WristSpin = FVector::DotProduct(AngularVelocity, YoYoAxle);
    if (WristSpin < 0.0)
    {
        YoYoAxle *= -1.0;
    }
    YoYoSpin = FMath::Abs(WristSpin) + FMath::Max(0.0, -Velocity.Z) / YoYoRadius;
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE YOYO RELEASE %.0f cm/s, %.0f RPM"),
        YoYoVelocity.Size(), YoYoSpin * 60.0 / UE_DOUBLE_TWO_PI);
}

bool UChildlikeToyScene::CatchYoYoSpool()
{
    if (YoYoState == EYoYoState::Parked || YoYoState == EYoYoState::Detached
        || FVector::DistSquared(YoYoPosition, YoYoAnchor) > FMath::Square(8.0))
    {
        return false;
    }
    if (!IsYoYoInHand())
    {
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE YOYO CAUGHT"));
        YoYoState = EYoYoState::InHand;
    }
    PaidOutCord = YoYoSpin = YoYoRoll = TugWindow = 0;
    return true;
}

void UChildlikeToyScene::UpdateYoYo(float Dt)
{
    if (YoYoState == EYoYoState::Parked)
    {
        return;
    }
    if (IsYoYoTrickPlaying() && Dt > 0.0f)
    {
        AdvanceYoYoTrick(Dt);
    }
    if (IsYoYoInHand())
    {
        YoYoPosition = YoYoAnchor - FVector::UpVector * GripClearance;
    }
    else if (Dt > 0)
    {
        const double FrameTime = FMath::Min(Dt, 0.1f);
        const int32 Steps = FMath::CeilToInt(FrameTime * 240.0);
        const double StepTime = FrameTime / Steps;
        for (int32 Step = 1; Step <= Steps && !IsYoYoInHand(); ++Step)
        {
            StepYoYo(StepTime, FMath::Lerp(PreviousYoYoAnchor, YoYoAnchor, double(Step) / Steps));
        }
    }
    PreviousYoYoAnchor = YoYoAnchor;
    DrawYoYo();
    UpdateYoYoTrail(Dt);
}

void UChildlikeToyScene::StepYoYo(double Dt, FVector Anchor)
{
    YoYoVelocity.Z += GetWorld()->GetGravityZ() * Dt;
    FVector Position = YoYoPosition + YoYoVelocity * Dt;
    YoYoSpin *= FMath::Exp(-(IsYoYoSleeping() ? BearingDrag : 0.16) * Dt);
    TugWindow = FMath::Max(0.0, TugWindow - Dt);
    if (YoYoState != EYoYoState::Detached)
    {
        const FVector Delta = Position - Anchor;
        const double Distance = Delta.Size();
        const FVector Direction = Delta.GetSafeNormal();
        const double RelativeSpeed = FVector::DotProduct(YoYoVelocity - YoYoAnchorVelocity, Direction);
        if (IsYoYoSleeping() && Distance >= MaxCord + GripClearance - 1.5
            && FVector::DotProduct(YoYoAnchorVelocity, Direction) < -65.0)
        {
            TugWindow = 0.23;
        }
        if (IsYoYoSleeping() && TugWindow > 0 && YoYoSpin > 22.0 && RelativeSpeed < -15.0
            && Distance < MaxCord + GripClearance - 0.38)
        {
            // The responsive bearing catches when an upward tug has briefly unloaded the string.
            YoYoState = EYoYoState::Rewinding;
            TugWindow = 0;
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE YOYO REWIND %.0f RPM"), YoYoSpin * 60.0 / UE_DOUBLE_TWO_PI);
        }
        const double Wind = YoYoState == EYoYoState::Rewinding ? -1.0 : IsYoYoSleeping() ? 0.0 : 1.0;
        const double Length = FMath::Clamp(PaidOutCord + Wind * AxleRadius * YoYoSpin * Dt, 0.0, MaxCord);
        const double ExtraDistance = Distance - (Length + GripClearance);
        if (ExtraDistance > 0)
        {
            // The taut cord transfers radial momentum to the axle. Slack cord exerts no force.
            const bool bCoupled = Wind != 0 && Length < MaxCord && (Length > 0 || Wind > 0);
            const double AxleCompliance = bCoupled ? FMath::Square(AxleRadius) / InertiaPerMass : 0.0;
            const double Correction = ExtraDistance / (1.0 + AxleCompliance);
            PaidOutCord = FMath::Min(MaxCord, Length + AxleCompliance * Correction);
            Position -= Direction * (Distance - PaidOutCord - GripClearance);
            const double ImpulsePerMass = FMath::Max(0.0, RelativeSpeed - Wind * AxleRadius * YoYoSpin)
                / (1.0 + AxleCompliance);
            YoYoVelocity -= Direction * ImpulsePerMass;
            if (bCoupled)
            {
                YoYoSpin = FMath::Max(0.0, YoYoSpin + Wind * AxleRadius / InertiaPerMass * ImpulsePerMass);
            }
        }
        else
        {
            PaidOutCord = Length;
        }
        if (YoYoState == EYoYoState::Unwinding && PaidOutCord >= MaxCord)
        {
            YoYoState = EYoYoState::Sleeping;
            UE_LOG(LogTemp, Display, TEXT("CHILDLIKE YOYO SLEEP %.0f RPM"), YoYoSpin * 60.0 / UE_DOUBLE_TWO_PI);
        }
        else if (YoYoState == EYoYoState::Rewinding)
        {
            if (PaidOutCord <= 0.1 && FVector::DistSquared(Position, Anchor) < FMath::Square(GripClearance + 3.0))
            {
                YoYoPosition = Position;
                CatchYoYoSpool();
                return;
            }
            if (YoYoSpin < 1.0)
            {
                YoYoState = EYoYoState::Unwinding;
            }
        }
    }

    FHitResult Contact;
    if (!Position.Equals(YoYoPosition, 0.001) && GetWorld()->SweepSingleByChannel(Contact, YoYoPosition,
            Position, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(YoYoRadius)))
    {
        const FVector Normal = Contact.Normal;
        Position = Contact.Location + Normal * (Contact.PenetrationDepth + 0.02);
        const double Impact = FVector::DotProduct(YoYoVelocity, Normal);
        if (Impact < 0.0)
        {
            const double NormalImpulse = -(Impact < -45.0 ? 1.24 : 1.0) * Impact;
            YoYoVelocity += Normal * NormalImpulse;

            const FVector Arm = FVector::VectorPlaneProject(-Normal, YoYoAxle).GetSafeNormal() * YoYoRadius;
            const FVector Rim = FVector::VectorPlaneProject(FVector::CrossProduct(YoYoAxle, Arm), Normal);
            if (!Rim.IsNearlyZero())
            {
                const FVector Tangent = Rim.GetSafeNormal();
                const double Slip = FVector::DotProduct(YoYoVelocity, Tangent) + YoYoSpin * Rim.Size();
                const double Limit = 0.46 * NormalImpulse;
                const double Friction = FMath::Clamp(-Slip / (1.0 + Rim.SizeSquared() / InertiaPerMass), -Limit, Limit);
                YoYoVelocity += Tangent * Friction;
                YoYoSpin += Friction * Rim.Size() / InertiaPerMass;
            }
            if (!bLoggedYoYoRoll && IsYoYoSleeping() && Normal.Z > 0.8 && Contact.ImpactPoint.Z < 5.0
                && YoYoVelocity.Size2D() > 9.0)
            {
                bLoggedYoYoRoll = true;
                UE_LOG(LogTemp, Display, TEXT("CHILDLIKE YOYO GROUND ROLL %.0f cm/s"), YoYoVelocity.Size2D());
            }
        }
    }
    YoYoPosition = Position;
    YoYoRoll = FMath::Fmod(YoYoRoll + YoYoSpin * Dt, UE_DOUBLE_TWO_PI);
}

void UChildlikeToyScene::DrawYoYo()
{
    if (YoYoState == EYoYoState::Parked)
    {
        YoYo->SetWorldLocationAndRotation(YoYoPosition, FRotator(0, -23, 90));
    }
    else
    {
        const FVector Up = (YoYoAnchor - YoYoPosition).GetSafeNormal();
        const FQuat Axis = YoYoState == EYoYoState::Detached || IsYoYoInHand() || Up.IsNearlyZero()
            ? YoYoWrist : FRotationMatrix::MakeFromYZ(YoYoAxle, Up).ToQuat();
        YoYo->SetWorldLocationAndRotation(YoYoPosition, Axis * FQuat(FVector::RightVector, YoYoRoll));
    }
    const bool bTethered = YoYoState != EYoYoState::Parked && YoYoState != EYoYoState::Detached;
    YoYoLoop->SetHiddenInGame(!bTethered);
    if (bTethered)
    {
        YoYoLoop->SetWorldLocationAndRotation(YoYoAnchor, FRotationMatrix::MakeFromZ(YoYoWrist.GetForwardVector()).ToQuat());
    }
    const FVector Span = YoYoPosition - YoYoAnchor;
    const double Length = PaidOutCord + GripClearance;
    const double Sag = FMath::Min(9.0, FMath::Sqrt(FMath::Max(0.0, Length * Length - Span.SizeSquared())) * 0.5);
    const FVector Down = FVector::VectorPlaneProject(FVector::DownVector, Span.GetSafeNormal()).GetSafeNormal();
    const FVector LoopEdge = FVector::VectorPlaneProject(Span, YoYoWrist.GetForwardVector()).GetSafeNormal() * 0.92;
    FVector Start = YoYoAnchor + LoopEdge;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Cord); ++Index)
    {
        UStaticMeshComponent* Segment = Cord[Index];
        Segment->SetHiddenInGame(!bTethered);
        if (bTethered)
        {
            const double T = double(Index + 1) / UE_ARRAY_COUNT(Cord);
            const FVector End = YoYoAnchor + Span * T + Down * (4 * T * (1 - T) * Sag);
            const FVector Line = End - Start;
            Segment->SetWorldLocationAndRotation((Start + End) * 0.5, FRotationMatrix::MakeFromZ(Line).Rotator());
            Segment->SetRelativeScale3D({0.0013, 0.0013, Line.Size() / 100.0});
            Start = End;
        }
    }
}
