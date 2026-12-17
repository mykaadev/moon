#pragma once

#include "Components/Data/FComponentPart.h"
#include "Components/Data/FComponentType.h"
#include "CoreMinimal.h"
#include "Modules/MRegistry.h"
#include "Reflection/Library/FReflection.h"
#include "World/Data/FSubsystemType.h"
#include "World/MWorld.h"

class MAssetTypes;

#include <typeinfo>

// The types a game registers, in the order they were registered: more than components. It holds
// the component and behavior types that tools can show, edit and save, the subsystems a scene
// makes, and the structs of settings that data files hold. The World module makes it in the
// program's registries with the world's own components in it; each module registers its own in
// its Register, since nothing registers once the registries froze:
//
//     MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
//     Types.Register<FShipComponent>();
//     Types.Register<MShipController>();
//     Types.RegisterStruct<FShipGameSettings>();
//
//     FSubsystemType Type;
//     Type.Group = ETickGroup::PrePhysics;
//     Types.RegisterSubsystem<MShipSpawner>(MoveTemp(Type));
class MComponentRegistry final : public MRegistry
{
public: // Functions
    /** A registry that knows the world's own components: name, transform, sprite, camera, static mesh, the four lights and the scene's settings */
    MComponentRegistry();

    MComponentRegistry(const MComponentRegistry&) = delete;
    MComponentRegistry& operator=(const MComponentRegistry&) = delete;

    /** Adds ComponentType: a reflected struct, or a behavior that can be made without arguments. Registering a type again changes nothing */
    template <typename ComponentType>
    void Register()
    {
        static_assert(FReflection::IsReflected<ComponentType>(), "Only a component with at least one MPROPERTY, or a behavior, can be registered.");
        const FStructInfo& Struct = FReflection::GetStruct<ComponentType>();
        CheckRegister(FName::FromRuntime(Struct.Name), nullptr, FStringView());
        if (FindComponentType(Struct.Name) != nullptr)
        {
            return;
        }
        FComponentType Type;
        Type.Struct = &Struct;
        if constexpr (TIsDerivedFrom<ComponentType, MBehavior>)
        {
            static_assert(requires { ComponentType(); }, "A behavior that tools add and load needs a constructor without arguments.");
            Type.Find = &FindBehaviorOn<ComponentType>;
            Type.Add = &AddBehaviorTo<ComponentType>;
            Type.Remove = &RemoveBehaviorFrom<ComponentType>;
            Type.IsType = &IsBehaviorOf<ComponentType>;
            Type.bBehavior = true;
        }
        else
        {
            Type.Find = &FindOn<ComponentType>;
            Type.Add = &AddTo<ComponentType>;
            Type.Remove = &RemoveFrom<ComponentType>;
            Type.ConnectAdded = &MWorld::ConnectAdded<ComponentType>;
        }
        Types.Add(Type);
    }

    /** Adds the scene subsystem SubsystemType, which worlds made afterwards make as Type says: at once, or with the first component it is used with. Registering again changes nothing */
    template <typename SubsystemType>
    void RegisterSubsystem(FSubsystemType Type)
    {
        static_assert(TIsDerivedFrom<SubsystemType, MSubsystem>, "RegisterSubsystem takes a class that derives from MSubsystem.");
        static_assert(requires { SubsystemType(); }, "A registered subsystem needs a constructor without arguments.");
        ENGINE_CHECKF(Type.Scope == ESubsystemScope::Session || !Type.Phase, "Only a session subsystem runs in a frame phase.");
        ENGINE_CHECKF(Type.Scope == ESubsystemScope::World || (Type.UsedWith.IsEmpty() && !Type.bInEditor), "A session subsystem is made once, not with components or for editor worlds.");
        CheckRegister("a subsystem", nullptr, FStringView());
        Type.Create = []()
        {
            return MakeUnique<SubsystemType>();
        };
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
        CheckRegister(FName::FromRuntime(Struct.Name), nullptr, FStringView());
        Structs.AddUnique(&Struct);
    }

    /** The registered struct of settings whose key is Key, such as "MyGameSettings" for FMyGameSettings, or null */
    [[nodiscard]] const FStructInfo* FindStruct(FStringView Key) const;

    /** The registered structs of settings, in the order they were registered */
    [[nodiscard]] const TArray<const FStructInfo*>& GetStructs() const { return Structs; }

    /** Adds a struct of settings that each scene holds once */
    template <typename SettingsType>
    void RegisterSceneSettings()
    {
        Register<SettingsType>();
        const FStructInfo& Struct = FReflection::GetStruct<SettingsType>();
        FComponentType* const Type = Types.FindByPredicate([&Struct](const FComponentType& Entry)
        {
            return Entry.Struct == &Struct;
        });
        ENGINE_CHECK(Type != nullptr);
        Type->bSceneSettings = true;
    }

    /** Gives Settings, a scene's settings entity, each scene settings struct it lacks, with its defaults. True when it added one */
    bool AddSceneSettings(MEntity Settings) const;

    /** The type named Name, such as "FSpriteComponent", or null */
    [[nodiscard]] const FComponentType* FindComponentType(FStringView Name) const;

    /** The type that Name names: its type's name, its display name or its key, such as FBody2DComponent, Body 2D or Body2D; or null */
    [[nodiscard]] const FComponentType* FindByAnyName(FStringView Name) const;

    /** The type of the part that Name names, such as the spinner's for "Spinner-2"; or null */
    [[nodiscard]] const FComponentType* FindPartType(FStringView Name) const;

    /** The components of Entity that are registered, in the order they were registered, then its registered behaviors in the order they run */
    [[nodiscard]] TArray<FComponentPart> GetParts(MEntity Entity) const;

    /** The part of Entity that Name names: a type's name as FindByAnyName takes it, with "-2" and on for the second behavior of a type and on; or nothing */
    [[nodiscard]] TOptional<FComponentPart> FindPart(MEntity Entity, FStringView Name) const;

    /** The part of Entity that Name names, added when missing (a behavior goes after the others of its type); nothing for an unknown name */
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
    static void ValidateBehaviors(MEntity Entity);

    /** Checks that each asset type a property of a registered type names is a registered type */
    void Validate(const MRegistries& AllRegistries) const override;

private:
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
        Entity.AddComponent<ComponentType>(ComponentType{});
    }

    /** Removes the component from Entity */
    template <typename ComponentType>
    static void RemoveFrom(MEntity Entity)
    {
        Entity.RemoveComponent<ComponentType>();
    }

    /** True when Behavior is of exactly BehaviorType */
    template <typename BehaviorType>
    [[nodiscard]] static bool IsBehaviorOf(const MBehavior& Behavior)
    {
        return typeid(Behavior) == typeid(BehaviorType);
    }

    /** Points each entity reference in Object, a Struct, whose id is in Ids at its mapped id; bOnlyFind changes nothing. True when one was found */
    static bool RemapReferences(const FStructInfo& Struct, void* Object, const TMap<FEntityId, FEntityId>& Ids, bool bOnlyFind = false);

    /** Points the entity references in Value, one value of Property, inside structs and lists too, at their mapped ids; bOnlyFind changes nothing. True when one was found */
    static bool RemapValue(const FPropertyInfo& Property, void* Value, const TMap<FEntityId, FEntityId>& Ids, bool bOnlyFind);

    /** Checks that each asset type a property of Struct names, inside structs and lists too, is in AssetTypes */
    static void ValidateAssetTypes(const FStructInfo& Struct, const MAssetTypes& AssetTypes);

    /** How many of Parts are of Type */
    [[nodiscard]] static int32 CountParts(const TArray<FComponentPart>& Parts, const FComponentType* Type);

    /** The type that Name names, without a place, and the place that its "-2" and on give; null for none */
    [[nodiscard]] const FComponentType* ParseName(FStringView Name, int32& OutIndex) const;

    /** The first behavior on Entity of exactly BehaviorType, not of a type derived from it, or null */
    template <typename BehaviorType>
    [[nodiscard]] static void* FindBehaviorOn(MEntity Entity)
    {
        for (MBehavior* const Behavior : Entity.GetBehaviors())
        {
            if (IsBehaviorOf<BehaviorType>(*Behavior))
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
};
