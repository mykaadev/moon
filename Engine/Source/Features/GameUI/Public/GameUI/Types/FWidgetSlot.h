#pragma once

#include "Core/CoreMinimal.h"
#include "GameUI/Types/GameUITypes.h"

// A box that a widget places the widgets inside it in, such as one item of a list
struct FWidgetSlot final
{
    /** The box InBox, for the only time that the widgets show */
    explicit FWidgetSlot(const FWidgetRect& InBox)
        : Box(InBox)
    {
    }

    /** Where it is, in units of the screen */
    FWidgetRect Box;

    /** Which item it shows; IndexNone when the widget shows no items */
    int32 Item = IndexNone;

    /** What the widgets in it read before anything else; null for nothing. It must outlive the drawing */
    const FWidgetBindings* Values = nullptr;
};
