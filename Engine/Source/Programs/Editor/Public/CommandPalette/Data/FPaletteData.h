#pragma once

#include "Assets/FAssetId.h"
#include "CommandPalette/CommandPaletteTypes.h"
#include "CoreMinimal.h"

// The command palette's state
struct FPaletteData final
{
    /** True when the palette must open in the next frame */
    bool bOpenNext = false;

    /** True when the search must take the keyboard */
    bool bFocusSearch = false;

    /** The search text */
    FString Query;

    /** The rows of the search, found again only when it changes */
    TArray<FPaletteItem> Items;

    /** True when the rows must be found again */
    bool bStale = true;

    /** The index of the chosen row */
    int32 Chosen = 0;

    /** True in the frame after the arrow keys moved the choice */
    bool bMoved = false;

    /** The ids of the commands that ran from here, newest first */
    TArray<FString> Ran;

    /** The lines that ran from here, newest first */
    TArray<FString> Lines;

    /** The assets that were opened, newest first */
    TArray<FAssetId> Recent;

    /** True once Recent was read from the user's file */
    bool bRecentRead = false;
};
