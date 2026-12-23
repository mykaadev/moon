#pragma once

#include "CoreMinimal.h"

// The stats in the top-right corner of the game
class SStatsCorner final
{
public: // Functions
    SStatsCorner() = delete;

    /** Draws Lines in a corner as wide as the longest one */
    static void Draw(TArrayView<const FString> Lines);
};
