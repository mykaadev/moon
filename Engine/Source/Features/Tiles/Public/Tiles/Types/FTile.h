#pragma once

#include "Core/CoreMinimal.h"

// What one cell of a tile layer shows: a tile of its set, by its number from 1 on, and which way around it lies. 0 is no tile
struct FTile final
{
public: // Functions
    /** No tile */
    constexpr FTile() = default;

    /** The tile numbered Number, counted from 1. Turned flips it over the line from its top left to its bottom right first; then it is mirrored, and put upside down */
    explicit constexpr FTile(int32 Number, bool bMirrored = false, bool bUpsideDown = false, bool bTurned = false)
        : Bits(Number <= 0 ? 0
              : (static_cast<uint32>(Number) & NumberBits) | (bMirrored ? MirroredBit : 0) | (bUpsideDown ? UpsideDownBit : 0) | (bTurned ? TurnedBit : 0))
    {
    }

    /** Its number, counted from 1; 0 for no tile */
    [[nodiscard]] constexpr int32 GetNumber() const { return static_cast<int32>(Bits & NumberBits); }

    /** True when there is no tile */
    [[nodiscard]] constexpr bool IsEmpty() const { return Bits == 0; }

    /** True when its left and right are swapped */
    [[nodiscard]] constexpr bool IsMirrored() const { return (Bits & MirroredBit) != 0; }

    /** True when its top and bottom are swapped */
    [[nodiscard]] constexpr bool IsUpsideDown() const { return (Bits & UpsideDownBit) != 0; }

    /** True when it was flipped over the line from its top left to its bottom right before that */
    [[nodiscard]] constexpr bool IsTurned() const { return (Bits & TurnedBit) != 0; }

    /** The same tile, turned a quarter to the right as it is seen */
    [[nodiscard]] constexpr FTile TurnedRight() const { return FTile(GetNumber(), !IsUpsideDown(), IsMirrored(), !IsTurned()); }

    /** The same tile, mirrored as it is seen */
    [[nodiscard]] constexpr FTile Mirrored() const { return FTile(GetNumber(), !IsMirrored(), IsUpsideDown(), IsTurned()); }

    /** Where the point Point of the tile, from (0, 0) at its bottom left to (1, 1), is in the cell */
    [[nodiscard]] constexpr FVector2 ToCell(FVector2 Point) const
    {
        const FVector2 Turned = IsTurned() ? FVector2(1.0f - Point.Y, 1.0f - Point.X) : Point;
        return FVector2(IsMirrored() ? 1.0f - Turned.X : Turned.X, IsUpsideDown() ? 1.0f - Turned.Y : Turned.Y);
    }

    [[nodiscard]] constexpr bool operator==(const FTile& Other) const = default;

public: // Variables
    /** The bits of the number, and those of the ways it lies. The shader of tile layers reads the same */
    static constexpr uint32 NumberBits = 0x1FFFFFFF;
    static constexpr uint32 MirroredBit = 1u << 31;
    static constexpr uint32 UpsideDownBit = 1u << 30;
    static constexpr uint32 TurnedBit = 1u << 29;

    /** All of it */
    uint32 Bits = 0;
};
static_assert(sizeof(FTile) == 4, "The shader of tile layers reads 4 bytes per cell");
