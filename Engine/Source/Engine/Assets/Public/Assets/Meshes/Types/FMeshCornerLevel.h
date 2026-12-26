#pragma once

#include "Core/CoreMinimal.h"

// How many corners of a mesh with bones a view needs when it allows an error
struct FMeshCornerLevel final
{
    /** The error, in centimeters of the mesh */
    float Error = 0.0f;

    /** How many of the mesh's first corners are enough then */
    int32 CornerCount = 0;
};
