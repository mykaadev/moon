#pragma once

#include "CoreMinimal.h"

// The command palette's state
struct FPaletteData final
{
    /** True when the palette must open in the next frame */
    bool bOpenNext = false;

    /** True in the first frame after it opened, when the search takes the keyboard */
    bool bFocusSearch = false;

    /** The search text */
    FString Query{};

    /** The id of the chosen command */
    FString Chosen{};

    /** The arguments typed for the chosen command */
    FString Inputs{};

    /** The id of the command the arguments were typed for */
    FString InputsFor{};
};
