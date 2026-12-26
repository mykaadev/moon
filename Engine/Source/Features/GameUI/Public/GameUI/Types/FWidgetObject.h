#pragma once

#include "Core/CoreMinimal.h"

// The object of a widget that a class of the game draws
struct FWidgetObject final
{
    /** The widget; null when a widget has no class */
    TSharedPtr<class WWidget> Widget;

    /** The same object, as its description reads it */
    void* Object = nullptr;

    /** The description of its class */
    const struct FStructInfo* Struct = nullptr;

    /** Makes another widget of the class, with its default values */
    FWidgetObject (*Make)() = nullptr;
};
