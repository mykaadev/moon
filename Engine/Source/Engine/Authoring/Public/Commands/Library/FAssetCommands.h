#pragma once

#include "Assets/FAssetId.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/CommandsTypes.h"
#include "Commands/MCommands.h"
#include "CoreMinimal.h"

// The commands that change the project's assets as files: they import, rename, duplicate, move and delete assets, and
// cook models for faster loads. Import copies a file into Content and gives it a .meta file with a new id. An asset
// keeps its id through a rename or a move, because the id lives in its .meta file, which goes with it; a duplicate gets
// a new id. A scene or a prefab moves with its folder and its objects. Delete moves the files to the project's
// Saved/Deleted folder, and refuses while something still points at the asset, unless --force is given. The open scene
// cannot be renamed, moved or deleted. These commands change files, not the world, so they have no undo. An asset is
// named by its id or by its path in Content, such as "Sprites/Ship.png"
//
//     FAssetCommands::Register(Commands, {.Assets = &Registry, .Scene = &Scene, .Types = &Types, .ProjectFile = File});
//     Commands.RunLine("asset.rename --asset=Sprites/Ship.png --name=Lander", EChangeSource::Console);
class FAssetCommands final
{
public: // Functions
    FAssetCommands() = delete;

    /** Registers the commands in Commands */
    static void Register(MCommands& Commands, const FAssetCommandContext& Context);

    /** Every place that points at Id: the open scene's entities, the other scenes' objects, data and input files, and
     *  the project file */
    [[nodiscard]] static TArray<FAssetReference> FindReferences(FAssetId Id, const FAssetCommandContext& Context);

    /** The assets that the asset Id points at: for a scene, those its objects use; for a data or input file, those it
     *  names */
    [[nodiscard]] static TArray<FAssetId> FindDependencies(FAssetId Id, const FAssetCommandContext& Context);

    /** The asset that Text names: its id, or its path in Content such as "Sprites/Ship.png" */
    [[nodiscard]] static TResult<FAssetEntry> FindAsset(FStringView Text, const MAssetRegistry& Assets);

    /** True for an asset that is a folder of objects with its file inside: a scene or a prefab */
    [[nodiscard]] static bool IsFolderAsset(EAssetType Type);

    /** The path of Entry in Content, such as "Sprites/Ship.png" */
    [[nodiscard]] static FString GetContentPath(const FAssetEntry& Entry, const MAssetRegistry& Assets);

    /** Why Name cannot name a file, a prefab or another asset, called Noun in the error, such as "a prefab", if it
     *  cannot: empty, with spaces around it, a dot or two dots alone, or with slashes or colons */
    [[nodiscard]] static TResult<void> CheckName(FStringView Name, FStringView Noun);

    /** Folder, a folder in Content such as Sprites/Ships, normalized; an error for a path that leaves Content */
    [[nodiscard]] static TResult<FString> CheckFolder(FStringView Folder);
};
