#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/FShadowPageLevel.h"

// The layout of the sun's shadow map: levels of small pages, of which only those that the camera sees exist
class LShadowPagesLibrary final
{
public: // Types
    /** The axes of the map in the world */
    struct FAxes final
    {
        /** The map's right and down */
        FVector Right;
        FVector Down;

        /** The way the light travels */
        FVector Along;
    };

    /** Where the eye is along the light, told from cells so that a page's depth outlives the eye's moves */
    struct FDepthCell final
    {
        /** The cell, counted from the world's origin, and its length in centimeters */
        int32 Cell = 0;
        float Size = 0.0f;

        /** How far down the light the eye is from the middle of the cell, in centimeters */
        float EyeDepth = 0.0f;

        /** The share of the map's depth that a centimeter takes */
        float DepthPerCentimeter = 0.0f;
    };

public: // Functions
    LShadowPagesLibrary() = delete;

    /** The direction the sunlight of View travels; in steps of a tenth of a degree when bInSteps */
    [[nodiscard]] static FVector GetSunDirection(const struct FSceneView& View, bool bInSteps);

    /** The axes of the map of a light that travels along Along */
    [[nodiscard]] static FAxes GetAxes(const FVector& Along);

    /** Centimeters across one texel of level Level */
    [[nodiscard]] static float GetTexelSize(int32 Level);

    /** How many levels shadows need that reach Distance centimeters: the last always holds pages for all of it */
    [[nodiscard]] static int32 GetLevelCount(float Distance);

    /** Level Level for an eye at Eye */
    [[nodiscard]] static FShadowPageLevel GetLevel(const FAxes& Axes, const FVector& Eye, int32 Level);

    /** The depth cell of an eye at Eye, for shadows that reach Distance centimeters */
    [[nodiscard]] static FDepthCell GetDepthCell(const FAxes& Axes, const FVector& Eye, float Distance);

    /** How many pages a view of Width by Height pixels keeps */
    [[nodiscard]] static int32 GetPageCount(uint32 Width, uint32 Height);

    /** How many tiles a view that keeps PageCount pages draws in one frame */
    [[nodiscard]] static int32 GetTileCount(int32 PageCount);

public: // Variables
    /** How many levels there are at most, and how many pages lie across the square of each */
    static constexpr int32 MaxLevels = 16;
    static constexpr int32 PagesAcross = 64;
    static constexpr int32 PagesPerLevel = PagesAcross * PagesAcross;

    /** How many texels a page has across, and how many of them its neighbors do not have */
    static constexpr int32 PageTexels = 128;
    static constexpr int32 PageInside = 120;

    /** How many pages lie side by side in the pool */
    static constexpr int32 PoolAcross = 64;

    /** The coarsest level always has this many pages on each side of the eye */
    static constexpr int32 LastingPages = 2;

    /** Casters are drawn into tiles of so many pages across, which are then copied into the pool */
    static constexpr int32 BlockPages = 4;
    static constexpr int32 TileTexels = BlockPages * PageInside + PageTexels - PageInside;

    /** How many such blocks the square of a level touches, and how many tiles lie side by side */
    static constexpr int32 BlocksPerLevel = (PagesAcross / BlockPages + 1) * (PagesAcross / BlockPages + 1);
    static constexpr int32 TilesAcross = 8;

    /** Centimeters across one texel of the first level */
    static constexpr float SharpestTexel = 0.125f;

private: // Functions
    /** How far along Axis the place Point lies, without the rounding of a float */
    [[nodiscard]] static double GetAlong(const FVector& Axis, const FVector& Point);
};
