#pragma once

#include "Animation/AnimationGraphs/Types/EAnimationLoop.h"
#include "Core/CoreMinimal.h"

// How LAnimatorsLibrary::PlayOver plays a sequence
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

    /** Whether it stays in its last pose at its end, such as somebody who fell, until StopOver or until another one takes its place */
    bool bHold = false;

    /** How long it takes to come and to go, in seconds. As long as the Slot node says when not set */
    TOptional<float> Blend;
};
