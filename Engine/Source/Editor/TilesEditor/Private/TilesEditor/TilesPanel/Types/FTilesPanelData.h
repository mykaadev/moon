#pragma once

#include "Core/CoreMinimal.h"
#include "TilesEditor/TilesPanel/Types/FTilePaletteData.h"
#include "TilesEditor/TilesPanel/Types/FTileStamp.h"
#include "World/Types/FEntity.h"

// What the left button does in Tiles mode
enum class ETileTool : uint8
{
    Paint,     // Puts the chosen tiles along the way of the mouse
    Erase,     // Empties cells along it
    Rectangle, // Fills a box from the press to the release
    Fill,      // Fills all cells that hang together and are alike
    Pick,      // Takes tiles from the layer, to paint with them
};

// What the Tiles panel remembers
struct FTilesPanelData final
{
    /** What the button does */
    ETileTool Tool = ETileTool::Paint;

    /** What it paints with */
    FTileStamp Stamp;

    /** What is chosen in the picture of the set */
    FTilePaletteData Palette;

    /** The layer under the mouse and the cell there; unset away from it */
    FEntity Layer;
    TOptional<FTileCell> Hover;

    /** Where the box that the mouse draws began; unset while there is none */
    TOptional<FTileCell> BoxStart;

    /** True while the box is one that empties or picks, which paints nothing */
    bool bBoxPaints = true;
};
