#pragma once

#include "AnimationGraphs/Data/EAnimationLoop.h"
#include "CoreMinimal.h"

// How FAnimators::PlayOver plays a sequence
struct FPlayOver final
{
    /** The name of the Slot nodes that show it; empty for those without a name */
    FString Slot;

    /** How fast it plays: 2 is twice as fast, and a negative number plays backwards */
    float Speed = 1.0f;

    /** Where in the sequence it starts, in seconds */
    float Start = 0.0f;

    /** Whether it starts again at its end. One that does plays until StopOver */
    EAnimationLoop Loop = EAnimationLoop::AsTheSequence;
};
