#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/FDetailLimits.h"

// What one kind of thing gets in one view: how detailed it is, and how soon its shadow follows it
struct FDetailValues final
{
    /** How far it may be off in the picture */
    FDetailLimits Camera;

    /** How far its shadow may be off. What is smaller than half a texel casts none */
    FDetailLimits Shadows = FDetailLimits(1.0f, 0.5f);

    /** How many texels it may move before its shadow is drawn again */
    float ShadowMotion = 0.5f;

    /** True when shadows that only the GPU moves, such as those of plants in the wind, are drawn in turns over a few frames; false to
     * draw them in the frame in which they move */
    bool bShadowsTakeTurns = true;

    /** True when every value is the same */
    [[nodiscard]] bool operator==(const FDetailValues&) const = default;
};
