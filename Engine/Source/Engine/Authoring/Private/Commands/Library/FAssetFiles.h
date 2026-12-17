#pragma once

#include "Assets/Data/FAssetMeta.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/Library/FIdSearch.h"
#include "CoreMinimal.h"

// The texts of one asset that may name other assets
struct FAssetTexts final
{
    /** The texts: the object files of a scene or prefab, or the one file of another asset */
    TArray<FString> Texts;

    /** True when they are object files */
    bool bObjects = false;

    /** Why a file of the asset cannot be read; empty when all were */
    FString Unread;
};

// The steps of the asset commands: each command's work on files, and the reading of texts that name assets
class FAssetFiles final
{
public: // Functions
    FAssetFiles() = delete;

    /** The texts of Entry that may name other assets, as an open document has them now; none for a type without any */
    [[nodiscard]] static FAssetTexts ReadTexts(const FAssetEntry& Entry, const FAuthoringCommandContext& Context);

    /** The objects of Document as they would be saved now */
    [[nodiscard]] static FAssetTexts ReadDocument(const class MSceneDocument& Document);

    /** Adds the text of the file at Path to OutTexts, or why it cannot be read */
    static void ReadInto(FAssetTexts& OutTexts, FStringView Path);

    /** The ids of the assets that Text, one of Texts, points at; fails when it cannot be understood */
    [[nodiscard]] static TResult<TArray<FFoundId>> FindIds(
        const FAssetTexts& Texts, FStringView Text, const FAuthoringCommandContext& Context);

    /** Every open scene and prefab; none for a tool without one */
    [[nodiscard]] static TArray<const class MSceneDocument*> GetDocuments(const FAuthoringCommandContext& Context);
    /** asset.import */
    [[nodiscard]] static TResult<FCommandResult> Import(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The files that asset.import names, with what each becomes; fails at the first that cannot be an asset */
    [[nodiscard]] static TResult<TArray<FAssetImport>> PlanImport(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The asset of the type Type whose file is at Path, whatever its capitals; unset when there is none */
    [[nodiscard]] static TOptional<FAssetEntry> FindNamed(
        FStringView Path, FName Type, const FAuthoringCommandContext& Context);

    /** Makes File an asset in Folder, or in the place of the one it replaces, and adds what it did to OutMoves. Gives the
     *  id */
    [[nodiscard]] static TResult<FAssetId> ImportOne(const FAssetImport& File, FStringView Folder,
        const FAuthoringCommandContext& Context, TArray<FAssetMove>& OutMoves);

    /** Gives each new one of Files the import settings in Text and the defaults for the rest; fails for a setting that
     *  none of them has */
    [[nodiscard]] static TResult<void> SetImport(TArray<FAssetImport>& Files, FStringView Text);

    /** The import settings of Replaced, or those that a new file of the type Type in Folder takes */
    [[nodiscard]] static TResult<FAssetMeta> GetImportMeta(const TOptional<FAssetEntry>& Replaced, FName Type,
        FStringView Folder, const FAuthoringCommandContext& Context);

    /** The import settings that every asset of the type Type right in Folder has, or the defaults when they differ */
    [[nodiscard]] static FAssetMeta FindAlike(FStringView Folder, FName Type, const FAuthoringCommandContext& Context);

    /** asset.create */
    [[nodiscard]] static TResult<FCommandResult> Create(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.rename */
    [[nodiscard]] static TResult<FCommandResult> Rename(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.duplicate */
    [[nodiscard]] static TResult<FCommandResult> Duplicate(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** Copies Entry into Folder as a new asset, and adds what it did to OutMoves. Gives the new id */
    [[nodiscard]] static TResult<FAssetId> DuplicateOne(const FAssetEntry& Entry, FStringView Folder,
        const FAuthoringCommandContext& Context, TArray<FAssetMove>& OutMoves);

    /** Copies Entry's files into Folder under a free name; an empty Folder is the one they are in, or for a module's
     *  asset the same folder of the project. Adds what it did to OutMoves */
    [[nodiscard]] static TResult<void> CopyFiles(const FAssetEntry& Entry, FStringView Folder,
        const FAuthoringCommandContext& Context, TArray<FAssetMove>& OutMoves);

    /** Fails when the folder of Entry, a scene or prefab, holds another asset, whose id a copy of the folder would have
     *  a second time */
    [[nodiscard]] static TResult<void> CheckFolderCopy(const FAssetEntry& Entry);

    /** asset.move */
    [[nodiscard]] static TResult<FCommandResult> Move(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.delete */
    [[nodiscard]] static TResult<FCommandResult> Delete(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.cook */
    [[nodiscard]] static TResult<FCommandResult> Cook(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The source files of the models that asset.cook cooks: the one --asset names, or every .glb model */
    [[nodiscard]] static TResult<TArray<FString>> GetModelsToCook(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The folder in Content that --folder names, as a full path; an error for a path that leaves Content */
    [[nodiscard]] static TResult<FString> GetFolder(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The asset that --asset names; with bChanges, refused for a module's asset */
    [[nodiscard]] static TResult<FAssetEntry> GetAsset(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context, bool bChanges);

    /** The assets that --asset names, one or several with commas between; with bChanges, refused for a module's asset */
    [[nodiscard]] static TResult<TArray<FAssetEntry>> GetAssets(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context, bool bChanges);

    /** Fails when something besides Entries points at one of them, or a file that cannot be read may, unless Arguments
     *  hold --force, which gives a sentence about what breaks instead; empty when nothing does */
    [[nodiscard]] static TResult<FString> CheckReferences(
        const TArray<FAssetEntry>& Entries, const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The name of the one asset in Entries, or their count, such as "3 assets" */
    [[nodiscard]] static FString Describe(const TArray<FAssetEntry>& Entries);

private: // Functions
    /** The first of Places for a message, each as its Where with its What behind it */
    template <typename PlaceType>
    [[nodiscard]] static FString List(
        const TArray<PlaceType>& Places, FString PlaceType::*Where, FString PlaceType::*What);
};
