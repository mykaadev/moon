#pragma once

#include "Core/CoreMinimal.h"
#include "Terrain/Types/FTerrainSculpt.h"
#include "Terrain/Types/TerrainTypes.h"

// Reads, writes and stores the moved samples of a sculpt
class LTerrainSculptsLibrary final
{
public: // Functions
    LTerrainSculptsLibrary() = delete;

    /** How far each sample of Rect is moved, row after row */
    [[nodiscard]] static TArray<FVector> Read(const FTerrainSculpt& Sculpt, const FTerrainRect& Rect);

    /** Sets how far each sample of Rect is moved; makes new tiles only where something differs */
    static void Write(FTerrainSculpt& Sculpt, const FTerrainRect& Rect, TArrayView<const FVector> Offsets);

    /** Sets how far each sample of tile Index is moved, row after row; a tile that stays the same is kept */
    static void SetTile(FTerrainSculpt& Sculpt, int32 Index, TArray<FVector> Offsets);

    /** The farthest that a sample in a tile that touches Rect is moved sideways, in centimeters */
    [[nodiscard]] static float GetReach(const FTerrainSculpt& Sculpt, const FTerrainRect& Rect);

    /** A hash of the moved tiles that touch Rect, continuing Seed; paint is no part of it */
    [[nodiscard]] static uint64 GetKey(uint64 Seed, const FTerrainSculpt& Sculpt, const FTerrainRect& Rect);

    /** A hash of what is moved and painted; equal sculpts give equal hashes */
    [[nodiscard]] static uint64 GetKey(const FTerrainSculpt& Sculpt);

    /** A hash of what is moved, without the paint */
    [[nodiscard]] static uint64 GetShapeKey(const FTerrainSculpt& Sculpt);

    /** True when it moves a sample */
    [[nodiscard]] static bool HasMoved(const FTerrainSculpt& Sculpt);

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
        const int32 LastColumn = LMathLibrary::Min(Rect.Column + Rect.Columns, Sculpt.Columns) - 1;
        const int32 LastRow = LMathLibrary::Min(Rect.Row + Rect.Rows, Sculpt.Rows) - 1;
        for (int32 Y = LMathLibrary::Max(Rect.Row, 0) / FTerrainTile::Side; Y * FTerrainTile::Side <= LastRow; ++Y)
        {
            for (int32 X = LMathLibrary::Max(Rect.Column, 0) / FTerrainTile::Side; X * FTerrainTile::Side <= LastColumn; ++X)
            {
                Visit(Y * Across + X);
            }
        }
    }

    /** A tile with Offsets, or null when none of them moves anything */
    [[nodiscard]] static TSharedPtr<const FTerrainTile> MakeTile(TArray<FVector> Offsets);
};
