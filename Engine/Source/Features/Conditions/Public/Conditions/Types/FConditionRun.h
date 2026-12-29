#pragma once

#include "Conditions/Types/FNamedValue.h"
#include "Core/CoreMinimal.h"
#include "World/Types/FEntitySearch.h"

// What a condition looks at when it is tested: the entity that the graph runs on, those it finds by name, and the values of the graph
struct FConditionRun final : public FEntitySearch
{
public: // Functions
    /** The value named Name, or null */
    [[nodiscard]] const FNamedValue* FindValue(FStringView Name) const;

public: // Variables
    /** The values that the graph keeps */
    TArrayView<const FNamedValue> Values;

    /** Takes the places of the triggers among Values that a condition found on, for a graph that turns them off once it used them. Null for nobody who asks */
    TArray<int32>* UsedTriggers = nullptr;
};
