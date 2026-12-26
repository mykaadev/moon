#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/FReflectionInfo.h"

// A property that entities have, such as "Transform.Local.Location.Z", found once so that reading it is fast
struct FEntityProperty final
{
public: // Functions
    /** What it holds: a number for one of a vector */
    [[nodiscard]] EPropertyType GetType() const { return Number != IndexNone ? EPropertyType::Float : Steps.Last()->Type; }

public: // Variables
    /** The type of the component or behavior */
    const struct FComponentType* Type = nullptr;

    /** Its place among the behaviors of that type on an entity: 0 for the first, and for a component */
    int32 Index = 0;

    /** The property, after the structs that it is in */
    TArray<const FPropertyInfo*> Steps;

    /** For one number of a vector: 0 for X, 1 for Y and 2 for Z; IndexNone for the whole property */
    int32 Number = IndexNone;
};
