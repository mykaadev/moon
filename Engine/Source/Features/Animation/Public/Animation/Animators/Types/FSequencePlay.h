#pragma once

#include "Core/CoreMinimal.h"

// One sequence that plays: where it is, and what lasts now
struct FSequencePlay final
{
    /** The name of the sequence */
    FString Sequence;

    /** Seconds from the start of the round */
    float Time = 0.0f;

    /** True to start again at the end */
    bool bLoop = true;

    /** How many rounds are over */
    int32 Rounds = 0;

    /** True when a sequence that does not loop reached its end */
    bool bDone = false;

    /** The notifies with a range that last now, by their place in the sequence */
    TArray<int32> Open;
};
