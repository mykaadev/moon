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
};

// What the entity of a water body gives to it
struct FWaterSource final
{
    /** The entity's spline, in its own space; empty without one */
    MSplinePath Spline;

    /** How fast the water flows, in centimeters per second */
    float Flow = 0.0f;

    /** How fast it falls faster, in centimeters per second squared */
    float Gravity = 980.0f;
};
