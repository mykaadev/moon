#pragma once

#include "Core/CoreMinimal.h"

// How far things of one kind may be off in a view, measured in what the view shows: pixels of the picture, or texels of the shadow map
struct FDetailLimits final
{
    /** How many times farther than usual they may stray from their full mesh. The usual is r.DetailError for the picture, and what the
     * biases of the shadows cover for the shadow map; above 1 gets simpler sooner */
    float Error = 1.0f;

    /** The least radius, in pixels, that they are still drawn with; 0 draws them at any size */
    float LeastSize = 0.0f;

    /** True when every value is the same */
    [[nodiscard]] bool operator==(const FDetailLimits&) const = default;
};
