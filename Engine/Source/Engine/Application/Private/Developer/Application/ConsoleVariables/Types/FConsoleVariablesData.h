#pragma once

#include "Core/CoreMinimal.h"

// Which settings the Console Variables panel shows
struct FConsoleVariablesData final
{
    /** Shows only settings whose name has this text, or all when it is empty */
    FString Filter;

    /** Which types show: 0 all, 1 cheats, 2 read at start */
    int32 Type = 0;
};
