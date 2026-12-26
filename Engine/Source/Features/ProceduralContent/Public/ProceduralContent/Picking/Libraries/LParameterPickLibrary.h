#pragma once

#include "Core/CoreMinimal.h"
#include "ProceduralContent/Picking/Types/PickingTypes.h"

// Picks among choices by several parameters of a place: the choice whose stretches are nearest wins. A choice only
// takes room from its neighbors, so adding one moves no other border far away from it
class LParameterPickLibrary final
{
public: // Functions
    LParameterPickLibrary() = delete;

    /** How far Values are from Choice: the gaps to its stretches and its Offset, added as a vector's length */
    [[nodiscard]] static float GetDistance(const FParameterChoice& Choice, TArrayView<const float> Values);

    /** The index of the nearest of Choices to Values, the first of equals; IndexNone without choices */
    [[nodiscard]] static int32 Pick(TArrayView<const FParameterChoice> Choices, TArrayView<const float> Values);

    /** The choices within Softness of the nearest, their shares adding up to 1, the largest first. A wider Softness
     * blends wider edges; 0 gives the nearest alone */
    [[nodiscard]] static TArray<FPickWeight> Blend(
        TArrayView<const FParameterChoice> Choices, TArrayView<const float> Values, float Softness);
};
