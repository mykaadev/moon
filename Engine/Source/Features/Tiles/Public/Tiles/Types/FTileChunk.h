#pragma once

#include "Core/CoreMinimal.h"
#include "Tiles/Types/FTileCell.h"

// A square of a tile layer, 32 cells wide and 32 high, that is kept, drawn and made solid as one
struct FTileChunk final
{
public: // Functions
    /** True when both hold the same */
    [[nodiscard]] bool operator==(const FTileChunk& Other) const = default;

    /** The chunk that the cell Cell is in */
    [[nodiscard]] static constexpr FTileCell GetChunk(FTileCell Cell) { return FTileCell(Cell.X >> Shift, Cell.Y >> Shift); }

    /** The place of Cell among those of its chunk: from the bottom left to the right, then up */
    [[nodiscard]] static constexpr int32 GetPlace(FTileCell Cell) { return (Cell.Y & (Across - 1)) * Across + (Cell.X & (Across - 1)); }

public: // Variables
    /** How many cells it has each way, and in all */
    static constexpr int32 Shift = 5;
    static constexpr int32 Across = 1 << Shift;
    static constexpr int32 Count = Across * Across;

    /** Where it is, in chunks to the right and up */
    MPROPERTY()
    int32 X = 0;
    MPROPERTY()
    int32 Y = 0;

    /** Its cells from the bottom left to the right, then up, as text: see LTileTextLibrary */
    MPROPERTY()
    FString Tiles;
};
