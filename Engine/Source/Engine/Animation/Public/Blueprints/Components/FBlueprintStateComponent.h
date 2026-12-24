#pragma once

#include "Blueprints/Data/FAnimationMemory.h"
#include "Blueprints/Data/FAnimationProgram.h"
#include "CoreMinimal.h"

// Where the blueprint of an Animator is; never saved
struct FBlueprintStateComponent final
{
    /** The places of the values that each blueprint has: how long its state lasts, and how long the sequence of that still plays */
    static constexpr int32 StateTime = 0;
    static constexpr int32 StateLeft = 1;

    /** The place of the first value of the blueprint itself */
    static constexpr int32 FirstValue = 2;

    /** The program that runs */
    TSharedPtr<const FAnimationProgram> Program;

    /** The values, in the order above */
    TArray<FNamedValue> Values;

    /** How long each trigger still waits, for each value of the blueprint */
    TArray<float> Holds;

    /** What each node keeps */
    TArray<FAnimationMemory> Memories;

    /** The names of the notifies of the last step, which rules can look at in this one */
    TArray<FString> Notified;

    /** What the character shows */
    FAnimationOutput Shown;

    /** Counts the steps, from 1 */
    uint32 Step = 0;
};
