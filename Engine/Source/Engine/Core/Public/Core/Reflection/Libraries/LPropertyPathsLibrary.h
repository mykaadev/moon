#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/FPropertyTarget.h"

// Finds the properties of live objects by path
class LPropertyPathsLibrary final
{
public: // Functions
    LPropertyPathsLibrary() = delete;

    /** The property Path names in Object, an instance of Struct, such as "Local.Location" or "Stops[0].Wait" */
    [[nodiscard]] static TResult<FPropertyTarget> Find(const FStructInfo& Struct, void* Object, FStringView Path);

private: // Functions
    /** Points Target, whose property is a struct or a value of any type called Name, into that value */
    [[nodiscard]] static TResult<void> EnterProperty(FPropertyTarget& Target, FStringView Name);

    /** Points Target, whose property is a list called Name, at the list's element number Element */
    [[nodiscard]] static TResult<void> EnterElement(FPropertyTarget& Target, FStringView Name, int32 Element);
};
