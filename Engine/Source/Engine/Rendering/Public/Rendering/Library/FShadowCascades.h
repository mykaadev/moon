#pragma once

#include "CoreMinimal.h"
#include "Rendering/Data/FShadowCascade.h"
#include "Rendering/RenderingTypes.h"

// Fits the cascades of the sun's shadow maps to a view. Each cascade covers one part of the
// view's depth with a box along the sun's light. The box holds a sphere around that part, so it
// keeps its size as the eye turns, and it moves in whole texels of the world, so shadow edges
// stay still as the eye moves. With perspective and two or more cascades, the farthest box can
// hold a sphere around the eye instead and move only in whole cells, so its map can be kept
// over frames. Its map is cut into regions, and only the regions under casters that came, went
// or changed are drawn again. A cascade drawn each frame culls its casters by the planes around
// its slice of the view swept toward the sun:
//
//     const FShadowCascade Key = FShadowCascades::BuildCached(View, Width / Height);
//     const TArray<FShadowCascade> Cascades = FShadowCascades::Build(View, Width / Height, Key.bCached);
//     const uint64 Changed = FShadowCascades::GetRegions(Cascades.Last(), ChangedCenter, ChangedRadius);
//     uint64 Drawn = 0;
//     const FShadowMapArea Area = FShadowCascades::GetRegionArea(Changed, Resolution, Drawn);
//     const FMatrix44 Culling = FShadowCascades::GetAreaViewProjection(Cascades.Last(), Area, Resolution);
//     const TStaticArray<FVector, 8> Corners = FShadowCascades::GetCasterSlice(View, Width / Height, Cascades, 0);
//     TStaticArray<FPlane, 12> Planes;
//     const int32 PlaneCount = FShadowCascades::GetCasterPlanes(Corners, -Sun, Margin, Planes);
class FShadowCascades final
{
public: // Functions
    FShadowCascades() = delete;

    /**
     * Where each of Count cascades ends, from Near to Far, in centimeters: Distribution 0 gives even lengths, 1 lengths
     * that grow by the same factor
     */
    [[nodiscard]] static TArray<float> GetSplits(float Near, float Far, int32 Count, float Distribution);

    /**
     * The cascades of View's sun for View seen with Aspect, its width over its height; empty when the sun casts no
     * shadows. With bCacheFar, the farthest is the cached cascade, when View can have one, and every cascade uses the
     * snapped sun
     */
    [[nodiscard]] static TArray<FShadowCascade> Build(const FSceneView& View, float Aspect, bool bCacheFar);

    /**
     * The cached farthest cascade of View seen with Aspect: a box around the eye that holds the whole view out to the
     * shadow distance. One that is not cached when View has no perspective, fewer than two cascades or no shadows
     */
    [[nodiscard]] static FShadowCascade BuildCached(const FSceneView& View, float Aspect);

    /**
     * The direction of View's sun; with bSnapped, turned to the nearest tenth of a degree in yaw and pitch, or to
     * straight up or down when it is within half a degree of either
     */
    [[nodiscard]] static FVector GetSunDirection(const FSceneView& View, bool bSnapped);

    /**
     * True when the cached cascades A and B sit in the same cell with the same size and the same sun, so a map drawn
     * for one serves the other
     */
    [[nodiscard]] static bool HasSameKey(const FShadowCascade& A, const FShadowCascade& B);

    /**
     * The regions of Cascade's map that a sphere of Radius centimeters around EyeRelativeCenter covers, grown by a
     * texel: bit Row * RegionsAcross + Column, from the map's top-left. 0 when it misses the map
     */
    [[nodiscard]] static uint64 GetRegions(
        const FShadowCascade& Cascade, const FVector& EyeRelativeCenter, float Radius);

    /**
     * The smallest rectangle of a Resolution-texel map, along region edges, that holds every region in Regions;
     * OutRegions gives the regions in it, one bit each. Empty for no regions
     */
    [[nodiscard]] static FShadowMapArea GetRegionArea(uint64 Regions, int32 Resolution, uint64& OutRegions);

    /**
     * Cascade's view projection with Area of its Resolution-texel map stretched over the whole of clip space, so
     * culling with it keeps only the casters Area sees
     */
    [[nodiscard]] static FMatrix44 GetAreaViewProjection(
        const FShadowCascade& Cascade, const FShadowMapArea& Area, int32 Resolution);

    /**
     * The eight corners, relative to the eye, of the part of View seen with Aspect from Near to Far centimeters along
     * its axis: bit 0 of the index is right, bit 1 up, bit 2 far. Only for a view with perspective
     */
    [[nodiscard]] static TStaticArray<FVector, 8> GetSliceCorners(
        const FSceneView& View, float Aspect, float Near, float Far);

    /**
     * The corners, as GetSliceCorners gives them, of the part of View seen with Aspect that cascade Index of Cascades
     * shades: its own part and the one before it, which blends into it
     */
    [[nodiscard]] static TStaticArray<FVector, 8> GetCasterSlice(
        const FSceneView& View, float Aspect, TArrayView<const FShadowCascade> Cascades, int32 Index);

    /**
     * The planes, facing in, around everything that can shade the slice Corners from a sun lying TowardSun: the slice's
     * faces turned from the sun, and one plane along the light through each edge of its outline, each moved out by
     * Margin centimeters. Returns how many, at most the 12 OutPlanes holds
     */
    [[nodiscard]] static int32 GetCasterPlanes(const TStaticArray<FVector, 8>& Corners, const FVector& TowardSun,
        float Margin, TStaticArray<FPlane, 12>& OutPlanes);

    /**
     * The radius, in centimeters, below which a caster's bounding sphere covers less than a texel of Cascade's map, so
     * it is not drawn
     */
    [[nodiscard]] static float GetMinCasterRadius(const FShadowCascade& Cascade) { return 0.5f * Cascade.TexelSize; }

private: // Types
    // The light's axes across, down and along its maps
    struct FLightAxes final
    {
        /** Across the maps */
        FVector Right;

        /** Down the maps */
        FVector Down;

        /** Along the light, the sun's direction */
        FVector Forward;
    };

private: // Functions
    /** Where each cascade of View starts and ends along its axis, in centimeters */
    static void GetCascadeRanges(const FSceneView& View, int32 Count, TArray<float>& OutStarts, TArray<float>& OutEnds);

    /** Sizes OutCascade to the smallest sphere around the part of View from Near to Far, and centers it there */
    static void FitCascade(const FSceneView& View, float Aspect, float Near, float Far, FShadowCascade& OutCascade);

    /** Moves OutCascade's center by less than a texel across and down the light's maps, onto the world's texel grid */
    static void SnapToTexels(const FSceneView& View, const FLightAxes& Axes, FShadowCascade& OutCascade);

    /** The regions of the rectangle from FirstColumn to LastColumn and FirstRow to LastRow, one bit each */
    [[nodiscard]] static uint64 GetRectRegions(int32 FirstColumn, int32 LastColumn, int32 FirstRow, int32 LastRow);

    /** The normals, facing in, of the six faces of the slice Corners, whose middle is Middle: face Axis * 2 + Side */
    [[nodiscard]] static TStaticArray<FVector, 6> GetFaceNormals(
        const TStaticArray<FVector, 8>& Corners, const FVector& Middle);

    /**
     * Adds to OutPlanes, while it has room, the plane through Point across Direction, turned to face Middle and moved
     * out by Margin centimeters; Count counts the planes
     */
    static void AddPlane(const FVector& Direction, const FVector& Point, const FVector& Middle, float Margin,
        TStaticArray<FPlane, 12>& OutPlanes, int32& Count);

    /** The sun's yaw and pitch for View, in tenths of a degree */
    [[nodiscard]] static TStaticArray<int32, 2> GetSunSteps(const FSceneView& View);

    /** The light's axes, which depend on Forward, the sun's direction, alone */
    [[nodiscard]] static FLightAxes GetLightAxes(const FVector& Forward);

    /** Sets Cascade's depth range and its view and projection, along the light's Axes, from its center and half width */
    static void SetProjection(FShadowCascade& Cascade, const FLightAxes& Axes);

public: // Variables
    /** Texels kept free at each edge of a cascade's map, for filtering and for surfaces moved along their normals */
    static constexpr int32 EdgeTexels = 4;

    /** Regions across and down a cached cascade's map */
    static constexpr int32 RegionsAcross = 8;

    /** Regions in a cached cascade's map */
    static constexpr int32 RegionCount = RegionsAcross * RegionsAcross;
};
