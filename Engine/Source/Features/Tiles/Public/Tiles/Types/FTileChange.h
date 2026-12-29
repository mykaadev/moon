#pragma once

#include "Core/CoreMinimal.h"
#include "Tiles/Types/FTile.h"
#include "Tiles/Types/FTileCell.h"

// A tile that goes into a cell of a layer
struct FTileChange final
{
    /** No change */
    FTileChange() = default;

    /** Constructor */
    FTileChange(FTileCell InCell, FTile InTile) : Cell(InCell), Tile(InTile) {}

    /** The cell */
    FTileCell Cell;

    /** What goes there; no tile to empty it */
    FTile Tile;
};
