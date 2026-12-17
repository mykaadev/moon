#pragma once

#include "Assets/Data/FAssetMeta.h"
#include "Commands/Library/FAssetCommands.h"
#include "CoreMinimal.h"

// The steps of the asset commands: each command's work on files, and the reading of texts that name assets
class FAssetFiles final
{
public: // Types
    /** One place in a text where an id appears */
    struct FTextReference final
    {
        /** The name of the object, when the text is an object file */
        FString ObjectName;

        /** The field that holds the id, such as "Sprite.Texture" */
        FString Field;
    };

public: // Functions
    FAssetFiles() = delete;

    /** The places in Text where IdText appears; an object file's display name is not a reference */
    [[nodiscard]] static TArray<FTextReference> FindInText(FStringView Text, FStringView IdText, bool bObjectFile = false);

    /** The texts that may name other assets: a scene's objects (the open scene's entities as they are now), or a data
     *  or input file; none for other assets */
    [[nodiscard]] static TArray<FString> ReadTexts(const FAssetEntry& Entry, const FAuthoringCommandContext& Context);

    /** The open scene, or null for a tool without one */
    [[nodiscard]] static const class MSceneDocument* FindOpenScene(const FAuthoringCommandContext& Context);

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

    /** Fails when something besides Entries points at one of them, unless Arguments hold --force, which gives a
     *  sentence about what breaks instead; empty when nothing does */
    [[nodiscard]] static TResult<FString> CheckReferences(
        const TArray<FAssetEntry>& Entries, const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The name of the one asset in Entries, or their count, such as "3 assets" */
    [[nodiscard]] static FString Describe(const TArray<FAssetEntry>& Entries);

private: // Functions
    /** Adds to OutFields the field of each string under Node, at Field, that holds IdText */
    static void FindInNode(
        const class FTomlNode& Node, const FString& Field, FStringView IdText, bool bObjectFile, TArray<FString>& OutFields);
};
