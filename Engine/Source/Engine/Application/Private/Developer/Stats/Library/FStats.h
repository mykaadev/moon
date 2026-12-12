#pragma once

#include "CoreMinimal.h"
#include "Developer/Stats/Data/FStatRow.h"

// The Stats panel's work: the rows of the program's frame timings and counters
class FStats final
{
public: // Functions
    FStats() = delete;

    /** The rows of frame rate and time, frames, fixed step, window, UI scale and build, from Clock, Settings, Renderer and UIScale */
    [[nodiscard]] static TArray<FStatRow> GetRows(const class MFrameClock& Clock, const class MSettings& Settings, const class MRenderer& Renderer, float UIScale);
};
