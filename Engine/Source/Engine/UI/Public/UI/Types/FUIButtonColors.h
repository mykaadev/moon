#pragma once

#include "Core/CoreMinimal.h"

// The colors of a button of each type
struct FUIButtonColors final
{
    /** The fill at rest */
    FColor Fill;

    /** The fill under the mouse */
    FColor Hovered;

    /** The fill while held down */
    FColor Pressed;

    /** The outline */
    FColor Border;

    /** The label */
    FColor Text;
};
