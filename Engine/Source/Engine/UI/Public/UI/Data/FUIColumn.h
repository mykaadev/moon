#pragma once

#include "CoreMinimal.h"

// One column of a table
//
//     static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Name"), FUIColumn::Fixed("Size", 80.0f)};
struct FUIColumn final
{
    /** A column that is always InWidth pixels wide, before scaling */
    [[nodiscard]] static constexpr FUIColumn Fixed(FStringView InLabel, float InWidth)
    {
        FUIColumn Column;
        Column.Label = InLabel;
        Column.Width = InWidth;
        return Column;
    }

    /** A column that takes InStretch parts of the width that the fixed columns leave */
    [[nodiscard]] static constexpr FUIColumn Stretched(FStringView InLabel, float InStretch = 1.0f)
    {
        FUIColumn Column;
        Column.Label = InLabel;
        Column.Stretch = InStretch;
        return Column;
    }

    /** The header text */
    FStringView Label;

    /** Fixed width in pixels before scaling, or 0 to share the remaining width */
    float Width = 0.0f;

    /** Share of the remaining width when Width is 0, compared with the other stretching columns */
    float Stretch = 1.0f;
};
