#pragma once

#include "CoreMinimal.h"

#if !ENGINE_BUILD_SHIPPING

// The developer console's state
struct FDeveloperConsoleData final
{
    /** True between Start and Stop */
    bool bStarted = false;

    /** The stats corner: the frame rate ("stat fps") and the frame times ("stat unit") */
    bool bShowFrameRate = false;
    bool bShowFrameTimes = false;

    /** The Console Variables panel's name filter and type filter */
    FString VariableFilter;
    int32 VariableTypeFilter = 0;
};

#endif
