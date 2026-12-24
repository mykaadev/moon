#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Style/StyleNames.h"

// One box of a graph, as it is drawn
struct FGraphNodeView final
{
    /** What names it, the same each time the graph is made, such as an id */
    FString Id;

    /** The text on it */
    FString Title;

    /** The faint text below the title, such as its type */
    FString Detail;

    /** What its tooltip says */
    FString Tooltip;

    /** Its icon and the color of that */
    EUIIcon Icon = EUIIcon::None;
    EUIHue Hue = EUIHue::Gray;

    /** The asset it stands for; not valid for none. Its menu then has what an asset can do */
    FAssetId Asset;

    /** The place of its middle, in points at the zoom 1 */
    FVector2 Place;

    /** In a graph of columns: 0 for the middle column, less for the left, more for the right */
    int32 Column = 0;

    /** In a graph of columns: its place in the column, from the top */
    int32 Row = 0;

    /** True for the box that the graph is about */
    bool bMain = false;

    /** True when something is wrong with it, such as an asset that is gone */
    bool bBroken = false;
};

// One line of a graph, from the right side of a box to the left side of another one
struct FGraphLinkView final
{
    /** Constructor */
    FGraphLinkView(int32 InFrom, int32 InTo)
        : From(InFrom), To(InTo)
    {
    }

    /** The indices of the boxes */
    int32 From = 0;
    int32 To = 0;

    /** True for a line that matters more than the others */
    bool bStrong = false;

    [[nodiscard]] bool operator==(const FGraphLinkView& Other) const = default;
};
