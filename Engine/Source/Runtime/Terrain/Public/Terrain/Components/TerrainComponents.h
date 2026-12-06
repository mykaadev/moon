#pragma once

#include "CoreMinimal.h"
#include "Reflection/PropertyMarkers.h"
#include "Terrain/TerrainTypes.h"

// A flat area on the ground: a circle around the entity, stretched along its forward axis into
// a strip with round ends. A Clear area keeps every scatter out, thinning it over Falloff; a
// Hole area, placed under a terrain, cuts the terrain's ground away inside it
//
//     Road.Add<FAreaComponent>({.Radius = 400.0f, .Length = 6000.0f, .Falloff = 300.0f});
//     CaveMouth.SetParent(Terrain);
//     CaveMouth.Add<FAreaComponent>({.Radius = 800.0f, .Use = EAreaUse::Hole});
struct MSTRUCT(DisplayName("Area")) FAreaComponent final
{
    /** The radius of the circle, or half the strip's width, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Radius = 1000.0f;

    /** How far the strip goes along the entity's forward axis, in centimeters; 0 for a circle */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Length = 0.0f;

    /** How far past the edge a scatter thins back to its full density, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), EditCondition("Use == Clear"), Tooltip("How far past the edge scatters thin back to their full density"))
    float Falloff = 0.0f;

    /** What the area does */
    MPROPERTY(EditAnywhere, Tooltip("Clear keeps scatters out; Hole cuts the ground of the terrain it hangs from"))
    EAreaUse Use = EAreaUse::Clear;
};
