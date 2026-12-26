#pragma once

#include "Application/CommandBar/Types/CommandBarTypes.h"
#include "Core/CoreMinimal.h"

// The command bar's state
struct FCommandBarData final
{
    /** True while the bar takes typing and shows its rows */
    bool bOpen = false;

    /** True when the bar must open in the next frame */
    bool bOpenNext = false;

    /** True when the search must take the keyboard */
    bool bFocusSearch = false;

    /** True when opening the bar freed the mouse, so closing gives it back */
    bool bFreedMouse = false;

    /** The search text */
    FString Query;

    /** The rows of the search, found again only when it changes */
    TArray<FCommandBarItem> Items;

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

    /** What the last run said, and whether it failed */
    FString Message;
    bool bMessageFailed = false;

    /** When the message came, from LSystemLibrary::GetMonotonicNanoseconds */
    uint64 MessageTime = 0;
};
