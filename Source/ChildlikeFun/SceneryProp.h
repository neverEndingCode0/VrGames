#pragma once

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"

// Imported art keeps its authored pivot, UVs and original material slots.
inline UStaticMeshComponent* PlaceSceneryProp(USceneComponent* Parent, const TCHAR* Asset,
    FVector Position, float Yaw, float Scale)
{
    auto* Mesh = LoadObject<UStaticMesh>(nullptr, Asset);
    if (!ensure(Mesh))
    {
        return nullptr;
    }
    auto* Part = NewObject<UStaticMeshComponent>(Parent->GetOwner());
    Part->SetupAttachment(Parent);
    Part->SetStaticMesh(Mesh);
    Part->SetRelativeLocationAndRotation(Position, FRotator(0, Yaw, 0));
    Part->SetRelativeScale3D(FVector(Scale));
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetCanEverAffectNavigation(false);
    Part->RegisterComponent();
    return Part;
}
