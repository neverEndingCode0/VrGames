#pragma once

#include "Math/Vector.h"

class USceneComponent;
class UProceduralMeshComponent;

FVector TransparentGripPinchOffset(int32 Index);
UProceduralMeshComponent* BuildTransparentGripHand(USceneComponent* Parent, int32 Index);
