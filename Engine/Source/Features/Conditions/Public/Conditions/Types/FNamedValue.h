#pragma once

#include "Core/CoreMinimal.h"

// What a value that a graph keeps can be
enum class EValueKind : uint8
{
    Flag,      // true or false
    Number,    // a number
    Text,      // one of some words
    Direction, // a way on the plane of the scene
    Trigger,   // true once, until something used it
    Place,     // a place in the scene
};

// A value with a name that a graph keeps while it runs, such as "Speed"
struct FNamedValue final
{
public: // Functions
    /** The value in words, such as "2.5" or "true" */
    [[nodiscard]] FString ToText() const;

    /** Takes the value that Text says; an error for a text that Kind does not have */
    TResult<void> Read(FStringView Text);

    /** True for a flag or a trigger that is on, and for a number that is not 0 */
    [[nodiscard]] bool IsOn() const { return Number.X != 0.0f; }

public: // Variables
    /** What names it in the graph */
    FString Name;

    /** What it is */
    EValueKind Kind = EValueKind::Number;

    /** The number, both numbers of a direction, or 1 for a flag that is on */
    FVector2 Number;

    /** The word of a text */
    FString Text;

    /** Where a place is, in the world */
    FVector Place;
};
