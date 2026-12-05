#pragma once

#include "CoreMinimal.h"
#include "GameUI/Data/FWidgetStyleSet.h"
#include "GameUI/Data/FWidgetTree.h"

// Reads .widget and .style files: TOML with a table per widget or style, in the order they are
// drawn. A widget names its parent, which comes before it:
//
//     [Widget]
//     Styles = "<the .style asset's id>"
//
//     [[Node]]
//     Name = "Oxygen"
//     Kind = "Bar"                 # Panel, Text, Bar, Image or Button
//     Anchor = "TopLeft"           # TopLeft, Top, TopRight, Left, Center, Right, BottomLeft, Bottom, BottomRight or Fill
//     Offset = [24, 48]
//     Size = [220, 14]
//     Style = "Oxygen"
//     Value = "Oxygen"             # the number that fills it
//     Visible = "!Paused"
//     Follow = "Bay"               # sits on the bound screen point Bay, kept to its Anchor around it
class FWidgetFile final
{
public: // Functions
    FWidgetFile() = delete;

    /** The widgets of a .widget file's Text; FileName names it in errors */
    [[nodiscard]] static TResult<FWidgetTree> ParseTree(FStringView Text, FStringView FileName);

    /** The styles of a .style file's Text */
    [[nodiscard]] static TResult<FWidgetStyleSet> ParseStyles(FStringView Text, FStringView FileName);

    /** The name of an anchor, kind or alignment, as files write it */
    [[nodiscard]] static FStringView GetName(EWidgetAnchor Anchor);
    [[nodiscard]] static FStringView GetName(EWidgetKind Kind);
    [[nodiscard]] static FStringView GetName(EWidgetAlign Align);
};
