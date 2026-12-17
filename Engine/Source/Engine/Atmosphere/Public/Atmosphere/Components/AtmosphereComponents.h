#pragma once

#include "CoreMinimal.h"
#include "Math/FColor.h"
#include "Reflection/PropertyMarkers.h"

// The air around the world, which the Directional Light on the same entity shines through: the sky's
// colors, and the light they give the scene, follow from where that sun stands. The ground is at the
// entity's height. A scene has one
//
//     Sky.AddComponent<FDirectionalLightComponent>();
//     Sky.AddComponent<FSkyComponent>().Haze = 3.0f;
struct MSTRUCT(DisplayName("Sky"), Tooltip("A sky with real colors. It needs a Directional Light on the same entity: rotate it to change the time of day. The ground is at the entity's height")) FSkyComponent final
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
    MPROPERTY(EditAnywhere, Tooltip("The color of the light that the ground sends back up, and of the ground itself with Show Ground. Alpha is ignored"))
    FColor GroundColor = FColor::FromHex(0x6C6C6C);

    /** True to draw the planet's ground below the horizon */
    MPROPERTY(EditAnywhere, Tooltip("Draws the planet's ground below the horizon, for views from high up and from space. Without it the sky goes on "
                "down behind the level"))
    bool bShowGround = false;

    /** True to fade far meshes into the sky */
    MPROPERTY(EditAnywhere, Tooltip("Fades far meshes into the color of the sky behind them. Haze makes it stronger"))
    bool bFadeDistance = true;
};

// The stars behind a Sky: the constellations in their real places, thousands of dim stars, and the Milky Way. They come out
// as the sky gets dark, and always show from space. The entity's rotation turns them all. A scene has one
//
//     Stars.AddComponent<FStarsComponent>().MilkyWay = 0.5f;
struct MSTRUCT(DisplayName("Stars"), Tooltip("The stars and the Milky Way behind a Sky. They come out as the sky gets dark. Rotate the entity to turn them: its up arrow points at the pole star")) FStarsComponent final
{
    /** How bright the stars are */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(10.0f), Tooltip("How bright the stars are on the screen"))
    float Brightness = 1.0f;

    /** How bright the Milky Way is */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(10.0f), Tooltip("How bright the Milky Way is on the screen. 0 for none"))
    float MilkyWay = 1.0f;
};

// The moon in front of a Sky, its light coming along the entity's forward arrow, as with a Directional Light. The Sky's sun
// lights it, so its phase follows from where both are. While the sun is down it lights the scene, with the shadow settings
// of the sun. A scene has one
//
//     Moon.AddComponent<FMoonComponent>().Size = 1.0f;
struct MSTRUCT(DisplayName("Moon"), Tooltip("The moon of a Sky. Its light comes along the entity's forward arrow, as with a Directional Light, and lights the scene while the sun is down. Its phase follows from where the sun is: opposite the sun it is full")) FMoonComponent final
{
    /** How large it is, as times the real one */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), ClampMax(50.0f),
        Tooltip("How large the moon looks, as times the real one, which is small on a screen. It does not change its light"))
    float Size = 2.0f;

    /** Its light on the ground when it is full and overhead, in lux */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("The light on the ground of a full moon overhead, in lux. The real one gives 0.3. Other phases give much less"))
    float Illuminance = 0.3f;

    /** The color of its light */
    MPROPERTY(EditAnywhere, Tooltip("The color of the moon and its light. Alpha is ignored"))
    FColor Color = FColor::FromHex(0xD6E2FF);
};

// A layer of clouds in a Sky, lit by its sun or its moon. They move along the entity's forward arrow while the game runs. The
// ground they are counted from is at the entity's height, as the Sky's is. A scene has one
//
//     Clouds.AddComponent<FCloudsComponent>().Coverage = 0.7f;
struct MSTRUCT(DisplayName("Clouds"), Tooltip("A layer of clouds in a Sky. They move along the entity's forward arrow while the game runs. Their height is counted from the entity's")) FCloudsComponent final
{
    /** How much of the sky they cover, from 0 to 1 */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f), Tooltip("How much of the sky they cover: 0 is clear, 1 is closed"))
    float Coverage = 0.4f;

    /** How high their flat bottoms are above the entity, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("How high their flat bottoms are above the entity"))
    float Height = 150000.0f;

    /** How high the tallest get above their bottoms, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(10000.0f), Units("cm"), Tooltip("How high the tallest clouds get above their bottoms"))
    float Thickness = 150000.0f;

    /** How thick they are, as times the usual */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(10.0f), Tooltip("How much light they take: less than 1 is a thin veil, more is a dark storm"))
    float Density = 1.0f;

    /** How large each one is, as times the usual */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), ClampMax(10.0f), Tooltip("How large each cloud is, as times the usual"))
    float Size = 1.0f;

    /** How fast they move along the entity's forward arrow, in centimeters per second */
    MPROPERTY(EditAnywhere, Units("cm/s"), Tooltip("How fast they move along the entity's forward arrow while the game runs. They stand still in the editor"))
    float Wind = 1000.0f;

    /** True to throw soft shadows on the level */
    MPROPERTY(EditAnywhere, Tooltip("Throws the soft shadows of the clouds on the level and into the fog"))
    bool bCastShadows = true;
};

// Fog over a level, lit by its sun and its sky. It is evenly thick below the entity's height and thins out above it. A
// scene has one
//
//     Fog.AddComponent<FFogComponent>().Visibility = 20000.0f;
struct MSTRUCT(DisplayName("Fog"), Tooltip("Fog over the whole level, lit by its sun and its sky. It is evenly thick below the entity's height and thins out above it")) FFogComponent final
{
    /** How far you can see in it, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(100.0f), Units("cm"),
        Tooltip("How far you can see where the fog is thickest: 1000000 is haze, 100000 is mist, 10000 is thick fog"))
    float Visibility = 100000.0f;

    /** How fast it thins out above the entity, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(10.0f), Units("cm"),
        Tooltip("How fast the fog thins out above the entity: at this height a third is left, at three times it almost nothing"))
    float Height = 1000.0f;

    /** The color of the light it sends on */
    MPROPERTY(EditAnywhere, Tooltip("The color of the light that the fog sends on: white for water, gray for smoke, brown for dust. Alpha is ignored"))
    FColor Color = FColor::White();

    /** True to let the sun's shadows cut beams out of it */
    MPROPERTY(EditAnywhere, Tooltip("Lets the shadows of the sun cut beams out of the fog, as far as the shadow Distance of the Directional Light. Without it the fog in front of near objects is lit evenly"))
    bool bLightShafts = true;
};
