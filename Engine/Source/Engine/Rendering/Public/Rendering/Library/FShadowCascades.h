#pragma once

#include "CoreMinimal.h"
#include "Rendering/Data/FShadowCascade.h"
#include "Rendering/RenderingTypes.h"

// Fits the cascades of the sun's shadow maps to a view
class FShadowCascades final
{
public: // Functions
    FShadowCascades() = delete;

    /** Where each of Count cascades ends, in centimeters; Distribution 0 is even, 1 grows */
    [[nodiscard]] static TArray<float> GetSplits(float Near, float Far, int32 Count, float Distribution);

    /** The cascades of View's sun seen with Aspect; empty when the sun casts no shadows */
    [[nodiscard]] static TArray<FShadowCascade> Build(const FSceneView& View, float Aspect, bool bCacheFar);

    /** The cached farthest cascade of View; not cached without perspective or shadows */
    [[nodiscard]] static FShadowCascade BuildCached(const FSceneView& View, float Aspect);

    /** The direction of View's sun; with bSnapped, rounded to a tenth of a degree */
    [[nodiscard]] static FVector GetSunDirection(const FSceneView& View, bool bSnapped);

    /** True when cached cascades A and B share cell, size and sun, so one map serves both */
    [[nodiscard]] static bool HasSameKey(const FShadowCascade& A, const FShadowCascade& B);

    /** The map regions a sphere of Radius centimeters covers, as bits; 0 when it misses */
    [[nodiscard]] static uint64 GetRegions(
        const FShadowCascade& Cascade, const FVector& EyeRelativeCenter, float Radius);

    /** The smallest rectangle of the map that holds every region in Regions */
    [[nodiscard]] static FShadowMapArea GetRegionArea(uint64 Regions, int32 Resolution, uint64& OutRegions);

    /** Cascade's view projection with Area stretched over clip space, for culling casters */
    [[nodiscard]] static FMatrix44 GetAreaViewProjection(
        const FShadowCascade& Cascade, const FShadowMapArea& Area, int32 Resolution);

    /** The eight corners of the view part from Near to Far; perspective views only */
    [[nodiscard]] static TStaticArray<FVector, 8> GetSliceCorners(
        const FSceneView& View, float Aspect, float Near, float Far);

    /** The corners of the view part that cascade Index of Cascades shades */
    [[nodiscard]] static TStaticArray<FVector, 8> GetCasterSlice(
        const FSceneView& View, float Aspect, TArrayView<const FShadowCascade> Cascades, int32 Index);

    /** The planes around everything that can shade the slice Corners; returns their count */
    [[nodiscard]] static int32 GetCasterPlanes(const TStaticArray<FVector, 8>& Corners, const FVector& TowardSun,
        float Margin, TStaticArray<FPlane, 12>& OutPlanes);

    /** The radius in centimeters below which a caster is too small to draw */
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

    /** Sizes and centers OutCascade on the smallest sphere around View from Near to Far */
    static void FitCascade(const FSceneView& View, float Aspect, float Near, float Far, FShadowCascade& OutCascade);

    /** Moves OutCascade's center by under a texel, onto the world's texel grid */
    static void SnapToTexels(const FSceneView& View, const FLightAxes& Axes, FShadowCascade& OutCascade);

    /** The regions of the rectangle between the given columns and rows, one bit each */
    [[nodiscard]] static uint64 GetRectRegions(int32 FirstColumn, int32 LastColumn, int32 FirstRow, int32 LastRow);

    /** The inward normals of the six faces of the slice Corners */
    [[nodiscard]] static TStaticArray<FVector, 6> GetFaceNormals(
        const TStaticArray<FVector, 8>& Corners, const FVector& Middle);

    /** Adds a plane through Point across Direction to OutPlanes while it has room */
    static void AddPlane(const FVector& Direction, const FVector& Point, const FVector& Middle, float Margin,
        TStaticArray<FPlane, 12>& OutPlanes, int32& Count);

    /** The sun's yaw and pitch for View, in tenths of a degree */
    [[nodiscard]] static TStaticArray<int32, 2> GetSunSteps(const FSceneView& View);

    /** The light's axes, which depend on Forward, the sun's direction, alone */
    [[nodiscard]] static FLightAxes GetLightAxes(const FVector& Forward);

    /** Sets Cascade's depth range, view and projection along the light's Axes */
    static void SetProjection(FShadowCascade& Cascade, const FLightAxes& Axes);

public: // Variables
    /** Texels kept free at each edge of a cascade's map */
    static constexpr int32 EdgeTexels = 4;

    /** Regions across and down a cached cascade's map */
    static constexpr int32 RegionsAcross = 8;

    /** Regions in a cached cascade's map */
    static constexpr int32 RegionCount = RegionsAcross * RegionsAcross;
};
