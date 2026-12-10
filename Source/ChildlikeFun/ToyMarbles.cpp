#include "ToyScene.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Font.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
const FVector BoardCenter(325,-39,74.5);
constexpr double LanePitch = 7.8;
constexpr double BallRadius = 1.28;
constexpr int32 TargetOrder[] = {2,0,4,1,3};

double LaneCenter(int32 Lane)
{
    return (Lane-2)*LanePitch;
}
}

FVector UChildlikeToyScene::GetMarbleBoardEntry()
{
    return BoardCenter+FVector(-37,0,1);
}

FVector UChildlikeToyScene::GetMarbleLaunchPoint(int32 Lane) const
{
    return MarbleBoard->GetComponentTransform().TransformPosition(FVector(30,LaneCenter(Lane),3.5));
}

void UChildlikeToyScene::BuildMarbleBoard()
{
    MarbleBoard = Pivot(BoardCenter, WorkshopBackdrop);
    MarbleBoard->SetRelativeRotation(FRotator(10,0,0));
    auto* Wood = Finish(WorkshopWood, FColor(224,188,135), .72f);
    auto* Felt = Surface(FColor(33,88,74), .91f);
    auto* Brass = Surface(FColor(211,160,74), .38f, .62f);
    auto* Pearl = Surface(FColor(230,214,176), .64f);
    MarblePocketIdle = Surface(FColor(52,105,94), .77f);
    MarblePocketGoal = Surface(FColor(255,187,55), .47f);
    MarblePocketScored = Surface(FColor(86,221,162), .52f);
    const auto Solid = [&](FVector Location, FVector Size, UMaterialInterface* Finish)
    {
        auto* Part = Box(MarbleBoard, Location, Size, Finish, true);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        MarbleBoardSolids.Add(Part);
        return Part;
    };

    Box(MarbleBoard, {0,0,-2.5}, {72,43,4}, Wood);
    auto* Bed = Solid({0,0,-.47}, {69,40,1}, Felt);
    SetContactMaterial(Bed, .26f, .12f);
    for (double Side : {-1.,1.})
    {
        Solid({0,Side*20.25,1.33}, {71,2.0,5.1}, Wood);
        Box(MarbleBoard, {0,Side*20.32,3.92}, {70,1.18,.23}, Brass);
    }
    Solid({-34,0,1.5}, {2.4,41,5.2}, Wood);
    Solid({34.5,0,1.6}, {2.3,41,4.4}, Wood);
    Box(MarbleBoard, {-35.8,0,2.8}, {.55,15,1.4}, Brass);
    auto* Title = NewObject<UTextRenderComponent>(GetOwner());
    Title->SetupAttachment(WorkshopBackdrop);
    Title->SetRelativeLocationAndRotation(GetMarbleBoardEntry()+FVector(-.5,0,5.0),FRotator(0,180,0));
    Title->SetFont(LoadObject<UFont>(nullptr,TEXT("/Game/Fonts/WorkshopChinese.WorkshopChinese")));
    Title->SetHorizontalAlignment(EHTA_Center);
    Title->SetVerticalAlignment(EVRTA_TextCenter);
    Title->SetWorldSize(5.1f);
    Title->SetTextRenderColor(FColor(247,226,162));
    Title->SetText(FText::FromString(TEXT("玻璃球挑战")));
    Title->SetCastShadow(false);
    Title->RegisterComponent();
    MarbleBoardTitle = Title;
    Box(WorkshopBackdrop, BoardCenter+FVector(28,0,-6), {8,39,3.4}, Wood);
    for (int32 Lane = 0; Lane < MarbleLaneCount; ++Lane)
    {
        const double Y = LaneCenter(Lane);
        MarblePockets[Lane] = Box(MarbleBoard, {-27.5,Y,.08}, {10.6,7.0,.12}, MarblePocketIdle);
        Cylinder(MarbleBoard, {30,Y,.45}, 2.8f, .65f, Brass);
        Cylinder(MarbleBoard, {30,Y,.84}, 2.16f, .21f, Pearl);
        if (Lane + 1 < MarbleLaneCount)
        {
            Solid({-26,Y+LanePitch*.5,1.24}, {14,1.15,3.2}, Wood);
        }
    }
    const FVector2D Pegs[] = {{17,-11.7},{19,3.9},{6,-3.9},{7,11.7},{-6,-12.5},{-8,4.4}};
    for (const FVector2D& Peg : Pegs)
    {
        auto* Pin = Cylinder(MarbleBoard, {Peg.X,Peg.Y,1.47}, 1.20f, 2.9f, Brass);
        Pin->SetCollisionProfileName(TEXT("BlockAll"));
        Pin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        MarbleBoardSolids.Add(Pin);
        SetContactMaterial(Pin,.20f,.36f);
        Cylinder(MarbleBoard, {Peg.X,Peg.Y,2.93}, 1.25f, .26f, Pearl);
    }

    auto* Coral = Surface(FColor(181,60,39), .51f);
    for (double Y : {-18.5,18.5})
    {
        Box(MarbleBoard, {10,Y,3.45}, {2.0,2.0,7.4}, Wood);
    }
    Box(MarbleBoard, {10,0,7.0}, {1.0,39.2,.90}, Brass);
    MarbleStopper = Box(MarbleBoard, {10,0,2.83}, {2.2,6.3,5.2}, Coral);
    MarbleStopper->SetMobility(EComponentMobility::Movable);
    Box(MarbleStopper,{0,0,50},{46,36,87},Brass);
    MarbleStopper->SetHiddenInGame(true,true);

    auto* Ball = NewObject<USphereComponent>(GetOwner());
    Ball->SetupAttachment(SceneRoot);
    Ball->SetSphereRadius(BallRadius);
    Ball->SetCollisionProfileName(TEXT("PhysicsActor"));
    Ball->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ball->BodyInstance.bUseCCD = true;
    Ball->RegisterComponent();
    SetContactMaterial(Ball, .28f, .28f);
    Ball->SetMassOverrideInKg(NAME_None, .052f);
    Ball->SetLinearDamping(.09f);
    Ball->SetAngularDamping(.12f);
    auto* Glass = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/WorkshopGlass.WorkshopGlass"));
    auto* Sphere = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    auto* Core = Surface(FColor(57,167,202), .22f, .20f);
    Shape(Sphere, Ball, FVector::ZeroVector, FVector(1.77,1.39,1.84), Core)->SetCastShadow(false);
    Shape(Sphere, Ball, FVector::ZeroVector, FVector(BallRadius*2), Glass ? Glass : Core)->SetCastShadow(false);
    Ball->SetHiddenInGame(true,true);
    MarbleBall = Ball;
}

void UChildlikeToyScene::OpenMarbles()
{
    CloseMarbles();
    bMarbleOpen = true;
    for (const auto& Part : MarbleBoardSolids)
    {
        Part->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    }
    MarbleBoardTitle->SetHiddenInGame(true);
    MarbleRound = (MarbleRound + 1) % MarbleLaneCount;
    MarbleShots = MarbleScore = 0;
    MarbleResult = INDEX_NONE;
    MarblePockets[TargetOrder[MarbleRound]]->SetMaterial(0,MarblePocketGoal);
    SetMarbleObstacleMode(bMarbleObstacleMode);
}

void UChildlikeToyScene::CloseMarbles()
{
    if (!bMarbleOpen)
    {
        return;
    }
    bMarbleOpen = bMarbleRolling = false;
    MarbleBoardTitle->SetHiddenInGame(false);
    MarbleBall->SetSimulatePhysics(false);
    MarbleBall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MarbleBall->SetHiddenInGame(true,true);
    for (const auto& Part : MarbleBoardSolids)
    {
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    MarbleStopper->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MarbleStopper->SetHiddenInGame(true,true);
    for (const auto& Pocket : MarblePockets)
    {
        Pocket->SetMaterial(0,MarblePocketIdle);
    }
}

void UChildlikeToyScene::SetMarbleObstacleMode(bool bEnabled)
{
    bMarbleObstacleMode = bEnabled;
    MarbleStopperTime = 0.0f;
    MarbleStopper->SetRelativeLocation(FVector(10,0,2.83));
    MarbleStopper->SetCollisionProfileName(TEXT("BlockAll"));
    const bool bVisible = bEnabled && bMarbleOpen;
    MarbleStopper->SetCollisionEnabled(bVisible ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    MarbleStopper->SetHiddenInGame(!bVisible,true);
}

bool UChildlikeToyScene::ReleaseMarble(int32 Lane)
{
    if (!bMarbleOpen || bMarbleRolling || MarbleShots >= MarbleShotLimit || Lane < 0 || Lane >= MarbleLaneCount)
    {
        return false;
    }
    bMarbleRolling = true;
    MarbleRollingTime = MarbleSettleTime = 0.0f;
    MarbleBall->SetWorldLocation(GetMarbleLaunchPoint(Lane), false, nullptr, ETeleportType::TeleportPhysics);
    MarbleBall->SetHiddenInGame(false,true);
    MarbleBall->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    MarbleBall->SetSimulatePhysics(true);
    MarbleBall->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
    MarbleBall->SetPhysicsLinearVelocity(MarbleBoard->GetForwardVector()*-31.0);
    return true;
}

void UChildlikeToyScene::UpdateMarbles(float Dt)
{
    if (bMarbleOpen && bMarbleObstacleMode)
    {
        MarbleStopperTime += Dt;
        MarbleStopper->SetRelativeLocation(FVector(10,14.8*FMath::Sin(MarbleStopperTime*2.1),2.83));
    }
    if (!bMarbleRolling)
    {
        return;
    }
    const FVector OnBoard = MarbleBoard->GetComponentTransform().InverseTransformPosition(MarbleBall->GetComponentLocation());
    const bool bPocket = OnBoard.X <= -22 && OnBoard.X >= -35 && FMath::Abs(OnBoard.Y) < 20 && OnBoard.Z >= 0 && OnBoard.Z < 3.2;
    MarbleRollingTime += Dt;
    MarbleSettleTime = bPocket && MarbleBall->GetPhysicsLinearVelocity().SizeSquared() < FMath::Square(15.0)
        ? MarbleSettleTime + Dt : 0.0f;
    if (MarbleSettleTime < .22f && MarbleRollingTime < 7.0f && OnBoard.Z > -14.0)
    {
        return;
    }
    const int32 Pocket = bPocket ? FMath::Clamp(FMath::RoundToInt(OnBoard.Y/LanePitch)+2,0,MarbleLaneCount-1) : INDEX_NONE;
    const int32 Goal = TargetOrder[(MarbleRound+MarbleShots)%MarbleLaneCount];
    MarbleResult = Pocket == Goal ? 3 : Pocket != INDEX_NONE && FMath::Abs(Pocket-Goal) == 1 ? 1 : 0;
    MarbleScore += MarbleResult;
    ++MarbleShots;
    bMarbleRolling = false;
    MarbleBall->SetSimulatePhysics(false);
    MarbleBall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MarbleBall->SetHiddenInGame(!bPocket,true);
    for (int32 Lane = 0; Lane < MarbleLaneCount; ++Lane)
    {
        auto* Finish = Lane == Pocket && MarbleResult > 0 ? MarblePocketScored.Get() : MarblePocketIdle.Get();
        if (MarbleShots < MarbleShotLimit && Lane == TargetOrder[(MarbleRound+MarbleShots)%MarbleLaneCount])
        {
            Finish = MarblePocketGoal.Get();
        }
        MarblePockets[Lane]->SetMaterial(0,Finish);
    }
    UE_LOG(LogTemp,Display,TEXT("CHILDLIKE MARBLE SHOT %d POCKET %d GOAL %d SCORE %d"),MarbleShots,Pocket,Goal,MarbleScore);
}
