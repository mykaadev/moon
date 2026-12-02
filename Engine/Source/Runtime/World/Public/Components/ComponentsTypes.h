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

