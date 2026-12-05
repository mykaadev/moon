#pragma once

#include "CoreMinimal.h"
#include "Rendering/Data/FDrawList.h"

// Picks the point and spot lights a view draws. A light is kept when the smallest ball around
// its reach meets the view; of those, only the nearest to the eye are kept, so every pixel's
// cost stays bounded:
//
//     float Planes[6][4];
//     Scene.ViewProjection.GetViewPlanes(Planes);
//     int32 Dropped = 0;
//     FLightCulling::Select(Scene.Lights, Planes, Dropped);
class FLightCulling final
{
public: // Functions
    FLightCulling() = delete;

    /** Keeps of Lights, placed relative to the eye, those that reach into the view whose planes, pointing in, are Planes: at most MaxLights, nearest the eye first, and of two as near the one added first. OutDropped counts those that reach into the view but are left out */
    static void Select(TArray<FDrawLight>& Lights, const float (&Planes)[6][4], int32& OutDropped);

    /** How far Light reaches, in centimeters: its range, or without one where it falls to 1 lux, at the square root of its candela in meters */
    [[nodiscard]] static float GetRange(const FRenderLight& Light);

    /** The smallest ball around the space Light reaches: a ball for a point light, the ball around its cone and the cap at its range for a spot light. XYZ is the center, W the radius */
    static void GetBounds(const FDrawLight& Light, float (&OutSphere)[4]);

public: // Variables
    /** The most lights one view draws */
    static constexpr int32 MaxLights = 32;
};
