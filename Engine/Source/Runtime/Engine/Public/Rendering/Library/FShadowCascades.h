#pragma once

#include "CoreMinimal.h"
#include "Rendering/Data/FShadowCascade.h"
#include "Rendering/RenderingTypes.h"

// Fits the cascades of the sun's shadow maps to a view. Each cascade covers one part of the
// view's depth with a box along the sun's light. The box holds a sphere around that part, so it
// keeps its size as the eye turns, and it moves in whole texels of the world, so shadow edges
// stay still as the eye moves:
//
//     const TArray<FShadowCascade> Cascades = FShadowCascades::Build(View, Width / Height);
class FShadowCascades final
{
public: // Functions
    FShadowCascades() = delete;

    /** Where each of Count cascades ends, from Near to Far, in centimeters: Distribution 0 gives even lengths, 1 lengths that grow by the same factor */
    [[nodiscard]] static TArray<float> GetSplits(float Near, float Far, int32 Count, float Distribution);

    /** The cascades of View's sun for View seen with Aspect, its width over its height; empty when the sun casts no shadows */
    [[nodiscard]] static TArray<FShadowCascade> Build(const FSceneView& View, float Aspect);

    /** Texels kept free at each edge of a cascade's map, for filtering and for surfaces moved along their normals */
    static constexpr int32 EdgeTexels = 4;
};
