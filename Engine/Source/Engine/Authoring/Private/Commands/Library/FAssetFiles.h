#pragma once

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

    /** True when Entry is the open scene */
    [[nodiscard]] static bool IsOpenScene(const FAssetEntry& Entry, const FAuthoringCommandContext& Context);

    /** asset.import */
    [[nodiscard]] static TResult<FCommandResult> Import(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.create */
    [[nodiscard]] static TResult<FCommandResult> Create(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.rename */
    [[nodiscard]] static TResult<FCommandResult> Rename(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.duplicate */
    [[nodiscard]] static TResult<FCommandResult> Duplicate(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** Copies Entry's files under a free name: beside them, or for a module's asset to the same folder of the project.
     *  Gives the new source path */
    [[nodiscard]] static TResult<FString> CopyFiles(const FAssetEntry& Entry, const FAuthoringCommandContext& Context);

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

    /** The asset that --asset names; with bChanges, refused for a module's asset and for the open scene */
    [[nodiscard]] static TResult<FAssetEntry> GetAsset(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context, bool bChanges);

    /** Moves Entry's files so its source becomes NewSource; a scene's folder follows. Keeps the id */
    [[nodiscard]] static TResult<void> MoveFiles(
        const FAssetEntry& Entry, FStringView NewSource, const FAuthoringCommandContext& Context);

    /** Moves the folder of the folder asset Entry so its source becomes NewSource */
    [[nodiscard]] static TResult<void> MoveFolder(const FAssetEntry& Entry, FStringView NewSource);

    /** A path in Directory named Base and Extension (with its dot, or empty) that no file or directory has: Base,
     *  then "Base_2", "Base_3"... with a number Base ends in counting on */
    [[nodiscard]] static FString FindFreePath(FStringView Directory, FStringView Base, FStringView Extension);

    /** Tells the tool that the assets' files changed */
    static void NotifyChanged(const FAuthoringCommandContext& Context);

private: // Functions
    /** Adds to OutFields the field of each string under Node, at Field, that holds IdText */
    static void FindInNode(
        const class FTomlNode& Node, const FString& Field, FStringView IdText, bool bObjectFile, TArray<FString>& OutFields);
};
