#pragma once

#include "Core/CoreMinimal.h"

// Where a value stands in a file: its key or its place in a list, and the value around it
struct FValuePath final
{
    /** The value that holds it; null for one at the top */
    const FValuePath* Outer = nullptr;

    /** Its key in a table; empty in a list */
    FStringView Key;

    /** Its place in a list; IndexNone in a table */
    int32 Index = IndexNone;

    /** The path as text, such as "Item.Drops[1].Title", or "Item.Drops.Title" without bIndices */
    [[nodiscard]] FString ToText(bool bIndices) const;
};
