#pragma once

#include "Core/CoreMinimal.h"
#include "Terrain/Types/TerrainTypes.h"

// A small square of moved samples; never changed once made, so copies of a sculpt share it
struct FTerrainTile final
{
    /** How many samples it has along each side */
    static constexpr int32 Side = 16;

    /** How far each sample is moved, row after row, in centimeters */
    TArray<FVector> Offsets;

    /** A hash of the offsets */
    uint64 Key = 0;

    /** The farthest that a sample is moved sideways, in centimeters */
    float Reach = 0.0f;
};

// A small square of painted samples: how much of each surface lies over what the terrain shows there without paint
struct FTerrainPaintTile final
{
    /** How much Surface, counted from 0, covers the sample Index of the tile, from 0 to 255 */
    [[nodiscard]] uint8 GetWeight(int32 Surface, int32 Index) const
    {
        const uint32 Bit = 1u << static_cast<uint32>(Surface);
        if ((Surfaces & Bit) == 0)
        {
            return 0;
        }
        const int32 Before = LMathLibrary::CountBits(Surfaces & (Bit - 1));
        return Weights[Before * FTerrainTile::Side * FTerrainTile::Side + Index];
    }

    /** The surfaces that have weights here, a bit for each */
    uint32 Surfaces = 0;

    /** For each of those surfaces in order, one byte for each sample, row after row. A sample's sum is 255 at most */
    TArray<uint8> Weights;

    /** A hash of the surfaces and the weights */
    uint64 Key = 0;
};

// What brushes and code changed on a terrain: how far each sample of its grid is moved, in any direction, and which
// surfaces are painted on it. Only the tiles with changes exist, and a copy shares them, so an undo step or a
// background build costs little
struct FTerrainSculpt final
{
public: // Functions
    /** A sculpt without a grid, for a terrain that was never sculpted */
    FTerrainSculpt() = default;

    /** A sculpt of InColumns by InRows samples with nothing moved */
    FTerrainSculpt(int32 InColumns, int32 InRows)
        : Columns(InColumns), Rows(InRows)
    {
        Tiles.SetNum(GetTilesAcross() * GetTilesDown());
        PaintTiles.SetNum(Tiles.Num());
    }

    /** True when it has a grid of samples */
    [[nodiscard]] bool HasGrid() const { return Columns >= 2 && Rows >= 2; }

    /** How many tiles lie along a row of samples */
    [[nodiscard]] int32 GetTilesAcross() const { return (Columns + FTerrainTile::Side - 1) / FTerrainTile::Side; }

    /** How many tiles lie along a column of samples */
    [[nodiscard]] int32 GetTilesDown() const { return (Rows + FTerrainTile::Side - 1) / FTerrainTile::Side; }

    /** The tile that holds the sample at Column and Row, or null when nothing in it is moved */
    [[nodiscard]] const FTerrainTile* GetTile(int32 Column, int32 Row) const
    {
        return Tiles[Row / FTerrainTile::Side * GetTilesAcross() + Column / FTerrainTile::Side].Get();
    }

    /** How much Surface, counted from 0, is painted on the sample at Column and Row, from 0 to 255 */
    [[nodiscard]] uint8 GetPaint(int32 Surface, int32 Column, int32 Row) const
    {
        const FTerrainPaintTile* const Tile =
            PaintTiles[Row / FTerrainTile::Side * GetTilesAcross() + Column / FTerrainTile::Side].Get();
        return Tile != nullptr
            ? Tile->GetWeight(Surface, Row % FTerrainTile::Side * FTerrainTile::Side + Column % FTerrainTile::Side)
            : uint8{0};
    }

    /** How far the sample at Column and Row is moved */
    [[nodiscard]] FVector GetOffset(int32 Column, int32 Row) const
    {
        const FTerrainTile* const Tile = GetTile(Column, Row);
        return Tile != nullptr
            ? Tile->Offsets[Row % FTerrainTile::Side * FTerrainTile::Side + Column % FTerrainTile::Side]
            : FVector::Zero();
    }

public: // Variables
    /** The samples along a row, toward -Y, and along a column, toward +X */
    int32 Columns = 0;
    int32 Rows = 0;

    /** The tiles, row after row; null for one with nothing moved */
    TArray<TSharedPtr<const FTerrainTile>> Tiles;

    /** The painted tiles, in the same places; null for one without paint */
    TArray<TSharedPtr<const FTerrainPaintTile>> PaintTiles;
};
