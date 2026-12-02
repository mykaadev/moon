#pragma once

#include "CoreMinimal.h"

// The 2D plane of a scene
enum class EScenePlane : uint8
{
    TopDown, // the world's XY plane, seen from above
    Side,    // the world's YZ plane, seen from the front
};

