#include "ToyScene.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Font.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
const FVector LaneCenter(336, 91, 69.8);
constexpr double BallRadius = 2.15;
const FVector PinLocations[] = {
    {29,0,0}, {35,-3.5,0}, {35,3.5,0}, {41,-7,0}, {41,0,0}, {41,7,0}
};
constexpr uint8 AllPins = (1u << UE_ARRAY_COUNT(PinLocations)) - 1u;
}

FVector UChildlikeToyScene::GetBowlingEntry()
{
    return LaneCenter + FVector(-57,0,3);
}

FVector UChildlikeToyScene::GetBowlingLaunchPoint(int32 Lane) const
{
    return LaneCenter + FVector(-46,(Lane-2)*7.8,2.4);
}

void UChildlikeToyScene::BuildBowling()
{
    BowlingLane = Pivot(LaneCenter, WorkshopBackdrop);
    auto* Oak = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/WorkshopOak.WorkshopOak"));
    auto* LaneWood = Finish(Oak ? Oak : WoodGrain.Get(),FColor(245,210,158),.42f);
    LaneWood->SetScalarParameterValue(TEXT("Tiling"),2.0f);
    auto* Cabinet = Finish(WorkshopWood,FColor(211,181,152),.70f);
    auto* Rubber = Surface(FColor(47,61,59),.88f);
    auto* Inlay = Surface(FColor(75,87,83),.67f);
    auto* White = Surface(FColor(250,242,219),.25f);
    auto* Coral = Surface(FColor(190,53,41),.30f);
    auto* Teal = Surface(FColor(25,108,112),.23f,.24f);
    auto* Brass = Surface(FColor(200,162,95),.43f,.50f);

    const auto Solid = [&](FVector Location, FVector Size, UMaterialInterface* Material)
    {
        auto* Part = Box(BowlingLane,Location,Size,Material,true);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        BowlingSolids.Add(Part);
        return Part;
    };
    Box(BowlingLane,{0,0,-5.0},{115,46,8},Cabinet);
    for (double Side : {-1.0,1.0})
    {
        Box(BowlingLane,{Side*38,0,-39},{7,40,62},Cabinet);
        Solid({0,Side*19.75,-2.15},{112,6.8,1.8},Rubber);
        Solid({0,Side*23.1,1.5},{114,1.35,8},Cabinet);
        Box(BowlingLane,{0,Side*23.1,5.51},{113,1.0,.22},Brass);
    }
    Solid({0,0,-.65},{112,32.6,1.3},LaneWood);
    SetContactMaterial(Solid({54.8,0,3.3},{2.4,45,10},Rubber),.58f,.03f);
    Solid({-55.5,0,1.5},{1,45,2.9},Cabinet);
    Box(BowlingLane,{-35,0,.035},{.38,32.4,.07},Inlay)->SetCastShadow(false);
    for (int32 Lane = 0; Lane < BowlingLaneCount; ++Lane)
    {
        const double Y = (Lane-2)*7.8;
        const FVector2D Ring[] = {{1.73,.04},{1.63,.17},{1.24,.17},{1.14,.04}};
        Lathe(BowlingLane,{-46,Y,0},Ring,Brass)->SetCastShadow(false);
        Cylinder(BowlingLane,{-17+2*(2-FMath::Abs(Lane-2)),Y*.72,.07},.46f,.12f,Inlay)->SetCastShadow(false);
    }

    BowlingTitle = NewObject<UTextRenderComponent>(GetOwner());
    BowlingTitle->SetupAttachment(BowlingLane);
    BowlingTitle->SetRelativeLocationAndRotation({-57.1,0,5.7},FRotator(0,180,0));
    BowlingTitle->SetFont(LoadObject<UFont>(nullptr,TEXT("/Game/Fonts/WorkshopChinese.WorkshopChinese")));
    BowlingTitle->SetHorizontalAlignment(EHTA_Center);
    BowlingTitle->SetVerticalAlignment(EVRTA_TextCenter);
    BowlingTitle->SetWorldSize(4.7f);
    BowlingTitle->SetTextRenderColor(FColor(252,222,165));
    BowlingTitle->SetText(FText::FromString(TEXT("桌面保龄球")));
    BowlingTitle->SetCastShadow(false);
    BowlingTitle->RegisterComponent();

    const FVector2D PinProfile[] = {{0,0},{1.05,0},{1.37,.23},{1.66,.97},{1.80,2.25},
        {1.68,3.57},{1.25,4.53},{.82,5.36},{.68,6.24},{.81,6.98},{1.03,7.61},
        {.97,8.37},{.65,8.94},{.29,9.15},{0,9.19}};
    const FVector2D Collar[] = {{.81,5.44},{.75,5.57},{.70,5.79},{.69,5.94}};
    const FVector2D FineCollar[] = {{.70,6.18},{.70,6.30},{.74,6.43}};
    for (int32 Pin = 0; Pin < BowlingPinCount; ++Pin)
    {
        auto* Body = Lathe(BowlingLane,PinLocations[Pin],PinProfile,White,true);
        SetContactMaterial(Body,.39f,.19f);
        Body->SetMassOverrideInKg(NAME_None,.03f);
        Body->SetLinearDamping(.22f);
        Body->SetAngularDamping(.32f);
        Body->BodyInstance.bUseCCD = true;
        Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Lathe(Body,FVector::ZeroVector,Collar,Coral);
        Lathe(Body,FVector::ZeroVector,FineCollar,Coral);
        BowlingPins[Pin] = Body;
    }

    auto* Ball = NewObject<USphereComponent>(GetOwner());
    Ball->SetupAttachment(BowlingLane);
    Ball->SetSphereRadius(BallRadius);
    Ball->SetCollisionProfileName(TEXT("PhysicsActor"));
    Ball->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ball->BodyInstance.bUseCCD = true;
    Ball->RegisterComponent();
    Ball->SetRelativeLocation({-49,-20,1.1});
    Ball->SetMassOverrideInKg(NAME_None,.125f);
    Ball->SetLinearDamping(.18f);
    Ball->SetAngularDamping(.15f);
    SetContactMaterial(Ball,.34f,.12f);
    auto* Sphere = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Shape(Sphere,Ball,FVector::ZeroVector,FVector(2*BallRadius),Teal);
    const FVector2D Stripe[] = {{2.122,-.39},{2.155,-.22},{2.169,0},{2.155,.22},{2.122,.39}};
    Lathe(Ball,FVector::ZeroVector,Stripe,Brass)->SetRelativeRotation(FRotator(26,0,34));
    BowlingBall = Ball;
}

void UChildlikeToyScene::ResetBowlingPins()
{
    BowlingKnocked = 0;
    BowlingThrowsThisRack = 0;
    for (int32 Pin = 0; Pin < BowlingPinCount; ++Pin)
    {
        auto* Body = BowlingPins[Pin].Get();
        Body->SetSimulatePhysics(false);
        Body->AttachToComponent(BowlingLane,FAttachmentTransformRules::KeepWorldTransform);
        Body->SetRelativeLocationAndRotation(PinLocations[Pin]+FVector(0,0,.065),FRotator::ZeroRotator);
        Body->SetHiddenInGame(false,true);
        Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
}

void UChildlikeToyScene::OpenBowling()
{
    CloseBowling();
    bBowlingOpen = true;
    BowlingBall->SetHiddenInGame(true,true);
    BowlingRack = BowlingScore = BowlingRolls = BowlingLastHit = 0;
    BowlingTitle->SetHiddenInGame(true);
    ResetBowlingPins();
    for (const auto& Solid : BowlingSolids)
    {
        Solid->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    }
}

void UChildlikeToyScene::CloseBowling()
{
    if (!bBowlingOpen)
    {
        return;
    }
    bBowlingOpen = bBowlingRolling = false;
    BowlingTitle->SetHiddenInGame(false);
    BowlingBall->SetSimulatePhysics(false);
    BowlingBall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BowlingBall->AttachToComponent(BowlingLane,FAttachmentTransformRules::KeepWorldTransform);
    BowlingBall->SetRelativeLocationAndRotation({-49,-20,1.1},FRotator::ZeroRotator);
    BowlingBall->SetHiddenInGame(false,true);
    ResetBowlingPins();
    for (const auto& Solid : BowlingSolids)
    {
        Solid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
}

bool UChildlikeToyScene::RollBowlingBall(int32 Lane)
{
    if (!bBowlingOpen || bBowlingRolling || IsBowlingFinished() || Lane < 0 || Lane >= BowlingLaneCount)
    {
        return false;
    }
    if (BowlingThrowsThisRack == 2 || BowlingKnocked == AllPins)
    {
        ResetBowlingPins();
    }
    bBowlingRolling = true;
    BowlingSeconds = 0.0f;
    for (int32 Pin = 0; Pin < BowlingPinCount; ++Pin)
    {
        auto* Body = BowlingPins[Pin].Get();
        const bool bStanding = !(BowlingKnocked & (1u << Pin));
        Body->SetHiddenInGame(!bStanding,true);
        if (bStanding)
        {
            Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
            Body->SetSimulatePhysics(true);
            Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
            Body->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
        }
    }
    const FVector Start = GetBowlingLaunchPoint(Lane);
    const FVector Aim = FVector(1.0,(2-Lane)*.054,0).GetSafeNormal();
    BowlingBall->SetWorldLocationAndRotation(Start,FQuat::Identity,false,nullptr,ETeleportType::TeleportPhysics);
    BowlingBall->SetHiddenInGame(false,true);
    BowlingBall->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    BowlingBall->SetSimulatePhysics(true);
    BowlingBall->SetPhysicsLinearVelocity(Aim*176.0);
    BowlingBall->SetPhysicsAngularVelocityInRadians(FVector::CrossProduct(FVector::UpVector,Aim)*(176.0/BallRadius));
    return true;
}

void UChildlikeToyScene::UpdateBowling(float Dt)
{
    if (!bBowlingRolling)
    {
        return;
    }
    BowlingSeconds += Dt;
    if (BowlingSeconds < 2.4f)
    {
        return;
    }
    bool bMoving = false;
    for (int32 Pin = 0; Pin < BowlingPinCount; ++Pin)
    {
        bMoving |= !(BowlingKnocked & (1u << Pin)) && BowlingPins[Pin]->GetPhysicsLinearVelocity().SizeSquared() > 16.0;
    }
    if (bMoving && BowlingSeconds < 4.5f)
    {
        return;
    }

    bBowlingRolling = false;
    ++BowlingRolls;
    ++BowlingThrowsThisRack;
    BowlingLastHit = 0;
    BowlingBall->SetSimulatePhysics(false);
    BowlingBall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BowlingBall->SetHiddenInGame(true,true);
    for (int32 Pin = 0; Pin < BowlingPinCount; ++Pin)
    {
        auto* Body = BowlingPins[Pin].Get();
        if (BowlingKnocked & (1u << Pin))
        {
            continue;
        }
        const FVector OnLane = BowlingLane->GetComponentTransform().InverseTransformPosition(Body->GetComponentLocation());
        const bool bFallen = Body->GetUpVector().Z < .68 || OnLane.Z < -.7
            || FMath::Abs(OnLane.Y) > 15.8 || OnLane.X > 53.0;
        Body->SetSimulatePhysics(false);
        Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if (bFallen)
        {
            BowlingKnocked |= 1u << Pin;
            ++BowlingLastHit;
        }
    }
    BowlingScore += BowlingLastHit;
    if (BowlingThrowsThisRack == 2 || BowlingKnocked == AllPins)
    {
        ++BowlingRack;
    }
}
