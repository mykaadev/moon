#pragma once

#include "CoreMinimal.h"
#include "Reflection/Library/FReflection.h"
#include "World/MEntity.h"

// A component or behavior type that tools know: its reflected description, and how to find,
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

    /** For a behavior: true when Behavior is of exactly this type. Null for a component */
    bool (*IsType)(const class MBehavior& Behavior) = nullptr;

    /** For a component: makes World hear when one is added, so it can make the subsystems used with it. Null for a behavior */
    void (*ConnectAdded)(class MWorld& World) = nullptr;

    /** True for settings that each scene holds once, on its settings entity */
    bool bSceneSettings = false;

    /** True for a behavior, a script on the entity; false for a component of plain data. An entity has one behavior of each registered type in tools */
    bool bBehavior = false;
};
