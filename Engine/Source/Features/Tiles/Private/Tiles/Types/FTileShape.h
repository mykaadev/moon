#pragma once

#include "Core/CoreMinimal.h"

// A stretch of a border of a cell, in units from its left or its bottom
struct FTileSpan final
{
    /** Constructor */
    FTileSpan() = default;

    /** Constructor */
    FTileSpan(int32 InFrom, int32 InTo) : From(InFrom), To(InTo) {}

    /** Where it starts, and where it ends, further along */
    int32 From = 0;
    int32 To = 0;
};

// A side of what is solid of a tile, in units. What is solid lies to the left of the way from its start to its end
struct FTileSide final
{
    /** Constructor */
    FTileSide() = default;

    /** Constructor */
    FTileSide(int32 InFromX, int32 InFromY, int32 InToX, int32 InToY) : FromX(InFromX), FromY(InFromY), ToX(InToX), ToY(InToY) {}

    /** Where it starts */
    int32 FromX = 0;
    int32 FromY = 0;

    /** Where it ends */
    int32 ToX = 0;
    int32 ToY = 0;
};

// What is solid of a tile that lies one way around, in whole units, so that the sides of neighbors meet exactly
struct FTileShape final
{
    /** How many units a cell has each way */
    static constexpr int32 Units = 256;

    /** The borders of a cell, in the order that Borders has them */
    static constexpr int32 Bottom = 0;
    static constexpr int32 Right = 1;
    static constexpr int32 Top = 2;
    static constexpr int32 Left = 3;

    /** The sides that do not lie on a border */
    TArray<FTileSide> Inner;

    /** What of each border is solid on the side of this tile */
    TArray<FTileSpan> Borders[4];

    /** True to stop only what comes from above */
    bool bOneWay = false;
};
