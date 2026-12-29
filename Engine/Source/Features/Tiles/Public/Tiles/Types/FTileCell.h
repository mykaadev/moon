#pragma once

#include "Core/CoreMinimal.h"

// A cell of a tile layer: X to the right and Y up from its entity, which is at the bottom left of the cell 0, 0
struct FTileCell final
{
    /** The cell 0, 0 */
    constexpr FTileCell() = default;

    /** Constructor */
    constexpr FTileCell(int32 InX, int32 InY) : X(InX), Y(InY) {}

    [[nodiscard]] constexpr bool operator==(const FTileCell& Other) const = default;

    /** How many cells it is to the right */
    int32 X = 0;

    /** How many cells it is up */
    int32 Y = 0;
};
