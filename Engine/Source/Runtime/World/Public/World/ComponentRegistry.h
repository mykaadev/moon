#pragma once

#include "CoreMinimal.h"
#include "Reflection/Reflection.h"
#include "World/World.h"

// A component type that tools know: its reflected description, and how to find, add and
// remove it on an entity without naming the type
struct FComponentType final
{
    /** The reflected description: the name and the properties */
    const FStructInfo* Struct = nullptr;

    /** The component of Entity, or null when it has none */
    void* (*Find)(FEntity Entity) = nullptr;

    /** Gives Entity the component with its default values. The entity must not have one yet */
    void (*Add)(FEntity Entity) = nullptr;

    /** Removes the component from Entity, when it has one */
    void (*Remove)(FEntity Entity) = nullptr;
};

// The component types that tools can show, edit and save, in the order they were registered.
// The application owns one; the world's own components are in it from the start, and a game
// registers its own in OnStart:
//
//     Application.GetComponentTypes().Register<FShipComponent>();
//
// Owner of:   the list of component types
// Writes:     Register
// Reads:      Find, GetTypes
// Events:     none
// Uses:       reflection, the world
// Saved:      nothing
class MComponentRegistry final
{
public: // Functions
    /** A registry that knows the world's own components: name, transform, sprite, camera, the scene's settings, and the 2D physics body and collider */
    MComponentRegistry();

    MComponentRegistry(const MComponentRegistry&) = delete;
    MComponentRegistry& operator=(const MComponentRegistry&) = delete;

    /** Adds ComponentType, a reflected struct. Registering a type again changes nothing */
    template <typename ComponentType>
    void Register()
    {
        static_assert(FReflection::IsReflected<ComponentType>(), "Only a component with at least one MPROPERTY can be registered.");
        const FStructInfo& Struct = FReflection::GetStruct<ComponentType>();
        if (Find(Struct.Name) == nullptr)
        {
            Types.Add({.Struct = &Struct, .Find = &FindOn<ComponentType>, .Add = &AddTo<ComponentType>, .Remove = &RemoveFrom<ComponentType>});
        }
    }

    /** The type named Name, such as "FSpriteComponent", or null */
    [[nodiscard]] const FComponentType* Find(FStringView Name) const;

    /** Every type, in the order they were registered */
    [[nodiscard]] const TArray<FComponentType>& GetTypes() const { return Types; }

private:
    /** The component of Entity, or null */
    template <typename ComponentType>
    [[nodiscard]] static void* FindOn(FEntity Entity)
    {
        return Entity.Find<ComponentType>();
    }

    /** Gives Entity the component with its default values */
    template <typename ComponentType>
    static void AddTo(FEntity Entity)
    {
        Entity.Add<ComponentType>(ComponentType{});
    }

    /** Removes the component from Entity */
    template <typename ComponentType>
    static void RemoveFrom(FEntity Entity)
    {
        Entity.Remove<ComponentType>();
    }

private: // Variables
    /** The types, in the order they were registered */
    TArray<FComponentType> Types;
};
