#pragma once

#include "Animation/AnimationSets/Types/FAnimationSet.h"
#include "Animation/Animators/Types/FNotifyCall.h"
#include "Animation/Animators/Types/FSequencePlay.h"
#include "Core/CoreMinimal.h"

// Moves sequences on in time, and finds what happens on the way
class LSequencePlaysLibrary final
{
public: // Functions
    LSequencePlaysLibrary() = delete;

    /** Starts Sequence at its first frame, or at its last one to play backwards */
    [[nodiscard]] static FSequencePlay Start(const FAnimationSequence& Sequence, float Length, bool bBackwards = false);

    /**
     * Moves Play, which plays Sequence with rounds of Length seconds, on by Seconds; a negative number goes back.
     * Adds each notify on the way to OutCalls, in the order of time, for Run, together with the events of the frames of Flipbook when it is not null.
     */
    static void Advance(FSequencePlay& Play, const FAnimationSequence& Sequence, float Length, float Seconds,
        const FAnimationNotifyRun& Run, const struct FFlipbook* Flipbook, TArray<FNotifyCall>& OutCalls);

    /** Ends the notifies of Play that last now, when another sequence takes its place */
    static void Close(FSequencePlay& Play, const FAnimationSequence* Sequence, const FAnimationNotifyRun& Run, TArray<FNotifyCall>& OutCalls);
};
