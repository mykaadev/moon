#pragma once

#include "CoreMinimal.h"
#include "Reflection/Library/FReflection.h"
#include "Components/Data/FComponentType.h"
#include "World/MWorld.h"

#include <type_traits>
#include <typeinfo>

// The component and behavior types that tools can show, edit and save, in the order they were
// registered. The application owns one; the world's own components are in it from the start, and
// a game registers its own components and behaviors in its RegisterComponents:
//
//     Types.Register<FShipComponent>();
//     Types.Register<MShipController>();
class MComponentRegistry final
{
public: // Functions
    /** A registry that knows the world's own components: name, transform, sprite, camera, the scene's settings, and the 2D physics body and collider */
    MComponentRegistry();

    MComponentRegistry(const MComponentRegistry&) = delete;
    MComponentRegistry& operator=(const MComponentRegistry&) = delete;

    /** Adds ComponentType: a reflected struct, or a behavior that can be made without arguments. Registering a type again changes nothing */
    template <typename ComponentType>
    void Register()
    {
        static_assert(FReflection::IsReflected<ComponentType>(), "Only a component with at least one MPROPERTY, or a behavior, can be registered.");
        const FStructInfo& Struct = FReflection::GetStruct<ComponentType>();
        if (Find(Struct.Name) != nullptr)
        {
            return;
        }
        if constexpr (std::is_base_of_v<MBehavior, ComponentType>)
        {
            static_assert(std::is_default_constructible_v<ComponentType>, "A behavior that tools add and load needs a constructor without arguments.");
            Types.Add({.Struct = &Struct, .Find = &FindBehaviorOn<ComponentType>, .Add = &AddBehaviorTo<ComponentType>, .Remove = &RemoveBehaviorFrom<ComponentType>, .bBehavior = true});
        }
        else
        {
            Types.Add({.Struct = &Struct, .Find = &FindOn<ComponentType>, .Add = &AddTo<ComponentType>, .Remove = &RemoveFrom<ComponentType>});
        }
    }

    /** Adds a struct of settings that each scene holds once */
    template <typename SettingsType>
    void RegisterSceneSettings()
    {
        Register<SettingsType>();
        Types.Last().bSceneSettings = true;
    }

    /** Gives Settings, a scene's settings entity, each scene settings struct it lacks, with its defaults. True when it added one */
    bool AddSceneSettings(MEntity Settings) const;

    /** The type named Name, such as "FSpriteComponent", or null */
    [[nodiscard]] const FComponentType* Find(FStringView Name) const;

    /** Every type, in the order they were registered */
    [[nodiscard]] const TArray<FComponentType>& GetTypes() const { return Types; }

    /** Runs OnValidate on each behavior of Entity */
    static void Validate(MEntity Entity);

private:
    /** The component of Entity, or null */
    template <typename ComponentType>
    [[nodiscard]] static void* FindOn(MEntity Entity)
    {
        return Entity.Find<ComponentType>();
    }

    /** Gives Entity the component with its default values */
    template <typename ComponentType>
    static void AddTo(MEntity Entity)
    {
        Entity.Add<ComponentType>(ComponentType{});
    }

    /** Removes the component from Entity */
    template <typename ComponentType>
    static void RemoveFrom(MEntity Entity)
    {
        Entity.Remove<ComponentType>();
    }

    /** The first behavior on Entity of exactly BehaviorType, not of a type derived from it, or null */
    template <typename BehaviorType>
    [[nodiscard]] static void* FindBehaviorOn(MEntity Entity)
    {
        for (MBehavior* const Behavior : Entity.GetBehaviors())
        {
            if (typeid(*Behavior) == typeid(BehaviorType))
            {
                return static_cast<BehaviorType*>(Behavior);
            }
        }
        return nullptr;
    }

    /** Gives Entity a behavior of BehaviorType with its default values, after its others */
    template <typename BehaviorType>
    static void AddBehaviorTo(MEntity Entity)
    {
        Entity.AddBehavior<BehaviorType>();
    }

    /** Removes Entity's behavior of exactly BehaviorType */
    template <typename BehaviorType>
    static void RemoveBehaviorFrom(MEntity Entity)
    {
        if (void* const Behavior = FindBehaviorOn<BehaviorType>(Entity))
        {
            Entity.RemoveBehavior(*static_cast<BehaviorType*>(Behavior));
        }
    }

private: // Variables
    /** The types, in the order they were registered */
    TArray<FComponentType> Types;
};
