#pragma once

#include "CoreMinimal.h"
#include "Reflection/Library/FReflection.h"
#include "Components/Data/FComponentType.h"
#include "World/MWorld.h"

#include <type_traits>
#include <typeinfo>

// The component and behaviour types that tools can show, edit and save, in the order they were
// registered. The application owns one; the world's own components are in it from the start, and
// a game registers its own components and behaviours in its RegisterComponents:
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

    /** Adds ComponentType: a reflected struct, or a behaviour that can be made without arguments. Registering a type again changes nothing */
    template <typename ComponentType>
    void Register()
    {
        static_assert(FReflection::IsReflected<ComponentType>(), "Only a component with at least one MPROPERTY, or a behaviour, can be registered.");
        const FStructInfo& Struct = FReflection::GetStruct<ComponentType>();
        if (Find(Struct.Name) != nullptr)
        {
            return;
        }
        if constexpr (std::is_base_of_v<MBehaviour, ComponentType>)
        {
            static_assert(std::is_default_constructible_v<ComponentType>, "A behaviour that tools add and load needs a constructor without arguments.");
            Types.Add({.Struct = &Struct, .Find = &FindBehaviourOn<ComponentType>, .Add = &AddBehaviourTo<ComponentType>, .Remove = &RemoveBehaviourFrom<ComponentType>, .bBehaviour = true});
        }
        else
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

    /** The first behaviour on Entity of exactly BehaviourType, not of a type derived from it, or null */
    template <typename BehaviourType>
    [[nodiscard]] static void* FindBehaviourOn(MEntity Entity)
    {
        for (MBehaviour* const Behaviour : Entity.GetBehaviours())
        {
            if (typeid(*Behaviour) == typeid(BehaviourType))
            {
                return static_cast<BehaviourType*>(Behaviour);
            }
        }
        return nullptr;
    }

    /** Gives Entity a behaviour of BehaviourType with its default values, after its others */
    template <typename BehaviourType>
    static void AddBehaviourTo(MEntity Entity)
    {
        Entity.AddBehaviour<BehaviourType>();
    }

    /** Removes Entity's behaviour of exactly BehaviourType */
    template <typename BehaviourType>
    static void RemoveBehaviourFrom(MEntity Entity)
    {
        if (void* const Behaviour = FindBehaviourOn<BehaviourType>(Entity))
        {
            Entity.RemoveBehaviour(*static_cast<BehaviourType*>(Behaviour));
        }
    }

private: // Variables
    /** The types, in the order they were registered */
    TArray<FComponentType> Types;
};
