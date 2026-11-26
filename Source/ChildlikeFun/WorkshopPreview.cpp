#include "WorkshopPreview.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "ToyScene.h"

AWorkshopPreview::AWorkshopPreview()
{
    bIsEditorOnlyActor = true;
    SetActorEnableCollision(false);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("WorkshopRoot")));
    Toys = CreateDefaultSubobject<UChildlikeToyScene>(TEXT("WorkshopToys"));
    Toys->PrimaryComponentTick.bStartWithTickEnabled = false;
}

#if WITH_EDITOR
void AWorkshopPreview::PostRegisterAllComponents()
{
    Super::PostRegisterAllComponents();
    if (!bPreviewBuilt && GetWorld()->WorldType == EWorldType::Editor)
    {
        bPreviewBuilt = true;
        Toys->Build(true);
    }
}
#endif
