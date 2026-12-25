#pragma once

#include "CoreMinimal.h"

// Finds how much each of some points counts at a place between them
class FBlendShares final
{
public: // Functions
    FBlendShares() = delete;

    /** The share of each of Points at At; all of them together are 1. On a point only that one counts, and past the last one that one goes on */
    [[nodiscard]] static TArray<float> Get(TArrayView<const FVector2> Points, FVector2 At);
};
