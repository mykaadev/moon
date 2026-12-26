#pragma once

#include "Core/CoreMinimal.h"

// The stats in the top-right corner of the game
class WStatsCornerWidget final
{
public: // Functions
    WStatsCornerWidget() = delete;

    /** Draws Lines in a corner as wide as the longest one */
    static void Draw(TArrayView<const FString> Lines);
};
