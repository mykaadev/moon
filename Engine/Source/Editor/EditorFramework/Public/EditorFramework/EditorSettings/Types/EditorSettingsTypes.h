#pragma once

#include "Core/CoreMinimal.h"

// The configurations the editor builds a game in, named as the build tool takes them
enum class EBuildConfiguration : uint8
{
    Debug,
    Development,
    Shipping,
};

// How big the Content Browser's tiles are
enum class EContentTileSize : uint8
{
    Small,
    Medium,
    Large,
};
