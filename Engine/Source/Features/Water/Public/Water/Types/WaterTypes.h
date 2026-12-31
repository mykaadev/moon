#pragma once

#include "Core/CoreMinimal.h"
#include "World/Splines/Objects/MSplinePath.h"
#include "World/Types/FEntity.h"

// A place on the surface of water
struct FWaterSurface final
{
    /** The entity of the water */
    FEntity Water;

    /** Where the surface is */
    FVector Location;

    /** The way it faces, waves left out */
    FVector Normal = FVector::Up();

    /** How fast it flows, in centimeters per second */
    FVector Velocity;

    /** How deep the point that was asked for is under it, in centimeters; 0 over it. In a 2D scene seen from above, how far the point is from
     * the shore */
    float Depth = 0.0f;

    /** Where that is on the water as its waves count it, in centimeters: across the flow, then along it */
    FVector2 Along;
};

// How something came into water
struct FWaterTouch final
{
    /** The entity of the water */
    FEntity Water;

    /** Where it broke the surface, in the world */
    FVector Location;

    /** How fast it came, next to how the water flows, in centimeters per second. Its Z is below 0 for what falls in */
    FVector Velocity;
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

    /** The same seen from above, without places that lie on one another, and its lowest point. Empty when it goes around nothing */
    TArray<FVector2> Outline;
    float OutlineHeight = 0.0f;

    /** The box around the spline seen from above, as wide as its points say */
    FVector2 Min;
    FVector2 Max;

    /** How much higher its surface is than the entity or the spline */
    float Level = 0.0f;

    /** How fast the water flows, in centimeters per second */
    float Flow = 0.0f;

    /** How fast it falls faster, in centimeters per second squared */
    float Gravity = 980.0f;
};
