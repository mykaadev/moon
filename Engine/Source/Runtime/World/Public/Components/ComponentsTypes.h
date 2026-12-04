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
