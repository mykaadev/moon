#pragma once

#include "Core/CoreMinimal.h"
#include "GameUI/Types/GameUITypes.h"

// Where a widget is on the screen. One that is inside a list has a place for each item
struct FWidgetPlace final
{
    /** The widget, by its place in the tree */
    int32 Node = 0;

    /** The place that it sits in; IndexNone for the screen */
    int32 Parent = IndexNone;

    /** The item of the list at Parent that it shows; IndexNone when that is no list */
    int32 Item = IndexNone;

    /** The values that it reads, among those of the layout */
    int32 Values = 0;

    /** The box that cuts it, among those of the layout; IndexNone for none */
    int32 Clip = IndexNone;

    /** What stays the same for the same widget and items from one drawing to the next */
    uint64 Id = 0;

    /** Its box, in points from the corner of the canvas */
    FWidgetRect Rect;

    /** The box that it is placed in: that of its parent, of an item, or a point that it follows */
    FWidgetRect Around;

    /** Its words, with their values and in the language of the player */
    FString Words;
};
