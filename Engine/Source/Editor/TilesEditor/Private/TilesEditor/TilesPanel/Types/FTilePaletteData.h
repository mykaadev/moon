#pragma once

#include "Core/CoreMinimal.h"
#include "Tiles/Types/FTileCell.h"

// The tiles that are chosen in the picture of a tile set: a box from one corner to the other, with rows counted from the top
struct FTilePaletteData final
{
    /** Where the choice began, and where it ends, both of them included */
    FTileCell From;
    FTileCell To;

    /** False when what is painted with was not chosen in the picture, so no box shows */
    bool bChosen = true;

    /** True while the mouse draws the box */
    bool bChoosing = false;

    /** The corners of the box in order */
    [[nodiscard]] FTileCell GetMin() const { return FTileCell(LMathLibrary::Min(From.X, To.X), LMathLibrary::Min(From.Y, To.Y)); }
    [[nodiscard]] FTileCell GetMax() const { return FTileCell(LMathLibrary::Max(From.X, To.X), LMathLibrary::Max(From.Y, To.Y)); }
};
