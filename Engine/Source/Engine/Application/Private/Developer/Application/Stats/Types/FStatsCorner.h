#pragma once

#include "Core/CoreMinimal.h"

// What the stats corner over the game shows; the console's stat commands change it
struct FStatsCorner final
{
    /** True while it shows the frame rate ("stat fps") */
    bool bFrameRate = false;

    /** True while it shows the times of the newest frame ("stat unit") */
    bool bFrameTimes = false;
};
