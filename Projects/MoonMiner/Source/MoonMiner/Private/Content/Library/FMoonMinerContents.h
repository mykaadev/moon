#pragma once

#include "Content/Data/FMoonMinerContent.h"
#include "CoreMinimal.h"

// Loads the HUD's arrow and fonts, and the start and end sounds
class FMoonMinerContents final
{
public: // Functions
    FMoonMinerContents() = delete;

    /** Loads the arrow, the fonts and the sounds that View names, through Application */
    [[nodiscard]] static TResult<FMoonMinerContent> Load(class MApplication& Application, const struct FMoonMinerViewComponent& View);
};
