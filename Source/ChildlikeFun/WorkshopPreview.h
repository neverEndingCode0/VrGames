#pragma once

#include "GameFramework/Actor.h"
#include "WorkshopPreview.generated.h"

class UChildlikeToyScene;

UCLASS()
class AWorkshopPreview : public AActor
{
    GENERATED_BODY()

public:
    AWorkshopPreview();

#if WITH_EDITOR
    virtual void PostRegisterAllComponents() override;
#endif

private:
    UPROPERTY()
    TObjectPtr<UChildlikeToyScene> Toys;

#if WITH_EDITORONLY_DATA
    bool bPreviewBuilt = false;
#endif
};
