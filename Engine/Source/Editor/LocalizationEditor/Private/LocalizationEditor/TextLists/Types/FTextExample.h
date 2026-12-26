#pragma once

#include "Core/CoreMinimal.h"

// How a translation reads with a number in it
struct FTextExample final
{
    /** The number, such as "5" */
    FString Number;

    /** The finished words */
    FString Words;
};
