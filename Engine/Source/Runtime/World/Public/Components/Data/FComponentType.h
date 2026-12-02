#pragma once

#include "CoreMinimal.h"
#include "Reflection/Library/FReflection.h"
#include "World/MEntity.h"

// A component or behaviour type that tools know: its reflected description, and how to find,
// add and remove it on an entity without naming the type
struct FComponentType final
{
    /** The reflected description: the name and the properties */
    const FStructInfo* Struct = nullptr;

    /** The component of Entity, or null when it has none */
    void* (*Find)(MEntity Entity) = nullptr;

    /** Gives Entity the component with its default values. The entity must not have one yet */
    void (*Add)(MEntity Entity) = nullptr;

    /** Removes the component from Entity, when it has one */
    void (*Remove)(MEntity Entity) = nullptr;

    /** True for a behaviour, a script on the entity; false for a component of plain data. An entity has one behaviour of each registered type in tools */
    bool bBehaviour = false;
};
