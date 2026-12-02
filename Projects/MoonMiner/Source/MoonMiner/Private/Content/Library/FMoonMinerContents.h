#pragma once

#include "Content/Data/FMoonMinerContent.h"
#include "CoreMinimal.h"

// Loads Moon Miner's art and sound from the project's startup data, and finds pieces of it
class FMoonMinerContents final
{
public: // Functions
    FMoonMinerContents() = delete;

    /** Checks every texture and prefab, and loads every font and sound that the startup data names. Fails with every missing or wrong entry at once */
    [[nodiscard]] static TResult<FMoonMinerContent> Load(class MApplication& Application);

    /** Content's sprite of a rock of Size */
    [[nodiscard]] static FAssetId GetRockSprite(const FMoonMinerContent& Content, ERockSize Size);
};
