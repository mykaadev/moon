#pragma once

#include "Core/CoreMinimal.h"
#include "Tiles/Types/FTile.h"
#include "Tiles/Types/FTileCell.h"
#include "Tiles/Types/FTileChange.h"

// Reads and changes the tiles of layers, in a game and in tools
class LTileLayersLibrary final
{
public: // Functions
    LTileLayersLibrary() = delete;

    /** The tile of Layer in Cell */
    [[nodiscard]] static FTile GetTile(const struct CTileLayerComponent& Layer, FTileCell Cell);

    /** Puts Tile into Cell of Layer; no tile empties it. True when that changed something */
    static bool SetTile(CTileLayerComponent& Layer, FTileCell Cell, FTile Tile);

    /** Makes many changes at once, which is much faster than one by one; for one cell the last counts. True when they changed something */
    static bool SetTiles(CTileLayerComponent& Layer, TArrayView<const FTileChange> Changes);

    /** Fills the cells from Min to Max with Tile, both of them included. True when that changed something */
    static bool FillBox(CTileLayerComponent& Layer, FTileCell Min, FTileCell Max, FTile Tile);

    /** The cells that hang together with Start sideways and up and down and have the same tile, at most MostCells of them. Around an empty
     * cell only those from Min to Max count, since empty space has no end */
    [[nodiscard]] static TArray<FTileCell> FindArea(const CTileLayerComponent& Layer, FTileCell Start, FTileCell Min, FTileCell Max, int32 MostCells);

    /** The cell of the layer of Entity at the place Location of the world; the tile there need not be one */
    [[nodiscard]] static FTileCell FindCell(class FEntity Entity, const FVector& Location);

    /** The middle of the cell Cell of the layer of Entity in the world */
    [[nodiscard]] static FVector GetMiddle(FEntity Entity, FTileCell Cell);

    /** Writes the lowest and the highest cells with a tile to OutMin and OutMax, by whole chunks; false without any tile */
    static bool FindBounds(const CTileLayerComponent& Layer, FTileCell& OutMin, FTileCell& OutMax);

private: // Functions
    /** Where the chunk Chunk is among those of Layer, or would be */
    [[nodiscard]] static int32 FindPlace(const CTileLayerComponent& Layer, FTileCell Chunk);

    /** Gives Change the tiles of the chunk Chunk of Layer to change, and writes back what it left. True when that changed something */
    template <typename ChangeType>
    static bool ChangeChunk(CTileLayerComponent& Layer, FTileCell Chunk, const ChangeType& Change);
};
