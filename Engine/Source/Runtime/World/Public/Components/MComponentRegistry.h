#pragma once

#include "Components/Data/FComponentPart.h"
#include "Components/Data/FComponentType.h"
#include "CoreMinimal.h"
#include "Reflection/Library/FReflection.h"
#include "World/Data/FSubsystemType.h"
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
            Types.Add({.Struct = &Struct, .Find = &FindBehaviorOn<ComponentType>, .Add = &AddBehaviorTo<ComponentType>, .Remove = &RemoveBehaviorFrom<ComponentType>, .IsType = &IsBehaviorOf<ComponentType>, .bBehavior = true});
        }
        else
        {
            Types.Add({.Struct = &Struct, .Find = &FindOn<ComponentType>, .Add = &AddTo<ComponentType>, .Remove = &RemoveFrom<ComponentType>, .ConnectAdded = &MWorld::ConnectAdded<ComponentType>});
        }
    }

    /** Adds the scene subsystem SubsystemType, which worlds made with this registry make as Type says: at once, or when a component it is used with is first added. Register it before the first world is made: a world made earlier never makes it. Registering it again changes nothing */
    template <typename SubsystemType>
    void RegisterSubsystem(FSubsystemType Type)
    {
        static_assert(std::is_base_of_v<MSubsystem, SubsystemType>, "RegisterSubsystem takes a class that derives from MSubsystem.");
        ENGINE_CHECKF(Type.Create, "A registered subsystem needs a Create function.");
        Type.Key = &SubsystemTypeKey<SubsystemType>;
        Type.Index = SubsystemTypes.Num();
        if (FindSubsystemType(Type.Key) == nullptr)
        {
            SubsystemTypes.Add(MoveTemp(Type));
        }
    }

    /** The registered subsystems, in the order they were registered: the order they run in within their group */
    [[nodiscard]] const TArray<FSubsystemType>& GetSubsystemTypes() const { return SubsystemTypes; }

    /** The registered subsystem whose type key is Key, or null */
    [[nodiscard]] const FSubsystemType* FindSubsystemType(const void* Key) const;

    /** The registered component type of Struct, or null */
    [[nodiscard]] const FComponentType* FindByStruct(const FStructInfo& Struct) const;

    /** Adds SettingsType, a reflected struct of settings that a data file holds, such as a game's settings; it is not a component. Registering it again changes nothing */
    template <typename SettingsType>
    void RegisterStruct()
    {
        static_assert(FReflection::IsReflected<SettingsType>(), "Only a struct with at least one MPROPERTY can be registered.");
        const FStructInfo& Struct = FReflection::GetStruct<SettingsType>();
        if (!Structs.Contains(&Struct))
        {
            Structs.Add(&Struct);
            StructMakers.Add(&RunOnNew<SettingsType>);
        }
    }

    /** Reads Document, a file of settings, into Object, an instance of Struct: its one table, named by Struct's key, such as [ShipGameSettings]; adds to OutUnknownKeys the keys Struct does not have. Fails when the document holds another table, and names both */
    [[nodiscard]] static TResult<void> ReadStruct(const FStructInfo& Struct, void* Object, FStringView Document, TArray<FString>* OutUnknownKeys = nullptr);

    /** The file of settings that holds Object, an instance of Struct: one table named by Struct's key, with the values that differ from its defaults */
    [[nodiscard]] static FString WriteStruct(const FStructInfo& Struct, const void* Object);

    /** Makes an instance of the registered struct of settings Struct, with its defaults, and runs Function on it; the instance lives only during the call */
    void WithNewStruct(const FStructInfo& Struct, const TFunction<void(void*)>& Function) const;

    /** The registered struct of settings whose key is Key, such as "OutpostGameSettings" for FOutpostGameSettings, or null */
    [[nodiscard]] const FStructInfo* FindStruct(FStringView Key) const;

    /** The registered structs of settings, in the order they were registered */
    [[nodiscard]] const TArray<const FStructInfo*>& GetStructs() const { return Structs; }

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

    /** The type that Name names: its type's name, its display name or its key, such as FBody2DComponent, Body 2D or Body2D; or null */
    [[nodiscard]] const FComponentType* FindByAnyName(FStringView Name) const;

    /** The type of the part that Name names, such as the spinner's for "Spinner-2"; or null */
    [[nodiscard]] const FComponentType* FindPartType(FStringView Name) const;

    /** The components of Entity that are registered, in the order they were registered, then its registered behaviors in the order they run */
    [[nodiscard]] TArray<FComponentPart> GetParts(MEntity Entity) const;

    /** The part of Entity that Name names: a type's name as FindByAnyName takes it, with "-2" and on for the second behavior of a type and on; or nothing */
    [[nodiscard]] TOptional<FComponentPart> FindPart(MEntity Entity, FStringView Name) const;

    /** The part of Entity that Name names, added first when the entity lacks it: a missing behavior is added after the others, with any before it of its type; nothing for a name no type has */
    TOptional<FComponentPart> FindOrAddPart(MEntity Entity, FStringView Name) const;

    /** Removes Part from Entity */
    static void RemovePart(MEntity Entity, const FComponentPart& Part);

    /** Gives To each registered part of From but the name, with From's saved values; an entity reference to an id in Ids points at the id it maps to */
    void CopyParts(MEntity From, MEntity To, const TMap<FEntityId, FEntityId>& Ids) const;

    /** True when a registered part of Entity holds an entity reference to an id in Ids */
    [[nodiscard]] bool HasReferencesTo(MEntity Entity, const TMap<FEntityId, FEntityId>& Ids) const;

    /** Points each entity reference in Entity's registered parts whose id is in Ids at the id it maps to */
    void RemapReferences(MEntity Entity, const TMap<FEntityId, FEntityId>& Ids) const;

    /** Gives Entity exactly the parts named by Keys, the behaviors in their order, adding the missing ones with their defaults and removing the others */
    void SetParts(MEntity Entity, TArrayView<const FString> Keys) const;

    /** The name of Part for people, such as "Sprite", or "Spinner (2)" for a second behavior of one type */
    [[nodiscard]] static FString GetDisplayName(const FComponentPart& Part);

    /** The key of a type's first part, its name without its prefix or "Component", such as "Body2D" */
    [[nodiscard]] static FString GetKey(const FStructInfo& Struct);

    /** The key of the part of Type at Index among the entity's of its type, such as "Spinner-2" */
    [[nodiscard]] static FString GetKey(const FStructInfo& Struct, int32 Index);

    /** Every type, in the order they were registered */
    [[nodiscard]] const TArray<FComponentType>& GetTypes() const { return Types; }

    /** Runs OnValidate on each behavior of Entity */
    static void Validate(MEntity Entity);

private:
    /** Runs Function on a new SettingsType with its defaults */
    template <typename SettingsType>
    static void RunOnNew(const TFunction<void(void*)>& Function)
    {
        SettingsType Object{};
        Function(&Object);
    }

    /** The component of Entity, or null */
    template <typename ComponentType>
    [[nodiscard]] static void* FindOn(MEntity Entity)
    {
        return Entity.FindUnmarked<ComponentType>();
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

    /** True when Behavior is of exactly BehaviorType */
    template <typename BehaviorType>
    [[nodiscard]] static bool IsBehaviorOf(const MBehavior& Behavior)
    {
        return typeid(Behavior) == typeid(BehaviorType);
    }

    /** Points each entity reference in Object, a Struct, whose id is in Ids at the id it maps to; with bOnlyFind, changes nothing. True when one was found */
    static bool RemapReferences(const FStructInfo& Struct, void* Object, const TMap<FEntityId, FEntityId>& Ids, bool bOnlyFind = false);

    /** Points the entity references in Value, one value of Property, whose ids are in Ids at the ids they map to: inside structs and lists too; with bOnlyFind, changes nothing. True when one was found */
    static bool RemapValue(const FPropertyInfo& Property, void* Value, const TMap<FEntityId, FEntityId>& Ids, bool bOnlyFind);

    /** The type that Name names, without a place, and the place that its "-2" and on give; null for none */
    [[nodiscard]] const FComponentType* ParseName(FStringView Name, int32& OutIndex) const;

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

    /** The scene subsystems, in the order they were registered */
    TArray<FSubsystemType> SubsystemTypes;

    /** The structs of settings that data files hold, in the order they were registered */
    TArray<const FStructInfo*> Structs;

    /** For each struct of settings, at the same index, the function that runs a function on a new instance */
    TArray<void (*)(const TFunction<void(void*)>&)> StructMakers;
};
