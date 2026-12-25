#pragma once

#include "Animators/Data/FPlayOver.h"
#include "CoreMinimal.h"

// What code plays over a slot of a graph
struct FAnimationOver final
{
    /** The sequence; empty while the slot shows what is linked to it */
    FString Sequence;

    /** How it plays */
    FPlayOver How;

    /** True until its first step */
    bool bStarts = false;
};
