#pragma once

#include "CoreMinimal.h"
#include "Poses/Data/FPoseStep.h"

// What a node of a graph showed before, while it still shows through what it shows now
struct FPoseFade final
{
    /** The recipe of what it showed, the pose last. Its clips go on */
    TArray<FPoseStep> Steps;

    /** How long it takes to go, and how much of that is over, in seconds. A Length of 0 is none */
    float Length = 0.0f;
    float Passed = 0.0f;

    /** How much of the step was over when it began */
    float Late = 0.0f;

    /** True until it moved on for the first time */
    bool bNew = false;
};
