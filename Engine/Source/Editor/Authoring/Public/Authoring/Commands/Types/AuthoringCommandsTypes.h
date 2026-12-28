#pragma once

#include "Assets/Types/AssetsTypes.h"
#include "Assets/Types/FAssetMeta.h"
#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/FPropertyTarget.h"
#include "World/Types/FEntity.h"

// One value that an entity of a prefab instance holds differently from its prefab
struct FPrefabOverride final
{
    /** The entity of the instance */
    FEntity Entity;

    /** What differs: a property, such as "Sprite.Tint" */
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

// One link: a place, and the asset it points at
struct FAssetLink final
{
    /** Constructor */
    FAssetLink(FAssetReference InFrom, FAssetId InUsed)
        : From(MoveTemp(InFrom)), Used(InUsed)
    {
    }

    /** The place that holds the link */
    FAssetReference From;

    /** The asset it points at, which may be gone */
    FAssetId Used;
};

// Every link between the assets, as far as the project's files can be read
struct FAssetLinks final
{
    /** The links, by the file that holds them */
    TArray<FAssetLink> Links;

    /** The files that may hold more */
    TArray<FUnreadAsset> Unread;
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
    File,   // The asset file
    Folder, // A folder of Content with everything in it
};

// Files of Content that go from one path to another, which the same move takes back
struct FAssetMove final
{
    /** The path before: the asset file or folder; empty for a new asset */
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

// The undoable asset file changes, kept apart from scene history for the program's lifetime
struct FAssetHistory final
{
    /** The changes that Undo takes back, the latest last */
    TArray<FAssetChange> Done;

    /** The changes that Redo makes again, the latest last */
    TArray<FAssetChange> Undone;
};

// What the authoring commands need from their tool
struct FAuthoringCommandContext final
{
    /** The scene document the scene commands change; null when no scene is open */
    TFunction<class MSceneDocument&()> GetScene{};

    /** The project's assets, where scenes and prefabs are found and new prefabs go */
    class MAssetRegistry* Assets = nullptr;

    /** The kinds of graphs that assets hold; null for a tool without graph commands */
    const class MGraphKindRegistry* GraphKinds = nullptr;

    /** Adds to Out what is wrong with Graph that only a tool with the whole project can tell, such as a name that another asset does not have; may be null */
    TFunction<void(const class MGraph& Graph, TArray<struct FGraphProblem>& Out)> CheckGraph{};

    /** Which assets each asset's files name, so that a search for users reads only those that matter. Null: it reads them all */
    class MAssetMentions* Mentions = nullptr;

    /** Where the asset commands keep what they did, for asset.undo */
    FAssetHistory* AssetHistory = nullptr;

    /** The component types that commands can add, remove, set and read */
    const class MComponentRegistry* Types = nullptr;

    /** The project's prefabs, so an instance keeps its prefab's components */
    class SPrefabLibrarySubsystem* Prefabs = nullptr;

    /** Reads meshes, for mesh.addparts; may be null, and then that command fails */
    class MAssetLoader* Meshes = nullptr;

    /** The project file, whose startup scene is a reference */
    FString ProjectFile;

    /** The world that shows, which is the game's while it plays. Null: the one that is edited */
    TFunction<class MWorld&()> GetShownWorld{};

    /** Every open scene and prefab document with unsaved changes; null means only the scene */
    TFunction<TArray<class MSceneDocument*>()> GetDocuments{};

    /** Opens a prefab file as a tool shows it. Null: prefab.edit opens it in the scene document */
    TFunction<TResult<int32>(FStringView)> OpenPrefab{};

    /** Runs after another scene took the place of the open one, so that a tool can show it; may be null */
    TFunction<void()> OnSceneOpened{};

    /** False while the world and assets must not change, such as during play */
    TFunction<bool()> CanEdit{};

    /** Runs after files changed or a scene was added */
    TFunction<void()> OnFilesChanged{};

    /** The entity that commands use when --entity is left out, such as the selected one */
    TFunction<FEntity()> GetSelection{};

    /** The entities that commands taking --entities use when it is left out */
    TFunction<TArray<FEntity>()> GetSelectedEntities{};

    /** Told about the entity that a command made or placed, or an invalid one after a deletion */
    TFunction<void(FEntity)> Select{};

    /** Told about the entities that a command made together */
    TFunction<void(TArrayView<const FEntity>)> SelectMany{};

    /** Where new entities and prefab instances go when --location is left out */
    TFunction<FVector()> GetNewLocation{};

    /** The system clipboard's text, for edit.paste. Null: commands keep their own clipboard */
    TFunction<FString()> GetClipboard{};

    /** Puts text on the system clipboard, for edit.copy. Null: commands keep their own clipboard */
    TFunction<void(FStringView)> SetClipboard{};
};
