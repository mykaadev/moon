#pragma once

#include "Core/CoreMinimal.h"

// What a card of the Localization window shows besides its last lines
struct FLanguageCard final
{
    /** Tells the cards apart */
    FString Id;

    /** The name of the language */
    FString Name;

    /** Stands on its right, such as "78 %" */
    FString Detail;

    /** True when Detail is what the card is about, and not a remark */
    bool bStrongDetail = false;

    /** True for the one that shows now */
    bool bPicked = false;

    /** True when a click does something, so that it lights up under the mouse */
    bool bClickable = false;
};
