#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FColor.h"

// The air around the world, lit through the same entity's Directional Light; a scene has one
struct MSTRUCT(DisplayName("Sky"), Tooltip("A sky with real colors. It needs a Directional Light on the same entity: rotate it to change the time of day. The ground is at the entity's height")) CSkyComponent final
{
    /** How much air there is; 1 for the Earth */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(10.0f),
        Tooltip("How much air there is, as times the Earth's. More makes a deeper color and a redder sunset"))
    float AirDensity = 1.0f;

    /** How much dust and water the air carries; 1 for very clean air */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(50.0f),
        Tooltip("How much dust and water the air carries, as times very clean air's. More makes the sky near the sun whiter "
                "and the rest of the horizon grayer. You see about 200 km at 1, 65 km at 10 and 15 km at 50"))
    float Haze = 1.0f;

    /** The ground's color: how much of the sun's and the sky's light it sends back up */
    MPROPERTY(EditAnywhere, Advanced, Tooltip("The color of the light that the ground sends back up, and of the ground itself with Show Ground. Alpha is ignored"))
    FColor GroundColor = FColor::FromHex(0x6C6C6C);

    /** True to draw the planet's ground below the horizon */
    MPROPERTY(EditAnywhere, Advanced, Tooltip("Draws the planet's ground below the horizon, for views from high up and from space. Without it the sky goes on "
                "down behind the level"))
    bool bShowGround = false;

    /** True to fade far meshes into the sky */
    MPROPERTY(EditAnywhere, Tooltip("Fades far meshes into the color of the sky behind them. Haze makes it stronger"))
    bool bFadeDistance = true;
};
