#pragma once

#include "CoreMinimal.h"
#include "Developer/Stats/Data/FStatRow.h"

// The Stats panel's work: the rows of the program's frame timings and counters
class FStats final
{
public: // Functions
    FStats() = delete;

    /** The stat rows: frame rate and time, frames, fixed step, window, UI scale and build */
    [[nodiscard]] static TArray<FStatRow> GetRows(const class MFrameClock& Clock, const class MSettings& Settings, const class MRenderer& Renderer, float UIScale);
};
