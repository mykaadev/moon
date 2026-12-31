#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Registries/MRegistry.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "World/Objects/MWorld.h"
#include "World/Types/FComponentPart.h"
#include "World/Types/FComponentType.h"
#include "World/Types/FEntityProperty.h"
#include "World/Types/FSubsystemType.h"

class MAssetTypeRegistry;

#include <typeinfo>

// The types a game registers: components, behaviors, subsystems and settings structs
class MComponentRegistry final : public MRegistry
{
public: // Functions
    /** A registry that knows the world's own components */
    MComponentRegistry();

    MComponentRegistry(const MComponentRegistry&) = delete;
    MComponentRegistry& operator=(const MComponentRegistry&) = delete;

    /** Adds ComponentType, a reflected struct or an argument-free behavior; a type without a table is a link error */
    template <typename ComponentType>
    void Register()
    {
        const FStructInfo& Struct = LReflectionLibrary::GetStruct<ComponentType>();
        CheckRegister(FName::FromRuntime(Struct.Name), nullptr, FStringView());
        for (const FComponentType& Each : Types)
        {
            if (Each.Struct == &Struct)
            {
                return;
            }
            CheckKey(Struct, *Each.Struct);
        }
        FComponentType Type;
        Type.Struct = &Struct;
        if constexpr (TIsDerivedFrom<ComponentType, BBehavior>)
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
        AddType(Type);
    }

    /** Adds world subsystem SubsystemType, made in new worlds at once or with its first component; the last call for a type decides its place */
    template <typename SubsystemType>
    void RegisterSubsystem(FSubsystemType Type)
    {
        static_assert(TIsDerivedFrom<SubsystemType, SSubsystem>, "RegisterSubsystem takes a class that derives from SSubsystem.");
        static_assert(requires { SubsystemType(); }, "A registered subsystem needs a constructor without arguments.");
        ENGINE_CHECKF(Type.Scope == ESubsystemScope::Session || !Type.Phase, "Only a session subsystem runs in a frame phase.");
        ENGINE_CHECKF(Type.Scope == ESubsystemScope::World || (Type.UsedWith.IsEmpty() && !Type.bInEditor), "A session subsystem is made once, not with components or for editor worlds.");
        CheckRegister("a subsystem", nullptr, FStringView());
        Type.Create = []()
        {
            return MakeUnique<SubsystemType>();
        };
        Type.Key = &SubsystemTypeKey<SubsystemType>;
        PlaceSubsystemType(MoveTemp(Type));
    }

    /** The registered subsystems, in the order they start and run in their group */
    [[nodiscard]] const TArray<FSubsystemType>& GetSubsystemTypes() const { return SubsystemTypes; }

    /** The registered subsystem whose type key is Key, or null */
    [[nodiscard]] const FSubsystemType* FindSubsystemType(const void* Key) const;

    /** The registered component type of Struct, or null */
    [[nodiscard]] const FComponentType* FindByStruct(const FStructInfo& Struct) const;

    /** Adds SettingsType, a reflected settings struct a data file holds; not a component */
    template <typename SettingsType>
    void RegisterStruct()
    {
        const FStructInfo& Struct = LReflectionLibrary::GetStruct<SettingsType>();
        CheckRegister(FName::FromRuntime(Struct.Name), nullptr, FStringView());
        for (const FStructInfo* const Each : Structs)
        {
            if (Each == &Struct)
            {
                return;
            }
            CheckKey(Struct, *Each);
        }
        Structs.Add(&Struct);
    }

    /** The registered struct of settings whose key is Key, or null */
    [[nodiscard]] const FStructInfo* FindStruct(FStringView Key) const;

    /** The registered structs of settings, in the order they were registered */
    [[nodiscard]] const TArray<const FStructInfo*>& GetStructs() const { return Structs; }

    /** Adds BehaviorType when it is a behavior that tools can add; the build calls this for each M class a module's headers define */
    template <typename BehaviorType>
    void RegisterFoundBehavior()
    {
        if constexpr (TIsDerivedFrom<BehaviorType, BBehavior> && !std::is_same_v<BehaviorType, BBehavior> && !std::is_abstract_v<BehaviorType> && requires { BehaviorType(); })
        {
            Register<BehaviorType>();
        }
    }

    /** Adds ComponentType unless it is a behavior; the build calls this for each reflected F...Component struct a module's headers define */
    template <typename ComponentType>
    void RegisterFoundComponent()
    {
        if constexpr (!TIsDerivedFrom<ComponentType, BBehavior>)
        {
            Register<ComponentType>();
        }
    }

    /** Calls the RegisterSubsystem of SubsystemType, when it has one; the build calls this for each subsystem a module's headers define */
    template <typename SubsystemType>
    void RegisterFoundSubsystem()
    {
        if constexpr (requires(MComponentRegistry& Registry) { SubsystemType::RegisterSubsystem(Registry); })
        {
            SubsystemType::RegisterSubsystem(*this);
        }
    }

    /** Adds a struct of settings that each scene holds once */
    template <typename SettingsType>
    void RegisterSceneSettings()
    {
        Register<SettingsType>();
        const FStructInfo& Struct = LReflectionLibrary::GetStruct<SettingsType>();
        FComponentType* const Type = Types.FindByPredicate([&Struct](const FComponentType& Entry)
        {
            return Entry.Struct == &Struct;
        });
        ENGINE_CHECK(Type != nullptr);
        Type->bSceneSettings = true;
    }

    /** Gives Settings, a scene's settings entity, each missing scene settings struct */
    bool AddSceneSettings(FEntity Settings) const;

    /** The type named Name, such as "CSpriteComponent", or null */
    [[nodiscard]] const FComponentType* FindComponentType(FStringView Name) const;

    /** The type Name names: type name, display name or key; or null */
    [[nodiscard]] const FComponentType* FindByAnyName(FStringView Name) const;

    /** The type of the part that Name names, such as the spinner's for "Spinner-2"; or null */
    [[nodiscard]] const FComponentType* FindPartType(FStringView Name) const;

    /** The type of the part that Name names, or null; and its place among the entity's of that type, such as 1 for "Spinner-2" */
    [[nodiscard]] const FComponentType* FindPartType(FStringView Name, int32& OutIndex) const;

    /** What Path names on every entity with that component, as LEntityPropertiesLibrary::Parse finds it. It is kept, so to ask again is fast.
     *  Any thread may ask, but not while types are registered */
    [[nodiscard]] TResult<const FEntityProperty*> FindProperty(FStringView Path) const;

    /** The registered components of Entity in registration order, then its behaviors */
    [[nodiscard]] TArray<FComponentPart> GetParts(FEntity Entity) const;

    /** The part of Entity that Name names, with "-2" and on for later behaviors */
    [[nodiscard]] TOptional<FComponentPart> FindPart(FEntity Entity, FStringView Name) const;

    /** The part of Entity that Name names, added when missing */
    TOptional<FComponentPart> FindOrAddPart(FEntity Entity, FStringView Name) const;

    /** Removes Part from Entity */
    static void RemovePart(FEntity Entity, const FComponentPart& Part);

    /** The types of the parts of Entity but its name, in the order of GetParts, for AddCopies */
    [[nodiscard]] TArray<const FComponentType*> GetPartTypes(FEntity Entity) const;

    /** Gives To, an entity without parts, a copy of the parts of From, whose types PartTypes are. References to an id in Ids follow it; null for none */
    static void AddCopies(TArrayView<const FComponentType* const> PartTypes, FEntity From, FEntity To, const TMap<FEntityId, FEntityId>* Ids);

    /** Copies each registered part of From to To except the name, remapping references */
    void CopyParts(FEntity From, FEntity To, const TMap<FEntityId, FEntityId>& Ids) const;

    /** True when a registered part of Entity holds an entity reference to an id in Ids */
    [[nodiscard]] bool HasReferencesTo(FEntity Entity, const TMap<FEntityId, FEntityId>& Ids) const;

    /** Points each entity reference in Entity's parts whose id is in Ids at its mapped id */
    void RemapReferences(FEntity Entity, const TMap<FEntityId, FEntityId>& Ids) const;

    /** Gives Entity exactly the parts named by Keys, adding missing ones and removing the rest */
    void SetParts(FEntity Entity, TArrayView<const FString> Keys) const;

    /** The name of Part for people, such as "Sprite" or "Spinner (2)" */
    [[nodiscard]] static FString GetDisplayName(const FComponentPart& Part);

    /** The key of a type's first part, its name without what says its kind, such as "Body2D" */
    [[nodiscard]] static FString GetKey(const FStructInfo& Struct);

    /** The key of the part of Type at Index among the entity's of its type, such as "Spinner-2" */
    [[nodiscard]] static FString GetKey(const FStructInfo& Struct, int32 Index);

    /** Every type, in the order they were registered */
    [[nodiscard]] const TArray<FComponentType>& GetTypes() const { return Types; }

    /** Runs OnValidate on each behavior of Entity */
    static void ValidateBehaviors(FEntity Entity);

    /** Checks that each asset type a property of a registered type names is a registered type */
    void Validate(const MRegistries& AllRegistries) const override;

private:
    /** Adds Type, and the names that find it */
    void AddType(const FComponentType& Type);

    /** The part that Object is: a component of Type, or its behavior at Index */
    [[nodiscard]] static FComponentPart MakePart(const FComponentType& Type, void* Object, BBehavior* Behavior = nullptr, int32 Index = 0);

    /** Checks that Struct has another key than Taken, as files name a type by its key, without its namespace */
    void CheckKey(const FStructInfo& Struct, const FStructInfo& Taken) const
    {
        ENGINE_CHECKF(GetKey(Struct) != GetKey(Taken),
            "The module '{}' registers '{}', and files name it '{}', as they name another '{}'. Give one of them another name.",
            GetRegisteringModule(), Struct.Name, GetKey(Struct), Taken.Name);
    }

    /** The component of Entity, or null */
    template <typename ComponentType>
    [[nodiscard]] static void* FindOn(FEntity Entity)
    {
        return Entity.FindUnmarked<ComponentType>();
    }

    /** Gives Entity the component with its default values */
    template <typename ComponentType>
    static void* AddTo(FEntity Entity)
    {
        return &Entity.AddComponent<ComponentType>(ComponentType{});
    }

    /** Removes the component from Entity */
    template <typename ComponentType>
    static void RemoveFrom(FEntity Entity)
    {
        Entity.RemoveComponent<ComponentType>();
    }

    /** True when Behavior is of exactly BehaviorType */
    template <typename BehaviorType>
    [[nodiscard]] static bool IsBehaviorOf(const BBehavior& Behavior)
    {
        return typeid(Behavior) == typeid(BehaviorType);
    }

    /** Remaps entity references in the Struct object through Ids */
    static bool RemapReferences(const FStructInfo& Struct, void* Object, const TMap<FEntityId, FEntityId>& Ids, bool bOnlyFind = false);

    /** Remaps entity references in one Property value, nested ones too */
    static bool RemapValue(const FPropertyInfo& Property, void* Value, const TMap<FEntityId, FEntityId>& Ids, bool bOnlyFind);

    /** Checks that each asset type a property of Struct names is in AssetTypes */
    static void ValidateAssetTypes(const FStructInfo& Struct, const MAssetTypeRegistry& AssetTypes);

    /** How many of Parts are of Type */
    [[nodiscard]] static int32 CountParts(const TArray<FComponentPart>& Parts, const FComponentType* Type);

    /** The first behavior on Entity of exactly BehaviorType, not of a type derived from it, or null */
    template <typename BehaviorType>
    [[nodiscard]] static void* FindBehaviorOn(FEntity Entity)
    {
        for (BBehavior* const Behavior : Entity.GetBehaviors())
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
    static void* AddBehaviorTo(FEntity Entity)
    {
        return &Entity.AddBehavior<BehaviorType>();
    }

    /** Removes Entity's behavior of exactly BehaviorType */
    template <typename BehaviorType>
    static void RemoveBehaviorFrom(FEntity Entity)
    {
        if (void* const Behavior = FindBehaviorOn<BehaviorType>(Entity))
        {
            Entity.RemoveBehavior(*static_cast<BehaviorType*>(Behavior));
        }
    }

private: // Functions
    /** Adds Type behind what it runs after and before what runs after it, in place of an earlier Type with its key */
    void PlaceSubsystemType(FSubsystemType Type);

private: // Variables
    /** The types, in the order they were registered */
    TArray<FComponentType> Types;

    /** The place in Types of each type, by its name, its key and its name for people */
    TMap<FString, int32> TypeNames;

    /** The properties that were asked for, by their paths */
    mutable TMap<FString, TUniquePtr<FEntityProperty>> Properties;

    /** Guards Properties */
    mutable MMutex PropertiesMutex;

    /** The world subsystems, in the order they were registered */
    TArray<FSubsystemType> SubsystemTypes;

    /** The structs of settings that data files hold, in the order they were registered */
    TArray<const FStructInfo*> Structs;
};
