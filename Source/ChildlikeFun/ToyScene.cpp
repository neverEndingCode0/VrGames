#include "ToyScene.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float CubeSpacing = 4.65f;
constexpr float TurnTime = 0.16f;

FVector CubeAxis(int32 Face)
{
    FVector Axis = FVector::ZeroVector;
    Axis[Face / 2] = Face % 2 ? -1.0 : 1.0;
    return Axis;
}

FIntVector ToCell(const FVector& Location)
{
    return FIntVector(FMath::RoundToInt(Location.X), FMath::RoundToInt(Location.Y), FMath::RoundToInt(Location.Z));
}
}

UChildlikeToyScene::UChildlikeToyScene()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    CubeMesh = Cube.Object;
    CylinderMesh = Cylinder.Object;
    static ConstructorHelpers::FObjectFinder<UTextureCube> Sky(
        TEXT("/Engine/MapTemplates/Sky/DaylightAmbientCubemap.DaylightAmbientCubemap"));
    SkyCubemap = Sky.Object;
}

const TCHAR* UChildlikeToyScene::FaceName(int32 Face)
{
    static const TCHAR* Names[] = {TEXT("WHITE"), TEXT("YELLOW"), TEXT("GREEN"),
        TEXT("BLUE"), TEXT("ORANGE"), TEXT("RED")};
    return Names[Face];
}

const TCHAR* UChildlikeToyScene::FaceDisplayName(int32 Face)
{
    static const TCHAR* Names[] = {TEXT("白面"), TEXT("黄面"), TEXT("绿面"), TEXT("蓝面"), TEXT("橙面"), TEXT("红面")};
    return Names[Face];
}

const TCHAR* UChildlikeToyScene::ToyDisplayName(int32 Toy)
{
    static const TCHAR* Names[] = {TEXT("悠悠球"), TEXT("指捻陀螺"), TEXT("玩具车"), TEXT("三阶魔方")};
    return Names[Toy];
}

void UChildlikeToyScene::Build(bool bPreview, bool bPicoLighting)
{
    SceneRoot = GetOwner()->GetRootComponent();
    if (!SceneRoot)
    {
        SceneRoot = Pivot(FVector::ZeroVector, nullptr);
        GetOwner()->SetRootComponent(SceneRoot);
    }

    if (FPackageName::DoesPackageExist(TEXT("/Game/Materials/ToySurface")))
    {
        Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/ToySurface.ToySurface"));
    }
    if (FPackageName::DoesPackageExist(TEXT("/Game/Materials/WoodSurface")))
    {
        WoodGrain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/WoodSurface.WoodSurface"));
    }
    if (!Paint)
    {
        Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    }
    if (!WoodGrain)
    {
        WoodGrain = Paint;
    }
    WorkshopWood = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/WorkshopWalnut.WorkshopWalnut"));
    if (!WorkshopWood)
    {
        WorkshopWood = WoodGrain;
    }

    BuildLighting(bPicoLighting);
    BuildTable();
    if (!bPreview)
    {
        SetContactMaterial(CollisionBox({0, 0, -4}, {650, 650, 4}, true), 0.52f, 0.11f);
    }
    BuildYoYo();
    BuildTop();
    BuildCar();
    BuildCube();
    if (bPreview)
    {
        DrawYoYo();
        CarBody->SetRelativeRotation(FRotator(0, 23.0, 0));
        return;
    }

    for (int32 Index = 0; Index < 4; ++Index)
    {
        Reset(Index);
    }
    BuildCarGates();
    BuildChain();
}

void UChildlikeToyScene::Reset(int32 Index)
{
    ReturnToTable(Index);
    if (Index != 3)
    {
        return;
    }

    CubeQueue.Reset();
    ActiveTurn = FIntPoint(-1, 0);
    CubeMoves = 0;
    TurnElapsed = TurnFromAngle = DragAngle = DragAngularSpeed = 0.0f;
    DragFace = INDEX_NONE;
    for (FCubie& Cubie : Cubies)
    {
        Cubie.Cell = Cubie.Home;
        Cubie.Orientation = FQuat::Identity;
        Cubie.Pivot->SetRelativeLocationAndRotation(FVector(Cubie.Cell) * CubeSpacing, FQuat::Identity);
    }
}

FTransform UChildlikeToyScene::GetHomePose(int32 Index) const
{
    return Index == 1 ? TopRest : Index == 2 ? FTransform(FRotator(0, 23, 0), CarStart) : CubeHome;
}

void UChildlikeToyScene::ReturnToTable(int32 Index)
{
    if (Index == 0)
    {
        YoYoState = EYoYoState::Parked;
        PaidOutCord = YoYoSpin = YoYoRoll = TugWindow = 0;
        YoYoVelocity = YoYoAnchorVelocity = FVector::ZeroVector;
        YoYoPosition = TabletopPlacement(0);
        DrawYoYo();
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
    Body->SetWorldTransform(GetHomePose(Index), false, nullptr, ETeleportType::TeleportPhysics);
    Body->SetSimulatePhysics(true);
    Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
    Body->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
    if (Index == 2)
    {
        SetCarWheelsSimulated(true);
    }
}

void UChildlikeToyScene::TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* ThisTick)
{
    Super::TickComponent(Dt, TickType, ThisTick);
    if (YoYo)
    {
        UpdateYoYo(Dt);
        UpdateCube(Dt);
    }
    if (bBuildPhysicsEnabled && ShowcaseStage == EShowcaseStage::Closed)
    {
        SyncBuiltDominoes();
    }
    UpdateShowcase(Dt);
}

FVector UChildlikeToyScene::GetToyCenter(int32 Index) const
{
    switch (Index)
    {
    case 0: return YoYo->GetComponentLocation();
    case 1: return Top->GetComponentTransform().TransformPosition(FVector(0, 0, 5.5));
    case 2: return GetCarLocation() + FVector(0, 0, 1.5);
    case 3: return GetCubePose().GetLocation();
    default: return FVector::ZeroVector;
    }
}

void UChildlikeToyScene::TurnCube(int32 Face, int32 Direction)
{
    if (CubeQueue.Num() < 24)
    {
        CubeQueue.Emplace(Face, Direction);
    }
}

void UChildlikeToyScene::ScrambleCube()
{
    int32 PreviousAxis = -1;
    for (int32 Move = 0; Move < 14; ++Move)
    {
        const int32 Axis = (PreviousAxis + FMath::RandRange(1, 2)) % 3;
        TurnCube(Axis * 2 + FMath::RandRange(0, 1), FMath::RandBool() ? 1 : -1);
        PreviousAxis = Axis;
    }
}

void UChildlikeToyScene::UpdateCube(float Dt)
{
    if (DragFace != INDEX_NONE)
    {
        return;
    }
    if (ActiveTurn.X == INDEX_NONE)
    {
        if (CubeQueue.IsEmpty())
        {
            return;
        }
        ActiveTurn = CubeQueue[0];
        CubeQueue.RemoveAt(0, EAllowShrinking::No);
        TurnElapsed = TurnFromAngle = 0.0f;
    }

    TurnElapsed += Dt;
    const float Fraction = FMath::Clamp(TurnElapsed / TurnTime, 0.0f, 1.0f);
    const float Ease = Fraction * Fraction * (3.0f - 2.0f * Fraction);
    const float Angle = FMath::Lerp(TurnFromAngle, UE_HALF_PI * ActiveTurn.Y, Ease);
    PoseCubeTurn(ActiveTurn.X, Angle, Fraction >= 1.0f);
    if (Fraction >= 1.0f)
    {
        CubeMoves += ActiveTurn.Y != 0;
        ActiveTurn = FIntPoint(INDEX_NONE, 0);
    }
}

void UChildlikeToyScene::PoseCubeTurn(int32 Face, float Angle, bool bCommit)
{
    const FQuat Turn(CubeAxis(Face), Angle);
    for (FCubie& Cubie : Cubies)
    {
        if (Cubie.Cell[Face / 2] != (Face % 2 ? -1 : 1))
        {
            continue;
        }
        const FVector Rotated = Turn.RotateVector(FVector(Cubie.Cell));
        const FQuat Orientation = (Turn * Cubie.Orientation).GetNormalized();
        FVector Position = Rotated * CubeSpacing;
        if (bCommit)
        {
            Cubie.Cell = ToCell(Rotated);
            Cubie.Orientation = Orientation;
            Position = FVector(Cubie.Cell) * CubeSpacing;
        }
        Cubie.Pivot->SetRelativeLocationAndRotation(Position, Orientation);
    }
}

bool UChildlikeToyScene::IsCubeSolved() const
{
    if (IsCubeTurning())
    {
        return false;
    }
    for (const FCubie& Cubie : Cubies)
    {
        for (int32 Face = 0; Face < 6; ++Face)
        {
            const FVector Axis = CubeAxis(Face);
            if (FVector::DotProduct(FVector(Cubie.Home), Axis) > 0.5
                && FVector::DotProduct(Cubie.Orientation.RotateVector(Axis), Axis) < 0.99)
            {
                return false;
            }
        }
    }
    return true;
}

FTransform UChildlikeToyScene::GetCubePose() const
{
    return CubeFrame->GetComponentTransform();
}

bool UChildlikeToyScene::BeginCubeDrag(FVector Finger, FVector Sweep)
{
    if (ActiveTurn.X != INDEX_NONE || DragFace != INDEX_NONE || !CubeQueue.IsEmpty())
    {
        return false;
    }

    const FTransform Cube = GetCubePose();
    const FVector Local = Cube.InverseTransformPosition(Finger);
    const FVector Travel = Cube.InverseTransformVector(Sweep).GetSafeNormal();
    const FVector Extent = Local.GetAbs();
    const bool bSweep = !Travel.IsNearlyZero();
    double BestScore = 0.0;
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        FVector Radial = Local;
        Radial[Axis] = 0;
        if (Extent[Axis] < (bSweep ? 6.15 : 5.35) || Extent[Axis] > (bSweep ? 8.45 : 9.5)
            || Radial.SizeSquared() < FMath::Square(bSweep ? 3.2 : 2.0) || Radial.GetAbsMax() > 7.8)
        {
            continue;
        }
        const int32 Face = Axis * 2 + int32(Local[Axis] < 0.0);
        const FVector Tangent = FVector::CrossProduct(CubeAxis(Face), Radial).GetSafeNormal();
        const double Score = bSweep ? FMath::Abs(Tangent | Travel) - 0.04 * FMath::Abs(Extent[Axis] - 7.1) - 0.68
            : Extent[Axis];
        if (Score > BestScore)
        {
            BestScore = Score;
            DragFace = Face;
            PreviousCubeRadial = Radial.GetSafeNormal();
        }
    }
    DragAngle = DragAngularSpeed = 0;
    return DragFace != INDEX_NONE;
}

bool UChildlikeToyScene::MoveCubeDrag(FVector Finger, float Dt)
{
    if (DragFace == INDEX_NONE)
    {
        return false;
    }
    FVector Radial = GetCubePose().InverseTransformPosition(Finger);
    const FVector Normal = CubeAxis(DragFace);
    const double Distance = FVector::DotProduct(Radial, Normal);
    Radial[DragFace / 2] = 0;
    if (Distance < 3.8 || Distance > 11.5 || Radial.SizeSquared() > FMath::Square(12.0))
    {
        ReleaseCubeDrag(true);
        return false;
    }
    if (Radial.SizeSquared() < FMath::Square(1.6))
    {
        return true;
    }

    Radial.Normalize();
    const double Sine = FVector::DotProduct(Normal, FVector::CrossProduct(PreviousCubeRadial, Radial));
    const double Cosine = FVector::DotProduct(PreviousCubeRadial, Radial);
    const float Step = FMath::Atan2(Sine, Cosine);
    DragAngle = FMath::Clamp(DragAngle + Step, -float(UE_HALF_PI), float(UE_HALF_PI));
    if (Dt >= 0.001f)
    {
        DragAngularSpeed = FMath::Clamp(Step / Dt, -24.0f, 24.0f);
    }
    PreviousCubeRadial = Radial;
    PoseCubeTurn(DragFace, DragAngle, false);
    return true;
}

void UChildlikeToyScene::ReleaseCubeDrag(bool bCommit)
{
    if (DragFace == INDEX_NONE)
    {
        return;
    }
    // After the finger leaves the layer, its remaining motion can carry it past the detent.
    const float RemainingMotion = FMath::Abs(DragAngle) > 0.19f && DragAngle * DragAngularSpeed > 0.0f
        ? DragAngularSpeed * 0.024f : 0.0f;
    const float SettlingAngle = DragAngle + RemainingMotion;
    const int32 Direction = bCommit && FMath::Abs(SettlingAngle) >= UE_PI / 4.0f ? FMath::Sign(SettlingAngle) : 0;
    ActiveTurn = FIntPoint(DragFace, Direction);
    if (Direction != 0)
    {
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE HAND CUBE TURN %s %d"), FaceName(DragFace), Direction);
    }
    TurnFromAngle = DragAngle;
    TurnElapsed = 0.0f;
    DragFace = INDEX_NONE;
    DragAngle = DragAngularSpeed = 0.0f;
}
