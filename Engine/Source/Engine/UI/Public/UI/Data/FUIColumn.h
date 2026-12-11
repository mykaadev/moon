#pragma once

#include "CoreMinimal.h"

// One column of a table
struct FUIColumn final
{
    /** The header text */
    FStringView Label;

    /** Fixed width in pixels before scaling, or 0 to share the remaining width */
    float Width = 0.0f;

    /** Share of the remaining width when Width is 0, compared with the other stretching columns */
    float Stretch = 1.0f;
};
