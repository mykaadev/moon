#pragma once

#include "Core/CoreMinimal.h"

// How much of a pose shows in a node that mixes poses: a fixed part, or one that a value of the graph changes
struct MSTRUCT(DisplayName("Share")) FPoseShare final
{
public: // Functions
    /** Moves the share of the node that Run runs on by the step, and gives it, from 0 to 1. It keeps it in Time of the memory of the node */
    [[nodiscard]] float Step(class MAnimationRun& Run) const;

    /** What it depends on in words, such as "by Aiming", or empty for all of it */
    [[nodiscard]] FString GetText() const;

public: // Variables
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1), Tooltip("0 for none of it, 1 for all of it, and 0.5 for half of each"))
    float Most = 1.0f;

    /** A flag that turns it on and off, or a number from 0 to 1 */
    MPROPERTY(EditAnywhere, Options("AnimationGraphShares"), Tooltip("A flag of the graph that turns it on and off, or a number from 0 to 1. Empty when it always shows"))
    FString Value;

    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"), Tooltip("How long it takes to come and to go when the value changes"))
    float Smooth = 0.2f;
};
