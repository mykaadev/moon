#pragma once

#include "Core/CoreMinimal.h"
#include "Terrain/Types/FTerrainSculpt.h"
#include "Terrain/Types/TerrainTypes.h"

// Paints the surfaces of a terrain: how much of each covers every sample, over what the terrain shows without paint
class LTerrainPaintsLibrary final
{
public: // Functions
    LTerrainPaintsLibrary() = delete;

    /** Covers each sample of Rect with Surface, counted from 0, by its share of 0 to 1, row after row. What other
     * surfaces lose, it gains. Seed spreads what is too little for one step over the samples */
    static void Cover(FTerrainSculpt& Sculpt, const FTerrainRect& Rect, int32 Surface, TArrayView<const float> Shares,
        uint64 Seed = 0);

    /** Takes a share of 0 to 1 of the paint off each sample of Rect, so what lies under it shows again */
    static void Uncover(
        FTerrainSculpt& Sculpt, const FTerrainRect& Rect, TArrayView<const float> Shares, uint64 Seed = 0);

    /** How much Surface, counted from 0, covers each sample of Rect, from 0 to 255, row after row */
    [[nodiscard]] static TArray<uint8> Read(const FTerrainSculpt& Sculpt, const FTerrainRect& Rect, int32 Surface);

    /** The surface, counted from 0, that covers most of the sample at Column and Row; IndexNone where paint covers
     * less than half of it, so what the terrain shows without paint decides */
    [[nodiscard]] static int32 FindSurface(const FTerrainSculpt& Sculpt, int32 Column, int32 Row);

    /** True when something is painted */
    [[nodiscard]] static bool HasPaint(const FTerrainSculpt& Sculpt);

    /** A hash of the paint; equal paint gives equal hashes, and none gives 0 */
    [[nodiscard]] static uint64 GetKey(const FTerrainSculpt& Sculpt);

    /** The weights of the samples of Rect as pixels: Group's four surfaces in red, green, blue and alpha */
    [[nodiscard]] static struct FImage MakeImage(const FTerrainSculpt& Sculpt, const FTerrainRect& Rect, int32 Group);

    /** Sets the paint of tile Index as MakeTile takes it; a tile that stays the same is kept */
    static void SetTile(FTerrainSculpt& Sculpt, int32 Index, TArrayView<const uint8> Weights);

    /** A tile whose samples Weights covers, one byte for each sample of every surface in turn; null for no paint */
    [[nodiscard]] static TSharedPtr<const FTerrainPaintTile> MakeTile(TArrayView<const uint8> Weights);

    /** The most surfaces a terrain has */
    static constexpr int32 MaxSurfaces = 16;

private: // Functions
    /** Moves each sample of Rect toward Surface, or toward no paint for IndexNone */
    static void Blend(FTerrainSculpt& Sculpt, const FTerrainRect& Rect, int32 Surface, TArrayView<const float> Shares,
        uint64 Seed);

    /** Value as a whole number, up or down by chance in proportion, the same for the same sample and Seed */
    [[nodiscard]] static int32 RoundByChance(float Value, uint64 Seed);
};
