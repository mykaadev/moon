#pragma once

#include "Core/CoreMinimal.h"

// What is typed and chosen in the search of the open menu
struct FUIMenuSearch final
{
    /** The typed words */
    FString Text;

    /** The shown row that the arrow keys are on; none until a key moves there or words are typed */
    int32 Chosen = IndexNone;

    /** How many rows the last frame showed */
    int32 Shown = 0;
};
