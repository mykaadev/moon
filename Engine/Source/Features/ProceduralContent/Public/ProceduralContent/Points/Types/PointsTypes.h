#pragma once

#include "Core/CoreMinimal.h"

// One place where something may stand, as scatter makes them: trees, rocks, pickups, enemies. The steps after scatter
// change and remove points, and the caller makes something at each that is left
struct FProceduralPoint final
{
    /** Where it stands; Z is 0 from scatter on the ground plane */
    FVector Location;

    /** How far it is turned about up, in degrees */
    float Yaw = 0.0f;

    /** How much larger than usual it is */
    float Scale = 1.0f;

    /** How likely it is to stay, from 0 to 1, as a density gave it */
    float Density = 1.0f;

    /** The radius it keeps free, in centimeters, for pruning; 0 for a point that takes no room */
    float Extent = 0.0f;

    /** A random number of its own, the same each time, to pick a model or a color by */
    uint64 Seed = 0;
};

// Which points pruning keeps first when two crowd each other
enum class EPruneOrder : uint8
{
    LargestFirst,  // The point with the larger extent stays: big trees, then bushes between them
    SmallestFirst, // The point with the smaller extent stays
    InOrder,       // The point that comes first in the list stays
};

// How far points are moved, turned and sized at random
struct FPointJitter final
{
    /** The farthest a point moves along the ground */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Offset = 0.0f;

    /** The least turn about up */
    MPROPERTY(EditAnywhere, Units("\xC2\xB0"))
    float MinYaw = 0.0f;

    /** The most turn about up */
    MPROPERTY(EditAnywhere, Units("\xC2\xB0"))
    float MaxYaw = 360.0f;

    /** The smallest size, as a share of the usual size */
    MPROPERTY(EditAnywhere, ClampMin(0.01f))
    float MinScale = 1.0f;

    /** The largest size, as a share of the usual size */
    MPROPERTY(EditAnywhere, ClampMin(0.01f))
    float MaxScale = 1.0f;
};

// How likely a point at a place is to stay, from 0 to 1: a noise for forests, or 0 and 1 for a yes or no
using FPointDensity = TFunction<float(FVector2 Location)>;
