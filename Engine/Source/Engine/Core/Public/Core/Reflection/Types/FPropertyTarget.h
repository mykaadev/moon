#pragma once

#include "Core/Reflection/Types/FReflectionInfo.h"

// A property that a path such as "Local.Location" or "Stops[0].Wait" names in an object
struct FPropertyTarget final
{
    /** The struct holding the property; null when the property is a list element */
    const FStructInfo* Owner = nullptr;

    /** The property */
    const FPropertyInfo* Property = nullptr;

    /** The Owner instance, or the list element, whose property this is */
    void* Object = nullptr;
};
