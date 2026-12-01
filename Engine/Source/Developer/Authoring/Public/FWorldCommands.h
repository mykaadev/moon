#pragma once

#include "MCommands.h"
#include "CoreMinimal.h"
#include "Reflection/FReflection.h"

// What the world's commands need from the tool that runs them. Every function may be null
struct FWorldCommandContext final
{
    /** The component types that commands can add, remove and set */
    const class MComponentRegistry* Types = nullptr;

    /** The project's prefabs, so an instance keeps its prefab's components; may be null */
    class MPrefabLibrary* Prefabs = nullptr;

    /** False while the world must not change, such as while a game plays. Null: it always can */
    TFunction<bool()> CanEdit{};

    /** The entity that commands use when --entity is left out, such as the selected one */
    TFunction<MEntity()> GetSelection{};

    /** The entities that commands which take --entities use when it is left out, such as every selected one. Null: the one GetSelection gives */
    TFunction<TArray<MEntity>()> GetSelectedEntities{};

    /** Told about the entity that a command made, or an invalid one after a deletion */
    TFunction<void(MEntity)> Select{};

    /** Told about the entities that a command made together, such as copies of each selected entity, the last one primary. Null: Select with the last one */
    TFunction<void(TArrayView<const MEntity>)> SelectMany{};

    /** Where entity.create puts an entity when --location is left out */
    TFunction<FVector()> GetNewLocation{};

    /** The system clipboard's text, for edit.paste. Null: commands keep their own clipboard */
    TFunction<FString()> GetClipboard{};

    /** Puts text on the system clipboard, for edit.copy. Null: commands keep their own clipboard */
    TFunction<void(FStringView)> SetClipboard{};
};

// A property that a path such as "Transform.Local.Location" names on an entity
struct FPropertyTarget final
{
    /** The component's type */
    const struct FComponentType* Component = nullptr;

    /** The struct that holds the property: the component, or a struct inside it */
    const FStructInfo* Owner = nullptr;

    /** The property */
    const FPropertyInfo* Property = nullptr;

    /** The instance of Owner in the entity's component */
    void* Object = nullptr;
};

// The commands that change the entities of a world: entity.create, entity.rename,
// entity.delete, entity.duplicate, entity.move (to an Outliner folder), entity.setActive,
// entity.references, folder.rename, component.add, component.remove, property.set,
// property.reset, edit.copy and edit.paste. Copy puts entities and their children on the
// clipboard as object text; paste makes them again with new ids. They change the world of the registry's transactions, so each one can be
// undone. An entity is named by its name, the first one with it, or by "#" and its number
//
//     FWorldCommands::Register(Commands, {.Types = &Application.GetComponentTypes()});
//     Commands.RunLine("property.set --entity=Ship --path=Sprite.Tint --value=\"#FF8000FF\"", EChangeSource::Console);
class FWorldCommands final
{
public: // Functions
    FWorldCommands() = delete;

    /** Registers the commands in Commands */
    static void Register(MCommands& Commands, const FWorldCommandContext& Context);

    /** Removes them */
    static void Unregister(MCommands& Commands);

    /** The entity that Reference names in World: a name, or "#" and a number */
    [[nodiscard]] static TResult<MEntity> FindEntity(MWorld& World, FStringView Reference);

    /** How commands name Entity: its name when no entity before it has the same one, "#" and its number otherwise */
    [[nodiscard]] static FString GetReference(MEntity Entity);

    /** The property that Path names on Entity: a component, by its type name or its name for people, then property names, such as "Sprite.Tint" or "FTransformComponent.Local.Location" */
    [[nodiscard]] static TResult<FPropertyTarget> FindProperty(const class MComponentRegistry& Types, MEntity Entity, FStringView Path);

    /** The component type that Name names: by its type name, its name for people, or its key in object files, such as "FBody2DComponent", "Body 2D" or "Body2D" */
    [[nodiscard]] static const struct FComponentType* FindComponentType(const class MComponentRegistry& Types, FStringView Name);

    /** Base when no entity of World has that name, otherwise Base followed by the first number that makes it free, such as "Rock 2" */
    [[nodiscard]] static FString MakeUniqueName(MWorld& World, FStringView Base);

    /** True when the value of Property in Value is within its ClampMin and ClampMax */
    [[nodiscard]] static bool IsWithinLimits(const FPropertyInfo& Property, const void* Value);
};
