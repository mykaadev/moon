#pragma once

#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetId.h"
#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"

// The commands that change project assets as files
class LAssetCommandsLibrary final
{
public: // Functions
    LAssetCommandsLibrary() = delete;

    /** Registers the commands in Commands */
    static void Register(MCommandRegistry& Commands, const FAuthoringCommandContext& Context);

    /** Registers the commands that change whole folders in Commands */
    static void RegisterFolders(MCommandRegistry& Commands, const FAuthoringCommandContext& Context);

    /** The files that asset.import would import with Arguments */
    [[nodiscard]] static TResult<TArray<FAssetImport>> PlanImport(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** Every place that points at Id */
    [[nodiscard]] static FAssetUsers FindUsers(FAssetId Id, const FAuthoringCommandContext& Context);

    /** Every place outside the assets Ids that points at one of them */
    [[nodiscard]] static FAssetUsers FindUsers(
        TArrayView<const FAssetId> Ids, const FAuthoringCommandContext& Context);

    /** Every link of the project, each file read once; also links to assets that are gone */
    [[nodiscard]] static FAssetLinks FindLinks(const FAuthoringCommandContext& Context);

    /** The assets that Id points at, such as those a scene's objects use or a file names */
    [[nodiscard]] static TArray<FAssetId> FindDependencies(FAssetId Id, const FAuthoringCommandContext& Context);

    /** Why Name cannot name a file, prefab or asset (Noun in the error); empty when it can */
    [[nodiscard]] static TResult<void> CheckName(FStringView Name, FStringView Noun);

    /** Why the asset Entry cannot take Name: not a file's name, or taken */
    [[nodiscard]] static TResult<void> CheckRename(
        const struct FAssetEntry& Entry, FStringView Name, const class MAssetRegistry& Assets);

    /** The asset file of the asset Entry once it is called Name */
    [[nodiscard]] static FString GetRenamedPath(const struct FAssetEntry& Entry, FStringView Name);

    /** Normalizes Folder under Content; errors on a path leaving Content */
    [[nodiscard]] static TResult<FString> CheckFolder(FStringView Folder, const class MAssetRegistry& Assets);

private: // Functions
    /** asset.list */
    [[nodiscard]] static TResult<FCommandResult> List(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);
};
