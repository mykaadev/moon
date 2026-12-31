#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FLinearColor.h"
#include "Rendering/Types/FFlatFog.h"
#include "World/Types/FScenePlane.h"

// A light in front of the plane of a 2D scene
struct FFlatLight final
{
    /** Where it is on the plane, in centimeters, and how far off the plane, which places its cone */
    FVector2 Position;
    float Depth = 0.0f;

    /** How far it reaches along the plane, in centimeters */
    float Range = 0.0f;

    /** The way it shines: right and up on the plane, then off it */
    FVector Direction = FVector(1.0f, 0.0f, 0.0f);

    /** How far in front of the plane it hangs, which spreads its light, and how wide it is, both in centimeters */
    float Height = 50.0f;
    float Size = 20.0f;

    /** Its brightness along its axis in candela, times its color */
    FLinearColor Intensity;

    /** The cosines of the angles from its axis inside which it shines fully, and where its light ends; below -1 for a point light */
    float CosInner = -1.0f;
    float CosOuter = -2.0f;

    /** Where in FFlatLights::Closeness its own start; IndexNone for a light without shadows */
    int32 FirstCloseness = IndexNone;
};

// What lights the sprites of a 2D scene in one view
struct FFlatLights final
{
    /** How many ways around it a light with shadows looks, a power of two */
    static constexpr int32 Ways = 1024;

    /** The plane that the sprites are on, and the part of it that the view sees */
    FScenePlane Plane;
    FVector2 Min;
    FVector2 Max;

    /** The fog of the scene, which they light too; unset for none */
    TOptional<FFlatFog> Fog;

    /** The light that falls everywhere from all sides, in lux */
    FLinearColor Even = FLinearColor(0.0f, 0.0f, 0.0f, 1.0f);

    /** The light of the sun, in lux, which falls everywhere too, and the way to it along the plane: 1 long for a sun at the side, 0 for one in front */
    FLinearColor Sun = FLinearColor(0.0f, 0.0f, 0.0f, 0.0f);
    FVector2 ToSun;

    /** What the light in lux is multiplied by: 1 then shows a sprite as its texture is */
    float Exposure = 1.0f;

    /** The lights that reach the view */
    TArray<FFlatLight> Each;

    /** For each light with shadows, how close to it the first solid thing ends in each of the Ways, counterclockwise from the right of the plane,
     * and after those how close the first one starts. Close is 1 over the distance in centimeters, and 0 where nothing stands: along a straight
     * side it changes evenly from way to way */
    TArray<float> Closeness;
};
