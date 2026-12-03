#pragma once

#include "CoreMinimal.h"
#include "Components/Data/FComponentType.h"

// One component or behavior of an entity, with the key that names it among the entity's others
struct FComponentPart final
{
    /** Its type */
    const FComponentType* Type = nullptr;

    /** The component or behavior */
    void* Object = nullptr;

    /** The behavior, or null for a component */
    class MBehavior* Behavior = nullptr;

    /** Its place among the entity's behaviors of the same type: 0 for the first, and for a component */
    int32 Index = 0;

    /** Its name on the entity, such as "Sprite", or "Spinner-2" for a second behavior of one type */
    FString Key{};
};
