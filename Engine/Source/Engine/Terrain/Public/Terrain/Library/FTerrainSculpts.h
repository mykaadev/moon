#pragma once

#include "CoreMinimal.h"
#include "Terrain/Data/FTerrainSculpt.h"
#include "Terrain/TerrainTypes.h"

// Reads, writes and stores the moved samples of a sculpt
class FTerrainSculpts final
{
public: // Functions
    FTerrainSculpts() = delete;

    /** How far each sample of Rect is moved, row after row */
    [[nodiscard]] static TArray<FVector> Read(const FTerrainSculpt& Sculpt, const FTerrainRect& Rect);

    /** Sets how far each sample of Rect is moved; makes new tiles only where something differs */
    static void Write(FTerrainSculpt& Sculpt, const FTerrainRect& Rect, TArrayView<const FVector> Offsets);

    /** The farthest that a sample in a tile that touches Rect is moved sideways, in centimeters */
    [[nodiscard]] static float GetReach(const FTerrainSculpt& Sculpt, const FTerrainRect& Rect);

    /** A hash of the tiles that touch Rect, continuing Seed */
    [[nodiscard]] static uint64 GetKey(uint64 Seed, const FTerrainSculpt& Sculpt, const FTerrainRect& Rect);

    /** A hash of the whole sculpt; equal sculpts give equal hashes */
    [[nodiscard]] static uint64 GetKey(const FTerrainSculpt& Sculpt);

    /** Sculpt as the bytes of an asset file */
    [[nodiscard]] static TArray<uint8> ToBytes(const FTerrainSculpt& Sculpt);

    /** The sculpt that Bytes hold */
    [[nodiscard]] static TResult<FTerrainSculpt> FromBytes(TArrayView<const uint8> Bytes);

private: // Functions
    /** Calls Visit with the index of each tile that touches Rect */
    template <typename VisitType>
    static void EachTile(const FTerrainSculpt& Sculpt, const FTerrainRect& Rect, VisitType&& Visit)
    {
        const int32 Across = Sculpt.GetTilesAcross();
        const int32 LastColumn = FMath::Min(Rect.Column + Rect.Columns, Sculpt.Columns) - 1;
        const int32 LastRow = FMath::Min(Rect.Row + Rect.Rows, Sculpt.Rows) - 1;
        for (int32 Y = FMath::Max(Rect.Row, 0) / FTerrainTile::Side; Y * FTerrainTile::Side <= LastRow; ++Y)
        {
            for (int32 X = FMath::Max(Rect.Column, 0) / FTerrainTile::Side; X * FTerrainTile::Side <= LastColumn; ++X)
            {
                Visit(Y * Across + X);
            }
        }
    }

    /** A tile with Offsets, or null when none of them moves anything */
    [[nodiscard]] static TSharedPtr<const FTerrainTile> MakeTile(TArray<FVector> Offsets);
};
