#pragma once

#include "Commands/Library/FAssetCommands.h"
#include "CoreMinimal.h"

// The commands that change whole folders of Content
class FAssetFolders final
{
public: // Functions
    FAssetFolders() = delete;

    /** folder.create */
    [[nodiscard]] static TResult<FCommandResult> Create(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** folder.move */
    [[nodiscard]] static TResult<FCommandResult> Move(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** folder.delete */
    [[nodiscard]] static TResult<FCommandResult> Delete(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

private: // Functions
    /** The path in Content of the folder that the input Input names; fails for Content itself */
    [[nodiscard]] static TResult<FString> GetFolder(
        const MCommandArguments& Arguments, FStringView Input, const FAuthoringCommandContext& Context);

    /** The folder that --folder names, with the capitals of the disk; fails when it holds the entities of a scene or a prefab */
    [[nodiscard]] static TResult<FString> FindFolder(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The folder Folder in Content with the capitals of the disk; fails when it is not there */
    [[nodiscard]] static TResult<FString> FindOnDisk(FStringView Folder, const FAuthoringCommandContext& Context);

    /** Fails when Folder in Content holds the entities of a scene or a prefab */
    [[nodiscard]] static TResult<void> CheckIsFree(FStringView Folder, const FAuthoringCommandContext& Context);

    /** The project's assets in the folder Folder of Content and under it */
    [[nodiscard]] static TArray<FAssetEntry> GetAssetsIn(FStringView Folder, const FAuthoringCommandContext& Context);
};
