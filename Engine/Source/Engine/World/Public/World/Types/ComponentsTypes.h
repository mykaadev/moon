#pragma once

#include "Core/CoreMinimal.h"

// How two values are compared
enum class EComparison : uint8
{
    Equal,    // both are the same
    NotEqual, // they differ
    More,     // the first is larger
    Less,     // the first is smaller
    AtLeast,  // the first is larger, or both are the same
    AtMost,   // the first is smaller, or both are the same
};

// The 2D plane of a scene
enum class EScenePlane : uint8
{
    TopDown, // the world's XY plane, seen from above
    Side,    // the world's YZ plane, seen from the front
};

// How a scene orders sprites of the same draw order
enum class ESpriteSort : uint8
{
    DrawOrder,          // the draw order alone: of equal ones, those that share a texture together, then the older first
    DrawOrderThenHeight, // then lower on the screen on top, as in a top-down role-playing game
};

// How a camera projects the world onto the screen
enum class ECameraProjection : uint8
{
    Orthographic, // flat: things keep their size at any distance, as in 2D
    Perspective,  // far things look smaller, as in 3D
};

// How a camera turns scene light into display colors
enum class ETonemapper : uint8
{
    AgX,        // bright colors fade to white smoothly, as film does
    PbrNeutral, // colors stay true up to bright highlights, for products and materials
};

// How a point or spot light shines in a 2D scene, where it hangs in front of the plane that all of the scene is on
struct FFlatLightSettings final
{
    /** True when what is solid casts shadows in its light */
    MPROPERTY(EditAnywhere, Tooltip("What is solid, such as 2D colliders, casts shadows in its light"))
    bool bCastShadows = true;

    /** How wide the lamp is, in centimeters: the wider, the softer its shadows */
    MPROPERTY(EditAnywhere, Units("cm"), ClampMin(0.0f), EditCondition("bCastShadows"), Tooltip("How wide the lamp is. A wider one has softer shadows"))
    float Size = 20.0f;

    /** How far in front of the plane it hangs, in centimeters: the farther, the wider and the more even its light */
    MPROPERTY(EditAnywhere, Units("cm"), ClampMin(1.0f), Tooltip("How far in front of the scene it hangs. A greater height gives a wider and more even light"))
    float Height = 50.0f;

    [[nodiscard]] bool operator==(const FFlatLightSettings& Other) const = default;
};

// How a camera exposes scene light and turns it into display colors
struct FExposureSettings final
{
    /** True to follow the brightness of what it sees, as an eye does */
    MPROPERTY(EditAnywhere)
    bool bAutomatic = true;

    /** Exposure value at ISO 100 when not automatic: 15 sunny, 7 lit room, -2 moonlight */
    MPROPERTY(EditAnywhere, EditCondition("!bAutomatic"), ClampMin(-10.0f), ClampMax(25.0f))
    float ExposureValue = 15.0f;

    /** Stops brighter (above 0) or darker (below 0), automatic or not */
    MPROPERTY(EditAnywhere)
    float Compensation = 0.0f;

    /** The darkest exposure value that automatic exposure goes to */
    MPROPERTY(EditAnywhere, Advanced, EditCondition("bAutomatic"), ClampMin(-10.0f), ClampMax(25.0f))
    float MinimumExposureValue = -4.0f;

    /** The brightest exposure value that automatic exposure goes to */
    MPROPERTY(EditAnywhere, Advanced, EditCondition("bAutomatic"), ClampMin(-10.0f), ClampMax(25.0f))
    float MaximumExposureValue = 18.0f;

    /** How fast automatic exposure follows a change, per second */
    MPROPERTY(EditAnywhere, Advanced, EditCondition("bAutomatic"), ClampMin(0.01f))
    float AdaptationSpeed = 1.5f;

    /** How scene light becomes display colors */
    MPROPERTY(EditAnywhere, Advanced)
    ETonemapper Tonemapper = ETonemapper::AgX;
};

// How the sun's shadows are drawn
struct FShadowSettings final
{
    /** How far from the camera shadows reach, in centimeters */
    MPROPERTY(EditAnywhere, Units("cm"), ClampMin(100.0f))
    float Distance = 20000.0f;

    /** How many shadow texels a pixel gets across: 1 is as sharp as the screen, and less is softer and costs less */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), ClampMax(4.0f))
    float Sharpness = 1.0f;

    /** Moves surfaces toward the sun before shadow tests, in shadow texels */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f))
    float DepthBias = 0.5f;

    /** Moves surfaces out along normals before shadow tests, in shadow texels */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f))
    float NormalBias = 0.5f;
};
