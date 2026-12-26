#pragma once

#include "Application/Stats/Types/FStatRow.h"
#include "Application/Stats/Types/FStatsCorner.h"
#include "Core/CoreMinimal.h"

// The Stats panel's and the stats corner's work: the program's frame timings and counters as text
class LStatsLibrary final
{
public: // Functions
    LStatsLibrary() = delete;

    /** The stat rows: frame rate and time, frames, fixed step, window, UI scale and build */
    [[nodiscard]] static TArray<FStatRow> GetRows(const class MFrameClock& Clock, const class MSettingRegistry& Settings, const class MRenderer& Renderer, float UIScale);

    /** The lines that Corner asks for; PausedLine is the last of the frame times while the trace does not record */
    [[nodiscard]] static TArray<FString> GetCornerLines(const FStatsCorner& Corner, const class MFrameClock& Clock, const class MSettingRegistry& Settings);

    /** The corner's line that tells the frame times stand still */
    static constexpr FStringView PausedLine = "Insights paused";
};
