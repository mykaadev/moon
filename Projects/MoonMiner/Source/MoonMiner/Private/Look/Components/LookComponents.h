#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"

// Where a rock's ore crystal is: a child entity that shrinks as the rock loses ore
struct FMoonMinerCrystalComponent final
{
    /** The crystal's entity */
    MEntity Crystal{};
};
