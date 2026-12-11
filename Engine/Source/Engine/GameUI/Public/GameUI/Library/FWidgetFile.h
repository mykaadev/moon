#pragma once

#include "CoreMinimal.h"
#include "GameUI/Data/FWidgetStyleSet.h"
#include "GameUI/Data/FWidgetTree.h"

class FTomlNode;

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

private: // Functions
    // Each reader keeps a field as it is when its key is missing

    /** The text of Table's Key, or empty */
    [[nodiscard]] static FString ReadString(const FTomlNode& Table, FStringView Key);

    /** Two numbers of Table's Key, such as Offset = [24, 48] */
    [[nodiscard]] static TResult<void> ReadPair(const FTomlNode& Table, FStringView Key, FStringView Where, FVector2& OutPair);

    /** The value of an enum by its name, whatever its case; an error lists the names */
    template <typename EnumType>
    [[nodiscard]] static TResult<void> ReadEnum(const FTomlNode& Table, FStringView Key, FStringView Where, EnumType& OutValue);

    /** A color of Table's Key in "#RRGGBBAA" */
    [[nodiscard]] static TResult<void> ReadColor(const FTomlNode& Table, FStringView Key, FStringView Where, FColor& OutColor);

    /** The first error among Reads, or nothing */
    template <int32 Count>
    [[nodiscard]] static TResult<void> FirstError(const TResult<void> (&Reads)[Count]);

    /** The index of the widget named ParentName among Nodes, the last one when names repeat */
    [[nodiscard]] static int32 FindParent(const TArray<FWidgetNode>& Nodes, FStringView ParentName);

    /** One [[Node]] table into Node, whose Name is already read; Tree holds the widgets before it */
    [[nodiscard]] static TResult<void> ReadNode(const FTomlNode& Table, const FWidgetTree& Tree, FStringView Where, FWidgetNode& Node);

    /** The line of each table of Text whose header is Header, such as "[[Node]]", in order, counting from 1 */
    [[nodiscard]] static TArray<int32> FindTableLines(FStringView Text, FStringView Header);

    /** One [[Style]] table into Style, whose Name is already read */
    [[nodiscard]] static TResult<void> ReadStyle(const FTomlNode& Table, FStringView Where, FWidgetStyle& Style);
};
