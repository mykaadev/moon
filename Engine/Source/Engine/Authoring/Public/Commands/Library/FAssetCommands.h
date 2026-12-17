#pragma once

#include "Assets/FAssetId.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/AuthoringCommandsTypes.h"
#include "Commands/MCommands.h"
#include "CoreMinimal.h"

// The commands that change the project's assets as files: they import, rename, duplicate, move and delete assets, and
// cook models for faster loads. Import copies a file into Content and gives it a .meta file with a new id. An asset
// keeps its id through a rename or a move, because the id lives in its .meta file, which goes with it; a duplicate gets
// a new id. A scene or a prefab moves with its folder and its objects. Delete moves the files to the project's
// Saved/Deleted folder, and refuses while something still points at the asset, unless --force is given. A scene or a
// prefab that is open cannot be renamed, moved or deleted. These commands change files, not the world, so they have a
// history of their own: asset.undo takes the latest change back. The folder commands make, move and delete whole
// folders. An asset is named by its id, its path in Content with or without the extension, or its name when that is
// unique
//
// Of the context it reads Assets, Types, ProjectFile, GetScene, GetDocuments, AssetHistory, CanEdit and OnFilesChanged.
// References need no more than the first five
//
//     FAuthoringCommandContext Context;
//     Context.Assets = &Registry;
//     Context.Types = &Types;
//     Context.ProjectFile = File;
//     FAssetCommands::Register(Commands, Context);
//     Commands.RunLine("asset.rename Sprites/Ship --name=Lander", EChangeSource::Console);
class FAssetCommands final
{
public: // Functions
    FAssetCommands() = delete;

    /** Registers the commands in Commands */
    static void Register(MCommands& Commands, const FAuthoringCommandContext& Context);

    /** Registers the commands that change whole folders in Commands */
    static void RegisterFolders(MCommands& Commands, const FAuthoringCommandContext& Context);

    /** The files that asset.import would import with Arguments, with what each becomes and how; fails as it does */
    [[nodiscard]] static TResult<TArray<FAssetImport>> PlanImport(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** Every place that points at Id: the entities of the open scenes and prefabs as they are now, the objects of the
     *  others, every file that names assets, and the project file. An id in a text, such as a name, is not a use */
    [[nodiscard]] static FAssetUsers FindUsers(FAssetId Id, const FAuthoringCommandContext& Context);

    /** Every place outside the assets Ids that points at one of them; reads each file once, however many they are */
    [[nodiscard]] static FAssetUsers FindUsers(
        TArrayView<const FAssetId> Ids, const FAuthoringCommandContext& Context);

    /** The assets that the asset Id points at: for a scene, those its objects use; for a file such as a material or a
     *  style, those it names */
    [[nodiscard]] static TArray<FAssetId> FindDependencies(FAssetId Id, const FAuthoringCommandContext& Context);

    /** Why Name cannot name a file, a prefab or another asset, called Noun in the error, such as "a prefab", if it
     *  cannot: empty, with spaces around it, a dot or two dots alone, or with slashes or colons */
    [[nodiscard]] static TResult<void> CheckName(FStringView Name, FStringView Noun);

    /** Folder, a folder in Content such as Sprites/Ships or Content/Sprites/Ships, normalized and without Content; an
     *  error for a path that leaves Content, and for a folder of a module in Assets, whose files cannot change */
    [[nodiscard]] static TResult<FString> CheckFolder(FStringView Folder, const class MAssetRegistry& Assets);
};
