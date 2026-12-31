#pragma once

#include "Core/CoreMinimal.h"
#include "Tiles/Types/FTile.h"
#include "Tiles/Types/FTileShape.h"

// The solid tiles of a set, each in the eight ways that it can lie
struct FTileShapes final
{
public: // Functions
    /** Those of a set without any */
    FTileShapes() = default;

    /** Those of Set */
    explicit FTileShapes(const struct FTileSet& Set);

    /** What is solid of Tile; null for nothing */
    [[nodiscard]] const FTileShape* Find(FTile Tile) const
    {
        const int32 Number = Tile.GetNumber();
        const int32 First = Places.IsValidIndex(Number) ? Places[Number] : IndexNone;
        return First != IndexNone ? &Shapes[First + static_cast<int32>(Tile.Bits >> WayShift)] : nullptr;
    }

private: // Functions
    /** What is solid of the tile that Info tells of when it lies as Way */
    [[nodiscard]] static FTileShape Make(const struct FTileInfo& Info, FTile Way);

private: // Variables
    /** Where the bits start that say which way a tile lies, and how many ways there are */
    static constexpr int32 WayShift = 29;
    static constexpr int32 Ways = 8;

    /** By the number of a tile: the first of its shapes, or IndexNone */
    TArray<int32> Places;

    /** The shapes, each tile's one after the other */
    TArray<FTileShape> Shapes;
};
