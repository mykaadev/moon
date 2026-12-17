#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIStyle.h"

// One box of the graph: an asset, or another place that holds links, such as the project's settings
struct FReferenceNode final
{
    /** The asset; not valid for another place */
    FAssetId Id;

    /** Its name */
    FString Name;

    /** The type of asset it is, or that it is gone */
    FString Type;

    /** What its tooltip says: its place, and the fields that hold the links */
    FString Tooltip;

    /** The color and the icon of its type */
    FColor Color;
    EUIIcon Icon = EUIIcon::File;

    /** 0 for the picked asset, less than 0 for what uses it, more than 0 for what it uses */
    int32 Column = 0;

    /** Its place in the column, from the top */
    int32 Row = 0;

    /** True when there is no such asset any more */
    bool bMissing = false;
};

// One line of the graph, from the node that uses to the node that is used
struct FReferenceEdge final
{
    /** Constructor */
    FReferenceEdge(int32 InFrom, int32 InTo)
        : From(InFrom), To(InTo)
    {
    }

    /** The indices of the nodes */
    int32 From = 0;
    int32 To = 0;

    [[nodiscard]] bool operator==(const FReferenceEdge& Other) const = default;
};
