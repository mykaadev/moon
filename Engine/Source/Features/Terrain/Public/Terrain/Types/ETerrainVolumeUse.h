#pragma once

#include "Core/CoreMinimal.h"

// What a volume does to the ground
enum class ETerrainVolumeUse : uint8
{
    Dig, // Takes the ground away: a cave, a tunnel
    Add, // Adds ground: an arch, a rock that hangs over
};
