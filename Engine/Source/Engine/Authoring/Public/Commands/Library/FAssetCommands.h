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

    /** The places in Text, a TOML file such as an object file, where IdText appears */
    [[nodiscard]] static TArray<FTextReference> FindInText(FStringView Text, FStringView IdText);

    /** Why Name cannot name a file, a prefab or another asset, called Noun in the error, such as "a prefab", if it
     *  cannot: empty, with spaces around it, a dot or two dots alone, or with slashes or colons */
    [[nodiscard]] static TResult<void> CheckName(FStringView Name, FStringView Noun);

    /** Folder, a folder in Content such as Sprites/Ships, normalized; an error for a path that leaves Content */
    [[nodiscard]] static TResult<FString> CheckFolder(FStringView Folder);

private: // Functions
    /** The texts that may name other assets: a scene's objects (the open scene's entities as they are now), or a data
     *  or input file; none for other assets */
    [[nodiscard]] static TArray<FString> ReadTexts(const FAssetEntry& Entry, const FAssetCommandContext& Context);

    /** True when Entry is the open scene */
    [[nodiscard]] static bool IsOpenScene(const FAssetEntry& Entry, const FAssetCommandContext& Context);

    /** asset.import */
    [[nodiscard]] static TResult<FCommandResult> Import(
        const MCommandArguments& Arguments, const FAssetCommandContext& Context);

    /** asset.rename */
    [[nodiscard]] static TResult<FCommandResult> Rename(
        const MCommandArguments& Arguments, const FAssetCommandContext& Context);

    /** asset.duplicate */
    [[nodiscard]] static TResult<FCommandResult> Duplicate(
        const MCommandArguments& Arguments, const FAssetCommandContext& Context);

    /** Copies Entry's files beside them under a free name; the new source path */
    [[nodiscard]] static TResult<FString> CopyBeside(const FAssetEntry& Entry);

    /** asset.move */
    [[nodiscard]] static TResult<FCommandResult> Move(
        const MCommandArguments& Arguments, const FAssetCommandContext& Context);

    /** asset.delete */
    [[nodiscard]] static TResult<FCommandResult> Delete(
        const MCommandArguments& Arguments, const FAssetCommandContext& Context);

    /** asset.cook */
    [[nodiscard]] static TResult<FCommandResult> Cook(
        const MCommandArguments& Arguments, const FAssetCommandContext& Context);

    /** The source files of the models that asset.cook cooks: the one --asset names, or every .glb model */
    [[nodiscard]] static TResult<TArray<FString>> GetModelsToCook(
        const MCommandArguments& Arguments, const FAssetCommandContext& Context);

    /** The folder in Content that --folder names, as a full path; an error for a path that leaves Content */
    [[nodiscard]] static TResult<FString> GetFolder(
        const MCommandArguments& Arguments, const FAssetCommandContext& Context);

    /** The asset that --asset names, refused for the open scene when bNotOpenScene */
    [[nodiscard]] static TResult<FAssetEntry> GetAsset(
        const MCommandArguments& Arguments, const FAssetCommandContext& Context, bool bNotOpenScene);

    /** Moves Entry's files so its source becomes NewSource; a scene's folder follows. Keeps the id */
    [[nodiscard]] static TResult<void> MoveFiles(const FAssetEntry& Entry, FStringView NewSource);

    /** Moves the folder of the folder asset Entry so its source becomes NewSource */
    [[nodiscard]] static TResult<void> MoveFolder(const FAssetEntry& Entry, FStringView NewSource);

    /** Copies the directory From to To, which must not exist */
    [[nodiscard]] static TResult<void> CopyDirectory(FStringView From, FStringView To);

    /** Gives the asset at Source a .meta file with a new id and Type; the id */
    [[nodiscard]] static TResult<FAssetId> SaveNewMeta(FStringView Source, EAssetType Type);

    /** A path in Directory named Base and Extension (with its dot, or empty) that no file or directory has: Base,
     *  then "Base_2", "Base_3"... */
    [[nodiscard]] static FString FindFreePath(FStringView Directory, FStringView Base, FStringView Extension);

    /** The extension of Path with its dot, or empty without one */
    [[nodiscard]] static FString GetDottedExtension(FStringView Path);

    /** Tells the tool that the assets' files changed */
    static void NotifyChanged(const FAssetCommandContext& Context);
};
