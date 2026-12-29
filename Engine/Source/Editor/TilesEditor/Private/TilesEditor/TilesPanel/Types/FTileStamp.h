#pragma once

#include "Core/CoreMinimal.h"
#include "Tiles/Types/FTile.h"
#include "Tiles/Types/FTileCell.h"

// What Tiles mode paints with: one tile, or several beside each other, by row from the top left as people see them
struct FTileStamp final
{
public: // Functions
    /** The first tile */
    FTileStamp() = default;

    /** InWidth tiles across and InHeight down, all empty */
    FTileStamp(int32 InWidth, int32 InHeight);

    /** The tile in the cell Cell when the stamp is laid out again and again, with its bottom left in the cell Start */
    [[nodiscard]] FTile GetTile(FTileCell Cell, FTileCell Start) const;

    /** The same tiles, turned a quarter to the right as one picture */
    [[nodiscard]] FTileStamp TurnedRight() const;

    /** The same tiles, mirrored as one picture */
    [[nodiscard]] FTileStamp Mirrored() const;

public: // Variables
    /** How many tiles it is wide and high */
    int32 Width = 1;
    int32 Height = 1;

    /** The tiles */
    TArray<FTile> Tiles = {FTile(1)};
};
