#pragma once

#include "Core/CoreMinimal.h"

// One square of a grid laid over the world: a region to make at once, or the cell of a placement grid
struct FRegion final
{
    /** The column, along +X */
    int32 X = 0;

    /** The row, along +Y */
    int32 Y = 0;

    [[nodiscard]] bool operator==(const FRegion& Other) const = default;

    /** For maps and sets */
    [[nodiscard]] uint64 GetTypeHash() const { return (static_cast<uint64>(static_cast<uint32>(X)) << 32) | static_cast<uint32>(Y); }
};

// Where in the free part of its square a placement grid puts a start
enum class EPlacementSpread : uint8
{
    Uniform,  // Anywhere in the free part of its square
    Centered, // More often near the middle of the free part, so starts look less clumped
};

// How sparse starts are spread over the world, such as the starts of villages or dungeons: one chance in each square
// of a grid, kept apart from the starts of the neighboring squares
struct FPlacementGridSettings final
{
    /** The side of each square of the grid: about how far apart the starts are */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"))
    float Spacing = 32000.0f;

    /** The least distance between the starts of two neighboring squares; less than Spacing */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Separation = 8000.0f;

    /** The share of squares that have a start, from 0 to 1 */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f))
    float Chance = 1.0f;

    /** How the starts are spread in their squares */
    MPROPERTY(EditAnywhere, Advanced)
    EPlacementSpread Spread = EPlacementSpread::Uniform;

    /** Sets the grid apart from the others of one seed: two kinds of structure with one salt start at the same places */
    MPROPERTY(EditAnywhere, Advanced)
    int32 Salt = 0;
};

// One start that a placement grid gives
struct FPlacementSite final
{
    /** Where it is on the ground */
    FVector2 Location;

    /** The square of the grid it belongs to */
    FRegion Cell;

    /** A random number of its own, to turn or pick what starts there */
    uint64 Seed = 0;
};
