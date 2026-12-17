#pragma once

#include "Assets/AssetsTypes.h"
#include "Commands/CommandsTypes.h"
#include "CoreMinimal.h"
#include "World/MEntity.h"

// A property that a path such as "Transform.Local.Location" names on an entity
struct FPropertyTarget final
{
    /** The component's type */
    const struct FComponentType* Component = nullptr;

    /** The struct that holds the property: the component, or a struct inside it; null when the property is an element
     *  of a list */
    const struct FStructInfo* Owner = nullptr;

    /** The property */
    const struct FPropertyInfo* Property = nullptr;

    /** The instance of Owner in the entity's component, or the element of a list, whose address the element's property
     *  gives as it is */
    void* Object = nullptr;
};

// One value that an entity of a prefab instance holds differently from its prefab
struct FPrefabOverride final
{
    /** The entity of the instance */
    MEntity Entity;

    /** What differs: a property, such as "Sprite.Tint", or "Name" and "Active" for an entity inside the instance */
    FString Path;

    /** The prefab's value, as text; empty when the prefab's entity does not have the component */
    FString PrefabValue;

    /** The instance's value, as text */
    FString InstanceValue;
};

// One place that points at an asset
struct FAssetReference final
{
    /** Constructor */
    FAssetReference(FString InWhere, FString InField, FAssetId InHolder = FAssetId())
        : Where(MoveTemp(InWhere)), Field(MoveTemp(InField)), Holder(InHolder)
    {
    }

    /** Where the reference is, such as "Content/Scenes/Arena › Ship" or "Project Settings" */
    FString Where;

    /** The field that holds it, such as "Sprite.Texture" */
    FString Field;

    /** The asset whose file holds it; invalid for an untitled scene and the project file */
    FAssetId Holder;
};

// What the authoring commands need from the tool that runs them. Each group of commands says which of it they read;
// every function and pointer that a group does not need may be null
//
//     FAuthoringCommandContext Context;
//     Context.Types = &Application.GetComponentTypes();
//     Context.CanEdit = CanEdit;
//     FAuthoringCommands::RegisterAll(Commands, Context);
struct FAuthoringCommandContext final
{
    /** The scene document, which the scene commands change. The asset commands read its entities as they are now,
     *  unsaved changes included; null for them when no scene is open */
    TFunction<class MSceneDocument&()> GetScene{};

    /** The project's assets, where scenes and prefabs are found and new prefabs go */
    const class MAssetRegistry* Assets = nullptr;

    /** The component types that commands can add, remove, set and read */
    const class MComponentRegistry* Types = nullptr;

    /** The project's prefabs, so an instance keeps its prefab's components; null in a tool without prefabs */
    class MPrefabLibrary* Prefabs = nullptr;

    /** Reads meshes, for mesh.addparts; may be null, and then that command fails */
    class MAssetLoader* Meshes = nullptr;

    /** The project file, whose startup scene is a reference */
    FString ProjectFile;

    /** Every open scene and prefab document, with its unsaved changes: file.saveAll saves them, references are read from
     *  them, and their instances follow a prefab that prefab.apply changes. Null: only the scene */
    TFunction<TArray<class MSceneDocument*>()> GetDocuments{};

    /** Opens a prefab file as a tool shows it. Null: prefab.edit opens it in the scene document */
    TFunction<TResult<int32>(FStringView)> OpenPrefab{};

    /** False while the world, the documents and the assets must not change, such as while a game plays. Null: they
     *  always can */
    TFunction<bool()> CanEdit{};

    /** Runs after files changed or a scene was added, so the registry can scan the content folder again */
    TFunction<void()> OnFilesChanged{};

    /** The entity that commands use when --entity is left out, such as the selected one */
    TFunction<MEntity()> GetSelection{};

    /** The entities that commands which take --entities use when it is left out. Null: the one GetSelection gives */
    TFunction<TArray<MEntity>()> GetSelectedEntities{};

    /** Told about the entity that a command made or placed, or an invalid one after a deletion */
    TFunction<void(MEntity)> Select{};

    /** Told about the entities that a command made together, the last one primary. Null: Select with the last one */
    TFunction<void(TArrayView<const MEntity>)> SelectMany{};

    /** Where new entities and prefab instances go when --location is left out */
    TFunction<FVector()> GetNewLocation{};

    /** The system clipboard's text, for edit.paste. Null: commands keep their own clipboard */
    TFunction<FString()> GetClipboard{};

    /** Puts text on the system clipboard, for edit.copy. Null: commands keep their own clipboard */
    TFunction<void(FStringView)> SetClipboard{};
};
