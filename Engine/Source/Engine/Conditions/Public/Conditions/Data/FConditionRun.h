#pragma once

#include "Conditions/Data/FNamedEntity.h"
#include "Conditions/Data/FNamedValue.h"
#include "CoreMinimal.h"
#include "World/MEntity.h"

// What a condition looks at when it is tested
struct FConditionRun final
{
public: // Functions
    /** The value named Name, or null */
    [[nodiscard]] const FNamedValue* FindValue(FStringView Name) const;

    /** The entity named Name: who plays that part, a child of Entity, or else any in the world. Entity itself for an empty name */
    [[nodiscard]] MEntity FindEntity(FStringView Name) const;

public: // Variables
    /** The entity that the graph runs on */
    MEntity Entity;

    /** The world to look in; null for that of Entity */
    MWorld* World = nullptr;

    /** Who plays the parts that the graph names */
    TArrayView<const FNamedEntity> Roles;

    /** Whom the graph found by name so far, which makes the next time fast; null to look each time */
    class MKnownEntities* Known = nullptr;

    /** The values that the graph keeps */
    TArrayView<const FNamedValue> Values;

    /** Takes the places of the triggers among Values that a condition found on, for a graph that turns them off once it used them. Null for nobody who asks */
    TArray<int32>* UsedTriggers = nullptr;
};
