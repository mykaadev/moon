#pragma once

#include "Core/CoreMinimal.h"

// What is known of the colliders in each tile of an air grid, so that only a tile where they changed is looked at again
struct FAirTiles final
{
    /** How many columns a tile has along each side, how many tiles a grid has along each side, and in all */
    static constexpr int32 Tile = 8;
    static constexpr int32 Across = 8;
    static constexpr int32 Count = Across * Across;

    /** What stands for a column with nothing solid in it, neither ground nor anything else */
    static constexpr float NoGround = -LMathLibrary::MaxFloat;

    /** What stands for a tile that is new, and for one whose ground is known but not its solid faces */
    static constexpr uint64 New = 0;
    static constexpr uint64 Waits = 1;

    /** By tile, row by row: New, Waits, or the number of the colliders that it was looked at with */
    TArray<uint64> Seen;

    /** By column, row by row: how high the ground is, in centimeters above the world's first origin, or NoGround */
    TArray<float> Ground;

    /** The tile to compare next */
    int32 Next = 0;
};
