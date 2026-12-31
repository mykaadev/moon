#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// What the mouse takes hold of on a spline
enum class ESplineHandle : uint8
{
    None,
    Point, // A point, which moves
    Width, // An end of the line across the selected point, which sets its width
    Curve, // The line between two points, where a new point can go
};

// A handle under the mouse
struct FSplineSpot final
{
    /** What it is */
    ESplineHandle Handle = ESplineHandle::None;

    /** The point, or the one before the place on the curve */
    int32 Point = IndexNone;

    /** Where it is, in the world */
    FVector Location;

    /** How wide the spline is on the curve there, as its points say it */
    float Width = 0.0f;
};

// What the Spline panel remembers
struct FSplinePanelData final
{
    /** The entity whose spline has handles; invalid for none */
    FEntity Entity;

    /** The selected point; IndexNone for none */
    int32 Point = IndexNone;

    /** The handle under the mouse */
    FSplineSpot Hover;

    /** While drawing: where a click puts the next point */
    TOptional<FVector> Next;
};
