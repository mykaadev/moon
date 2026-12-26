#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FTransform.h"

// A collider that a cloth meets during a step
struct FClothBody final
{
    /** Where its center was when the step began, and where it is at the end */
    FTransform Before;
    FTransform Now;

    /** Half the size of a box; zero for one that is round */
    FVector HalfSize;

    /** The radius of a ball or a capsule, and how far its two ends are from the center along Z */
    float Radius = 0.0f;
    float HalfLength = 0.0f;
};
