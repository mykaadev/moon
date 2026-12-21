#pragma once

#include "CoreMinimal.h"
#include "Terrain/TerrainTypes.h"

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

// What brushes and code changed on a terrain: how far each sample of its grid is moved, in any direction. Only the
// tiles with moved samples exist, and a copy shares them, so an undo step or a background build costs little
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
};
