#pragma once

#include "Conditions/Data/FNamedValue.h"
#include "CoreMinimal.h"
#include "World/MEntity.h"

// What a condition looks at when it is tested
struct FConditionRun final
{
public: // Functions
    /** The value named Name, or null */
    [[nodiscard]] const FNamedValue* FindValue(FStringView Name) const;

    /** The entity named Name: a child of Entity, or else any in its world. Entity itself for an empty name */
    [[nodiscard]] MEntity FindEntity(FStringView Name) const;

public: // Variables
    /** The entity that the graph runs on */
    MEntity Entity;

    /** The values that the graph keeps */
    TArrayView<const FNamedValue> Values;
};
