#pragma once

#include "Assets/AssetsTypes.h"
#include "Commands/CommandsTypes.h"
#include "CoreMinimal.h"
#include "World/MEntity.h"

// What the world's commands need from the tool that runs them. Every function may be null
struct FWorldCommandContext final
{
    /** The component types that commands can add, remove and set */
    const class MComponentRegistry* Types = nullptr;

    /** The project's prefabs, so an instance keeps its prefab's components; may be null */
    class MPrefabLibrary* Prefabs = nullptr;

    /** Reads meshes, for mesh.addparts; may be null, and then that command fails */
    class MAssetLoader* Meshes = nullptr;

    /** False while the world must not change, such as while a game plays. Null: it always can */
    TFunction<bool()> CanEdit{};

    /** The entity that commands use when --entity is left out, such as the selected one */
    TFunction<MEntity()> GetSelection{};

    /** The entities that commands which take --entities use when it is left out, such as every selected one. Null: the
     *  one GetSelection gives */
    TFunction<TArray<MEntity>()> GetSelectedEntities{};

    /** Told about the entity that a command made, or an invalid one after a deletion */
    TFunction<void(MEntity)> Select{};

    /** Told about the entities that a command made together, such as copies of each selected entity, the last one
     *  primary. Null: Select with the last one */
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
    MEntity Entity{};

    /** What differs: a property, such as "Sprite.Tint", or "Name" and "Active" for an entity inside the instance */
    FString Path{};

    /** The prefab's value, as text; empty when the prefab's entity does not have the component */
    FString PrefabValue{};

    /** The instance's value, as text */
    FString InstanceValue{};
};

// One place that points at an asset
struct FAssetReference final
{
    /** Where the reference is, such as "Content/Scenes/Arena › Ship" or "Project Settings" */
    FString Where;

    /** The field that holds it, such as "Sprite.Texture" */
    FString Field;

    /** The asset whose file holds it; invalid for an untitled scene and the project file */
    FAssetId Holder{};
};

// What the asset commands need from the tool that runs them
struct FAssetCommandContext final
{
    /** The project's assets */
    const class MAssetRegistry* Assets = nullptr;

    /** The open scene, whose entities count as they are now, unsaved changes included; may be null */
    const class MSceneDocument* Scene = nullptr;

    /** The registered components, to read the open scene's entities */
    const class MComponentRegistry* Types = nullptr;

    /** The project file, whose startup scene is a reference */
    FString ProjectFile;

    /** False while assets must not change, such as while a game plays. Null: they always can */
    TFunction<bool()> CanEdit{};

    /** Runs after files changed, so the registry can scan the content folder again */
    TFunction<void()> OnChanged{};

    /** Every open scene or prefab document, including its unsaved changes; null for a tool with one scene */
    TFunction<TArray<class MSceneDocument*>()> GetDocuments{};
};

// What the prefab commands need from the tool that runs them
struct FPrefabCommandContext final
{
    /** The project's prefabs */
    class MPrefabLibrary* Prefabs = nullptr;

    /** The project's assets, where new prefabs go */
    const class MAssetRegistry* Assets = nullptr;

    /** The registered components */
    const class MComponentRegistry* Types = nullptr;

    /** False while the world must not change, such as while a game plays. Null: it always can */
    TFunction<bool()> CanEdit{};

    /** Runs after files changed, so the registry can scan the content folder again */
    TFunction<void()> OnChanged{};

    /** Told about the entity that a command placed */
    TFunction<void(MEntity)> Select{};

    /** Where prefab.place puts an instance when --location is left out */
    TFunction<FVector()> GetNewLocation{};

    /** Every open document, whose instances follow a prefab that prefab.apply changes. Null: only the commands'
     *  world */
    TFunction<TArray<class MSceneDocument*>()> GetDocuments{};
};

// What every authoring command needs from the tool that runs them, given once. Every function may be null
struct FAuthoringCommandContext final
{
    /** The scene document, which the scene commands change and the asset commands read */
    TFunction<class MSceneDocument&()> GetScene{};

    /** The project's assets */
    const class MAssetRegistry* Assets = nullptr;

    /** The registered components */
    const class MComponentRegistry* Types = nullptr;

    /** The project's prefabs */
    class MPrefabLibrary* Prefabs = nullptr;

    /** Reads meshes, for mesh.addparts; may be null, and then that command fails */
    class MAssetLoader* Meshes = nullptr;

    /** The project file, whose startup scene is a reference */
    FString ProjectFile;

    /** Every open document, which file.saveAll saves. Null: only the scene */
    TFunction<TArray<class MSceneDocument*>()> GetDocuments{};

    /** Opens a prefab file as a tool shows it. Null: prefab.edit opens it in the scene document */
    TFunction<TResult<int32>(FStringView)> OpenPrefab{};

    /** False while the world, the documents and the assets must not change, such as while a game plays */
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
