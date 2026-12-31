#pragma once

#include "Core/CoreMinimal.h"

// By which column a table shows its rows. The code that draws the table puts them in that order
struct FUITableSort final
{
    /** The column, or IndexNone for the order that the rows have by themselves */
    int32 Column = IndexNone;

    /** True from the last to the first */
    bool bDown = false;

    [[nodiscard]] bool operator==(const FUITableSort& Other) const = default;
};
