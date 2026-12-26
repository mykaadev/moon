#pragma once

#include "Core/CoreMinimal.h"

// One row of the Stats panel
struct FStatRow final
{
    /** What it is, such as "Frame rate" */
    FString Label;

    /** Its value, as text */
    FString Value;

    /** True for numbers that read better in the monospace font */
    bool bMono = false;
};
