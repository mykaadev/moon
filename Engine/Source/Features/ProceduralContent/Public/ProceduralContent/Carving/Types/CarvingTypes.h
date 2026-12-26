#pragma once

#include "Core/CoreMinimal.h"

// How a walk bores a winding tube: a cave, a river, a canyon, a road or a tunnel
struct FTubeSettings final
{
    /** How long the tube runs */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"))
    float Length = 20000.0f;

    /** How far apart its points are. Shorter is smoother and slower */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"))
    float Step = 200.0f;

    /** Its radius */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Radius = 300.0f;

    /** How much the radius swells and narrows along the way, as a share of Radius */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f))
    float RadiusVariation = 0.3f;

    /** The sharpest bend, in degrees for each meter it runs */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(90.0f), Units("\xC2\xB0"))
    float Turn = 6.0f;

    /** How far it runs before it bends the other way */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"))
    float BendLength = 4000.0f;

    /** How far up or down it may slope; 0 keeps it level, as a river or a canyon */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(89.0f), Units("\xC2\xB0"))
    float MaxPitch = 0.0f;

    /** How hard it bends toward where a steer points, in degrees for each meter */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(90.0f), Units("\xC2\xB0"))
    float Steering = 3.0f;

    /** Narrows both ends to a point instead of ending blunt */
    MPROPERTY(EditAnywhere)
    bool bTaper = true;
};

// One point of a tube: its middle and radius there
struct FTubePoint final
{
    /** The middle of the tube here */
    FVector Location;

    /** The radius here, in centimeters */
    float Radius = 0.0f;
};

// What the nearest part of a tube is to a point
struct FTubeNearest final
{
    /** How far the point is outside the tube, in centimeters; below 0 inside it */
    float Distance = 0.0f;

    /** How far along the tube the nearest part is, in centimeters from its start */
    float Along = 0.0f;

    /** The radius of the tube there */
    float Radius = 0.0f;

    /** The nearest point of the tube's middle line */
    FVector Middle;
};

// Where a walk wants to go from Location, such as downhill for a river; a zero vector leaves it to wander
using FTubeSteer = TFunction<FVector(const FVector& Location)>;

// True while a walk may go on past Point, such as until a river reaches the sea
using FTubeContinue = TFunction<bool(const FTubePoint& Point)>;
