#pragma once

#include "Core/CoreMinimal.h"

// How a solid works on another one
enum class EBlockoutCombine : uint8
{
    Join, // Both become one, and what is inside is gone
    Cut,  // The second takes its room out of the first
    Keep, // Only the room that both share is left
};

// The part of a solid that a sight line meets
struct FBlockoutHit final
{
    /** The face */
    int32 Face = IndexNone;

    /** How far along the sight line it is, in lengths of its direction */
    float Distance = 0.0f;

    /** Where it is */
    FVector Location;
};

// A side of a face: the line between two points
struct FBlockoutEdge final
{
    /** The points by their number, the lower one first */
    int32 First = IndexNone;
    int32 Second = IndexNone;

    /** No side */
    FBlockoutEdge() = default;

    /** The side between A and B, whichever way around */
    FBlockoutEdge(int32 A, int32 B)
        : First(LMathLibrary::Min(A, B))
        , Second(LMathLibrary::Max(A, B))
    {
    }

    /** True when both are the same side */
    [[nodiscard]] bool operator==(const FBlockoutEdge& Other) const = default;
};
