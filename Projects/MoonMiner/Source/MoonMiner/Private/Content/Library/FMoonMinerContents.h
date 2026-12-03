#pragma once

#include "Content/Data/FMoonMinerContent.h"
#include "CoreMinimal.h"

// Loads Moon Miner's art and sound from the project's startup data, and finds pieces of it
class FMoonMinerContents final
{
public: // Functions
    FMoonMinerContents() = delete;

    /** Loads every texture, font and sound that the startup data names. Fails with every missing or wrong entry at once */
    [[nodiscard]] static TResult<FMoonMinerContent> Load(class MApplication& Application);
};
