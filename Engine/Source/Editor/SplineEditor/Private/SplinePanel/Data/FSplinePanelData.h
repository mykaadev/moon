#pragma once

#include "CoreMinimal.h"
#include "Splines/Components/SplineComponents.h"
#include "World/MEntity.h"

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

// A drag of a handle, from the press of the button to its release
struct FSplineDrag final
{
    /** What is dragged; None between drags */
    FSplineSpot Spot;

    /** Where the mouse took hold of it, on the ground or on the flat plane through the point */
    FVector Start;

    /** The sight line that it followed last; it stays put until this moves, whatever the ground does under it */
    FVector RayStart;
    FVector RayDirection;

    /** True when the point lay on the ground, so it stays on it */
    bool bOnGround = false;

    /** True once it moved, so a click changes nothing */
    bool bMoved = false;
};

// What the Spline panel remembers
struct FSplinePanelData final
{
    /** The entity whose spline has handles; invalid for none */
    MEntity Entity;

    /** The selected point; IndexNone for none */
    int32 Point = IndexNone;

    /** The handle under the mouse */
    FSplineSpot Hover;

    /** The drag going on */
    FSplineDrag Drag;

    /** While drawing: where a click puts the next point */
    TOptional<FVector> Next;

    /** True while the left button was down in the last frame */
    bool bWasHeld = false;
};
