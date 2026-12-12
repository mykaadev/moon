#pragma once

#include "CoreMinimal.h"

// What a drag carries over a canvas: whether it is over it now, whether it was let go there
// in this frame, and what it carries
struct FUIDrop final
{
    /** True while a drag of the asked type is over the canvas */
    bool bOver = false;

    /** True in the frame it was let go over the canvas */
    bool bDropped = false;

    /** What the drag carries, such as an asset's id */
    FString Payload{};
};
