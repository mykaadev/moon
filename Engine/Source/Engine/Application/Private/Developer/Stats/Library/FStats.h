#pragma once

#include "CoreMinimal.h"
#include "Developer/Stats/Data/FStatRow.h"
#include "Developer/Stats/Data/FStatsCorner.h"

// The Stats panel's and the stats corner's work: the program's frame timings and counters as text
class FStats final
{
public: // Functions
    FStats() = delete;

    /** The stat rows: frame rate and time, frames, fixed step, window, UI scale and build */
    [[nodiscard]] static TArray<FStatRow> GetRows(const class MFrameClock& Clock, const class MSettings& Settings, const class MRenderer& Renderer, float UIScale);

    /** The lines that Corner asks for; PausedLine is the last of the frame times while the trace does not record */
    [[nodiscard]] static TArray<FString> GetCornerLines(const FStatsCorner& Corner, const class MFrameClock& Clock, const class MSettings& Settings);

    /** The corner's line that tells the frame times stand still */
    static constexpr FStringView PausedLine = "Insights paused";
};
