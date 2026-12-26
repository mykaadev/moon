#pragma once

#include "Animators/Data/FPlayOver.h"
#include "CoreMinimal.h"

// What code plays over a slot of a graph
struct FAnimationOver final
{
    /** The sequence; empty while the slot shows what is linked to it */
    FString Sequence;

    /** How it plays, or how the last one did */
    FPlayOver How;

    /** Tells it from all others of the graph */
    int32 Number = 0;

    /** True until its first step */
    bool bStarts = false;

    /** True once it came to its end and stays there */
    bool bHeld = false;
};
