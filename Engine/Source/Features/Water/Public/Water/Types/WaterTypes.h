#pragma once

#include "Core/CoreMinimal.h"
#include "World/Splines/Objects/MSplinePath.h"

// A place on the surface of water
struct FWaterSurface final
{
    /** Where the surface is */
    FVector Location;

    /** The way it faces, waves left out */
    FVector Normal = FVector::Up();

    /** How fast it flows, in centimeters per second */
    FVector Velocity;

    /** How deep the point that was asked for is under it, in centimeters; 0 over it. In a 2D scene seen from above, how far the point is from
     * the shore */
    float Depth = 0.0f;
};

// Where water is cut through from its surface to its bottom, as a 2D scene sees it from the side
struct FWaterCut final
{
    FVector Surface;
    FVector Bottom;
};

// What the entity of a water body gives to it
struct FWaterSource final
{
    /** The entity's spline, in its own space; empty without one */
    MSplinePath Spline;

    /** How much higher its surface is than the entity or the spline */
    float Level = 0.0f;

    /** How fast the water flows, in centimeters per second */
    float Flow = 0.0f;

    /** How fast it falls faster, in centimeters per second squared */
    float Gravity = 980.0f;
};
