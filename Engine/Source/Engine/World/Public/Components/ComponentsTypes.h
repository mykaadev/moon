#pragma once

#include "CoreMinimal.h"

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

// How a camera exposes scene light and turns it into display colors
struct FExposureSettings final
{
    /** True to follow the brightness of what it sees, as an eye does */
    MPROPERTY(EditAnywhere)
    bool bAutomatic = true;

    /** The exposure value at ISO 100 when not automatic: 15 for a sunny day, 12 for overcast, 7 for a lit room, -2 for moonlight; from a moonless night to well past sunlit snow */
    MPROPERTY(EditAnywhere, ClampMin(-10.0f), ClampMax(25.0f))
    float ExposureValue = 15.0f;

    /** Stops brighter (above 0) or darker (below 0), automatic or not */
    MPROPERTY(EditAnywhere)
    float Compensation = 0.0f;

    /** The darkest exposure value that automatic exposure goes to */
    MPROPERTY(EditAnywhere, ClampMin(-10.0f), ClampMax(25.0f))
    float MinimumExposureValue = -4.0f;

    /** The brightest exposure value that automatic exposure goes to */
    MPROPERTY(EditAnywhere, ClampMin(-10.0f), ClampMax(25.0f))
    float MaximumExposureValue = 18.0f;

    /** How fast automatic exposure follows a change, per second */
    MPROPERTY(EditAnywhere, ClampMin(0.01f))
    float AdaptationSpeed = 1.5f;

    /** How scene light becomes display colors */
    MPROPERTY(EditAnywhere)
    ETonemapper Tonemapper = ETonemapper::AgX;
};

// How the sun's cascaded shadows are cut into cascades and drawn
struct FShadowSettings final
{
    /** How far from the camera shadows reach, in centimeters: about 20000 for a street, 200000 for a valley */
    MPROPERTY(EditAnywhere, ClampMin(100.0f))
    float Distance = 20000.0f;

    /** How many cascades split that distance; more keep near shadows sharp further out */
    MPROPERTY(EditAnywhere, ClampMin(1), ClampMax(4))
    int32 CascadeCount = 4;

    /** How the cascades split it: 0 into even lengths, 1 into lengths that grow by the same factor, keeping more detail near the camera */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f))
    float CascadeDistribution = 0.8f;

    /** Texels across each cascade's shadow map */
    MPROPERTY(EditAnywhere, ClampMin(256), ClampMax(4096))
    int32 Resolution = 2048;

    /** Moves surfaces toward the sun before they are tested, in shadow texels: more removes stripes on lit surfaces, too much lifts shadows off their casters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float DepthBias = 1.0f;

    /** Moves surfaces out along their normals before they are tested, in shadow texels: more removes stripes on slanted surfaces */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float NormalBias = 1.5f;
};
