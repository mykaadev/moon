#pragma once

#include "Content/Data/FMoonMinerContent.h"
#include "CoreMinimal.h"

// Loads the HUD's arrow and fonts, and the start and end sounds
class FMoonMinerContents final
{
public: // Functions
    FMoonMinerContents() = delete;

    /** Loads the arrow, the fonts and the sounds that View names, from Assets */
    [[nodiscard]] static TResult<FMoonMinerContent> Load(class MAssetManager& Assets, const struct FMoonMinerViewComponent& View);
};
