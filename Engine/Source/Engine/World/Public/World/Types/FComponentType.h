#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "World/Types/FEntity.h"

// A component or behavior type tools know: its description and how to find, add and remove it
struct FComponentType final
{
    /** The reflected description: the name and the properties */
    const FStructInfo* Struct = nullptr;

    /** The component of Entity, or null when it has none */
    void* (*Find)(FEntity Entity) = nullptr;

    /** Gives Entity the component with its default values, and returns it. The entity must not have one yet */
    void* (*Add)(FEntity Entity) = nullptr;

    /** Removes the component from Entity, when it has one */
    void (*Remove)(FEntity Entity) = nullptr;

    /** For a behavior: true when Behavior is of exactly this type. Null for a component */
    bool (*IsType)(const class BBehavior& Behavior) = nullptr;

    /** For a component: makes World hear when one is added so it can make its subsystems */
    void (*ConnectAdded)(class MWorld& World) = nullptr;

    /** True for settings that each scene holds once, on its settings entity */
    bool bSceneSettings = false;

    /** True for a behavior, a script on the entity; false for plain-data components */
    bool bBehavior = false;
};
