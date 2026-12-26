#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FQuat.h"

// A flat surface that a depth check knows the place of
struct FDepthCheckSurface final
{
    /** A point on it, in the world */
    MPROPERTY(EditAnywhere, Units("cm"))
    FVector Point;

    /** The direction it faces */
    MPROPERTY(EditAnywhere)
    FVector Normal = FVector(0.0f, 0.0f, 1.0f);
};

// On a camera: paints each pixel by whether post processes find the scene where it really is. Green is right, by surface;
// blue has nothing; red, orange, yellow and purple are wrong. See DepthCheck.slang
struct CDepthCheckComponent final
{
    /** The surfaces that the camera sees, and no others */
    MPROPERTY(EditAnywhere)
    FDepthCheckSurface First;

    MPROPERTY(EditAnywhere)
    FDepthCheckSurface Second;

    MPROPERTY(EditAnywhere)
    FDepthCheckSurface Third;

    /** How far from them a place may be */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Allowed = 0.1f;
};
