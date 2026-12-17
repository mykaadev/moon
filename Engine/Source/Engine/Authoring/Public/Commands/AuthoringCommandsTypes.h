#pragma once

#include "Assets/AssetsTypes.h"
#include "Assets/Data/FAssetMeta.h"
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

// A file that could not be searched for references, so what it uses is not known
struct FUnreadAsset final
{
    /** The asset that the file belongs to, such as "Content/Scenes/Arena" */
    FString Where;

    /** Why it cannot be read */
    FString Reason;

    /** The asset; invalid for the project file */
    FAssetId Holder;
};

// What uses an asset, as far as the project's files can be read
struct FAssetUsers final
{
    /** The places that point at it */
    TArray<FAssetReference> References;

    /** The files that may point at it too */
    TArray<FUnreadAsset> Unread;

    /** True when nothing uses it for certain */
    [[nodiscard]] bool IsEmpty() const { return References.IsEmpty() && Unread.IsEmpty(); }
};

// A file that asset.import makes an asset
struct FAssetImport final
{
    /** The file to copy */
    FString Source;

    /** The type of asset it becomes */
    const struct FAssetTypeDesc* Type = nullptr;

    /** How it is imported: as the one it replaces, or as its neighbors are, without an id then */
    FAssetMeta Meta;

    /** The asset whose place it takes, with its id and settings; unset for a new one */
    TOptional<FAssetEntry> Replaced;
};

// What a move of an asset's files takes with it
enum class EAssetMoveType : uint8
{
    File,        // The source file and its .meta
    FolderAsset, // The folder of a scene or a prefab, which takes the name of its file
    Folder,      // A folder of Content with everything in it
};

// Files of Content that go from one path to another, which the same move takes back
struct FAssetMove final
{
    /** The path before: the source file, or the folder. Empty for an asset the change made, which undo puts in Saved/Deleted */
    FString Before;

    /** The path after */
    FString After;

    /** What goes along */
    EAssetMoveType Type = EAssetMoveType::File;
};

// What one asset command did to the files of Content: a step that can be undone
struct FAssetChange final
{
    /** What people read after Undo, such as "Rename Crate" */
    FString Label;

    /** The moves, in the order they were made */
    TArray<FAssetMove> Moves;

    /** An asset that changed, for a tool to show; invalid for a folder */
    FAssetId Asset;
};

// The changes of asset files that can be undone and redone. Apart from the scenes' history, so undoing in the one
// never changes the other; it lives as long as the program
struct FAssetHistory final
{
    /** The changes that Undo takes back, the latest last */
    TArray<FAssetChange> Done;

    /** The changes that Redo makes again, the latest last */
    TArray<FAssetChange> Undone;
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

    /** Where the asset commands keep what they did, for asset.undo. Null: their changes cannot be undone */
    FAssetHistory* AssetHistory = nullptr;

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
