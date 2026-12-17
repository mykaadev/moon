#pragma once

#include "Commands/Library/FAssetCommands.h"
#include "CoreMinimal.h"

// What the commands that change whole folders of Content do
//
//     Commands.RunLine("folder.move Sprites/Ships --to=Art/Ships", EChangeSource::Console);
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

    /** Fails when the folder Folder in Content is not there, or is the folder of a scene or a prefab */
    [[nodiscard]] static TResult<void> CheckIsFolder(FStringView Folder, const FAuthoringCommandContext& Context);

    /** The project's assets in the folder Folder of Content and under it */
    [[nodiscard]] static TArray<FAssetEntry> GetAssetsIn(FStringView Folder, const FAuthoringCommandContext& Context);
};
