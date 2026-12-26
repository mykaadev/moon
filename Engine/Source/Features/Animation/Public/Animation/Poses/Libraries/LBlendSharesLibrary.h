#pragma once

#include "Core/CoreMinimal.h"

// Finds how much each of some points counts at a place between them
class LBlendSharesLibrary final
{
public: // Functions
    LBlendSharesLibrary() = delete;

    /** The share of each of Points at At; all of them together are 1. On a point only that one counts, and past the last one that one goes on */
    [[nodiscard]] static TArray<float> Get(TArrayView<const FVector2> Points, FVector2 At);
};
