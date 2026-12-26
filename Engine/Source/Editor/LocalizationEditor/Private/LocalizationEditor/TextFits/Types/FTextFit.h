#pragma once

#include "Core/CoreMinimal.h"

// Whether a translation fits in one widget, or has all its letters in one font
struct FTextFit final
{
    /** What was looked at, such as "Width in Hud" */
    FString Title;

    /** What came out, such as "212 of 260" */
    FString Detail;

    /** What that means, for the mouse over it */
    FString Tooltip;

    /** False when players see a text that is cut, stands over others or has holes */
    bool bGood = true;
};
