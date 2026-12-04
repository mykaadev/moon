#pragma once

#include "CoreMinimal.h"
#include "Rendering/Data/FShadowCascade.h"
#include "Rendering/RenderingTypes.h"

// Fits the cascades of the sun's shadow maps to a view. Each cascade covers one part of the
// view's depth with a box along the sun's light. The box holds a sphere around that part, so it
// keeps its size as the eye turns, and it moves in whole texels of the world, so shadow edges
// stay still as the eye moves. With perspective and two or more cascades, the farthest box holds
// a sphere around the eye instead, and moves only in whole cells, so its map can be cached:
//
//     const TArray<FShadowCascade> Cascades = FShadowCascades::Build(View, Width / Height);
//     const bool bRedraw = !FShadowCascades::HasSameKey(Cascades.Last(), CachedCascade);
class FShadowCascades final
{
public: // Functions
    FShadowCascades() = delete;

    /** Where each of Count cascades ends, from Near to Far, in centimeters: Distribution 0 gives even lengths, 1 lengths that grow by the same factor */
    [[nodiscard]] static TArray<float> GetSplits(float Near, float Far, int32 Count, float Distribution);

    /** The cascades of View's sun for View seen with Aspect, its width over its height; empty when the sun casts no shadows */
    [[nodiscard]] static TArray<FShadowCascade> Build(const FSceneView& View, float Aspect);

    /** True when the cached cascades A and B sit in the same cell with the same size and the same sun, so a map drawn for one serves the other */
    [[nodiscard]] static bool HasSameKey(const FShadowCascade& A, const FShadowCascade& B);

    /** Texels kept free at each edge of a cascade's map, for filtering and for surfaces moved along their normals */
    static constexpr int32 EdgeTexels = 4;

    /** The most frames a cached cascade's map is used before it is drawn again, so casters that move show in it */
    static constexpr int32 CachedFrames = 8;

private:
    /** The cached cascade of View: a box around the eye that holds the view out to Distance; CornerSlope2 is the squared slope of the view's corners */
    [[nodiscard]] static FShadowCascade BuildCached(const FSceneView& View, float Distance, float CornerSlope2, int32 Resolution);

    /** Sets Cascade's depth range and its view and projection, along the light's axes Right, Down and Forward, from its center and half width */
    static void SetProjection(FShadowCascade& Cascade, const FVector& Right, const FVector& Down, const FVector& Forward);
};
