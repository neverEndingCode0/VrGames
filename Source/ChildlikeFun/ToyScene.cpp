#include "ToyScene.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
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
        BuildWorkshopBackdrop();
        BuildMarbleBoard();
        BuildBowling();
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
    BuildTopTarget();
    BuildChain();
}

void UChildlikeToyScene::Reset(int32 Index)
{
    ReturnToTable(Index);
    if (Index == 3)
    {
        ResetCubePuzzle();
    }
}

void UChildlikeToyScene::ResetCubePuzzle()
{
    CubeQueue.Reset();
    CubeHistory.Reset();
    CubePracticePath.Reset();
    bCubePractice = false;
    DrawCubePracticeArrow(FIntPoint(INDEX_NONE,0));
    ActiveTurn = FIntPoint(-1, 0);
    CubeMoves = 0;
    CubeScrambleTurns = 0;
    bUndoingCubeTurn = false;
    TurnElapsed = TurnFromAngle = DragAngle = DragTargetAngle = DragAngularSpeed = 0.0f;
    DragFace = INDEX_NONE;
    CubePulseFace = INDEX_NONE;
    CubePulseTime = 0.0f;
    DrawCubeTurnLight(INDEX_NONE, 0.0f, 0.0f);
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
        YoYoCues.Reset();
        ClearYoYoTrail();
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
    UpdateMarbles(Dt);
    UpdateBowling(Dt);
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

void UChildlikeToyScene::ScrambleCube(int32 TurnCount)
{
    if (IsCubeTurning())
    {
        return;
    }
    ResetCubePuzzle();
    CubeScrambleTurns = FMath::Clamp(TurnCount, 1, 24);
    int32 PreviousAxis = FMath::RandRange(0, 2);
    for (int32 Move = 0; Move < CubeScrambleTurns; ++Move)
    {
        const int32 Axis = (PreviousAxis + FMath::RandRange(1, 2)) % 3;
        TurnCube(Axis * 2 + FMath::RandRange(0, 1), FMath::RandBool() ? 1 : -1);
        PreviousAxis = Axis;
    }
}

void UChildlikeToyScene::UndoCubeTurn()
{
    if (CanUndoCubeTurn())
    {
        const FIntPoint Previous = CubeHistory.Pop(EAllowShrinking::No);
        bUndoingCubeTurn = true;
        TurnCube(Previous.X, -Previous.Y);
    }
}

void UChildlikeToyScene::StartCubePractice(int32 Steps)
{
    if (IsCubeTurning())
    {
        return;
    }
    const FIntPoint Opening[] = {{4,1},{1,-1},{4,-1},{1,1},{4,1}};
    ResetCubePuzzle();
    bCubePractice = true;
    CubeScrambleTurns = FMath::Clamp(Steps,2,UE_ARRAY_COUNT(Opening));
    for (int32 Index = 0; Index < CubeScrambleTurns; ++Index)
    {
        const FIntPoint Move = Opening[Index];
        CubePracticePath.Emplace(Move.X,-Move.Y);
        TurnCube(Move.X,Move.Y);
    }
}

FIntPoint UChildlikeToyScene::GetCubePracticeHint() const
{
    return bCubePractice && CubeScrambleTurns == 0 && !CubePracticePath.IsEmpty()
        ? CubePracticePath.Last() : FIntPoint(INDEX_NONE,0);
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
            if (CubePulseFace != INDEX_NONE)
            {
                constexpr float PulseLength = 0.22f;
                CubePulseTime += Dt;
                if (CubePulseTime >= PulseLength)
                {
                    CubePulseFace = INDEX_NONE;
                }
                DrawCubeTurnLight(CubePulseFace, 0.0f, FMath::Max(0.0f, 1.0f - CubePulseTime / PulseLength));
            }
            if (CubePulseFace == INDEX_NONE)
            {
                const FIntPoint Hint = GetCubePracticeHint();
                if (Hint != CubeDrawnHint)
                {
                    DrawCubeTurnLight(Hint.X,0.0f,.54f);
                    DrawCubePracticeArrow(Hint);
                }
            }
            return;
        }
        ActiveTurn = CubeQueue[0];
        CubeQueue.RemoveAt(0, EAllowShrinking::No);
        TurnElapsed = TurnFromAngle = 0.0f;
        TurnDuration = TurnTime;
        bSettlingCubeTurn = false;
    }

    DrawCubePracticeArrow(FIntPoint(INDEX_NONE,0));

    TurnElapsed += Dt;
    const float Fraction = FMath::Clamp(TurnElapsed / TurnDuration, 0.0f, 1.0f);
    const float Ease = bSettlingCubeTurn ? FMath::InterpEaseOut(0.0f, 1.0f, Fraction, 2.7f)
        : FMath::SmoothStep(0.0f, 1.0f, Fraction);
    const float Angle = FMath::Lerp(TurnFromAngle, UE_HALF_PI * ActiveTurn.Y, Ease);
    PoseCubeTurn(ActiveTurn.X, Angle, Fraction >= 1.0f);
    DrawCubeTurnLight(ActiveTurn.X, Angle, FMath::Lerp(0.48f, 0.91f, Ease));
    if (Fraction >= 1.0f)
    {
        CubePulseFace = ActiveTurn.X;
        CubePulseTime = ActiveTurn.Y == 0 ? 0.16f : 0.0f;
        if (bCubePractice && CubeScrambleTurns == 0 && ActiveTurn.Y != 0)
        {
            // Keep a route back to the solved state even after an unexpected move or undo.
            if (!CubePracticePath.IsEmpty() && CubePracticePath.Last() == ActiveTurn)
            {
                CubePracticePath.Pop(EAllowShrinking::No);
            }
            else
            {
                CubePracticePath.Emplace(ActiveTurn.X,-ActiveTurn.Y);
            }
        }
        if (CubeScrambleTurns > 0)
        {
            --CubeScrambleTurns;
        }
        else if (bUndoingCubeTurn)
        {
            --CubeMoves;
            bUndoingCubeTurn = false;
        }
        else if (ActiveTurn.Y != 0)
        {
            CubeHistory.Add(ActiveTurn);
            ++CubeMoves;
        }
        ActiveTurn = FIntPoint(INDEX_NONE, 0);
        if (bCubePractice && CubeScrambleTurns == 0 && IsCubeSolved())
        {
            CubePracticePath.Reset();
        }
    }
}

void UChildlikeToyScene::DrawCubePracticeArrow(FIntPoint Hint)
{
    if (CubeDrawnHint == Hint)
    {
        return;
    }
    CubeDrawnHint = Hint;
    for (const auto& Part : CubePracticeArrow)
    {
        Part->SetHiddenInGame(Hint.X == INDEX_NONE);
    }
    if (Hint.X == INDEX_NONE)
    {
        return;
    }
    const FVector Normal = CubeAxis(Hint.X);
    const FVector Across = Hint.X / 2 == 2 ? -FVector::ForwardVector : FVector::UpVector;
    const FVector Along = FVector::CrossProduct(Normal,Across)*Hint.Y;
    const FVector Tip = Normal*7.74+Across*4.52+Along*2.6;
    const FVector Starts[] = {Tip-Along*4.9,Tip-Along*2.0+Across*1.18,Tip-Along*2.0-Across*1.18};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(CubePracticeArrow); ++Index)
    {
        const FVector Span = Tip-Starts[Index];
        auto* Part = CubePracticeArrow[Index].Get();
        Part->SetRelativeLocationAndRotation((Starts[Index]+Tip)*.5,Span.Rotation());
        Part->SetRelativeScale3D(FVector(Span.Size(),.55,.55)/100.0);
    }
}

void UChildlikeToyScene::DrawCubeTurnLight(int32 Face, float Angle, float Pulse)
{
    static const FColor LightTints[] = {FColor(253, 249, 230), FColor(255, 218, 94), FColor(98, 240, 170),
        FColor(110, 189, 255), FColor(255, 166, 96), FColor(255, 124, 137)};
    if (Face != INDEX_NONE)
    {
        CubeTurnLight->SetVectorParameterValue(TEXT("Tint"), FLinearColor(LightTints[Face]));
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(CubeTurnRim); ++Index)
    {
        UStaticMeshComponent* Rim = CubeTurnRim[Index];
        Rim->SetHiddenInGame(Face == INDEX_NONE);
        if (Face != INDEX_NONE)
        {
            const FVector Normal = CubeAxis(Face);
            const int32 EdgeAxis = (Face / 2 + 1 + Index / 2) % 3;
            const int32 SpanAxis = (Face / 2 + 1 + (Index / 2 + 1) % 2) % 3;
            const FQuat Rotation(Normal, Angle);
            FVector Position = Normal * 7.18;
            Position[EdgeAxis] = (Index % 2 ? -1.0 : 1.0) * FMath::Lerp(8.04, 7.22, Pulse);
            FVector Size(0.44 * Pulse);
            Size[SpanAxis] = 14.47;
            Rim->SetRelativeLocationAndRotation(Rotation.RotateVector(Position), Rotation);
            Rim->SetRelativeScale3D(Size / 100.0);
        }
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
    DragAngle = DragTargetAngle = DragAngularSpeed = 0;
    if (DragFace != INDEX_NONE)
    {
        DrawCubePracticeArrow(FIntPoint(INDEX_NONE,0));
        DrawCubeTurnLight(DragFace, 0.0f, 0.56f);
    }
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
    DragTargetAngle = FMath::Clamp(DragTargetAngle + Step, -float(UE_HALF_PI), float(UE_HALF_PI));
    const float Follow = Dt >= 0.001f ? 1.0f - FMath::Exp(-72.0f * Dt) : 1.0f;
    DragAngle = FMath::Lerp(DragAngle, DragTargetAngle, Follow);
    if (Dt >= 0.001f)
    {
        DragAngularSpeed = FMath::Lerp(DragAngularSpeed, FMath::Clamp(Step / Dt, -24.0f, 24.0f), Follow);
    }
    PreviousCubeRadial = Radial;
    PoseCubeTurn(DragFace, DragAngle, false);
    DrawCubeTurnLight(DragFace, DragAngle, 0.58f + 0.34f * FMath::Abs(DragAngle) / UE_HALF_PI);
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
    const float SettlingAngle = DragTargetAngle + RemainingMotion;
    const int32 Direction = bCommit && FMath::Abs(SettlingAngle) >= UE_PI / 4.0f ? FMath::Sign(SettlingAngle) : 0;
    ActiveTurn = FIntPoint(DragFace, Direction);
    if (Direction != 0)
    {
        UE_LOG(LogTemp, Display, TEXT("CHILDLIKE HAND CUBE TURN %s %d"), FaceName(DragFace), Direction);
    }
    TurnFromAngle = DragAngle;
    TurnElapsed = 0.0f;
    TurnDuration = 0.064f + 0.097f * FMath::Abs(UE_HALF_PI * Direction - DragAngle) / UE_HALF_PI;
    bSettlingCubeTurn = true;
    DragFace = INDEX_NONE;
    DragAngle = DragTargetAngle = DragAngularSpeed = 0.0f;
}
