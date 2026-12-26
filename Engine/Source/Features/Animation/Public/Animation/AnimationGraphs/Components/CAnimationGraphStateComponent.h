#pragma once

#include "Animation/AnimationGraphs/Types/FAnimationMemory.h"
#include "Animation/AnimationGraphs/Types/FAnimationOver.h"
#include "Animation/AnimationGraphs/Types/FAnimationProgram.h"
#include "Conditions/Objects/MKnownEntities.h"
#include "Core/CoreMinimal.h"

// Where the graph of an Animator is; never saved
struct CAnimationGraphStateComponent final
{
    /** The places of the values that each graph has: how long its state lasts, and how long the sequence of that still plays */
    static constexpr int32 StateTime = 0;
    static constexpr int32 StateLeft = 1;

    /** The place of the first value of the graph itself */
    static constexpr int32 FirstValue = 2;

    /** The program that runs */
    TSharedPtr<const FAnimationProgram> Program;

    /** The values, in the order above */
    TArray<FNamedValue> Values;

    /** How long each trigger still waits, for each value of the graph */
    TArray<float> Holds;

    /** What each node keeps, and after them what each slot of the program plays over */
    TArray<FAnimationMemory> Memories;

    /** What code plays over each slot of the program */
    TArray<FAnimationOver> Overs;

    /** Whom its rules found by name */
    MKnownEntities Known;

    /** How many times code played something over a slot */
    int32 OverCount = 0;

    /** The sequences that something took the place of since the last step, to tell of them */
    TArray<FString> Cancelled;

    /** Where its random numbers start, and how many it took */
    uint64 Seed = 0;
    int32 Draws = 0;

    /** The names of the notifies of the last step, which rules can look at in this one */
    TArray<FString> Notified;

    /** For a character with a model: the mesh that it moves; else null */
    TSharedPtr<const struct FMeshData> Mesh;

    /** The recipes of the poses that nodes gave in this step, and in the one before */
    TArray<FPoseStep> Steps;
    TArray<FPoseStep> Before;

    /** What the character shows */
    FAnimationOutput Shown;

    /** Counts the steps, from 1 */
    uint32 Step = 0;
};
