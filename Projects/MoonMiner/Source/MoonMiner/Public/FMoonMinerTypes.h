#pragma once

#include "CoreMinimal.h"

// Registers Moon Miner's components, behaviors and scene settings
class FMoonMinerTypes final
{
public: // Functions
    FMoonMinerTypes() = delete;

    /** Registers the game's types with Types */
    static void Register(class MComponentRegistry& Types);
};
