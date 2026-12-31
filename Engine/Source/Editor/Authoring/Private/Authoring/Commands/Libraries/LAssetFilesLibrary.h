#pragma once

#include "Assets/Types/FAssetMeta.h"
#include "Authoring/Commands/Libraries/LAssetCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LIdSearchLibrary.h"
#include "Core/CoreMinimal.h"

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

// The steps of the asset commands
class LAssetFilesLibrary final
{
public: // Functions
    LAssetFilesLibrary() = delete;

    /** The texts of Entry that may name other assets, as an open document has them */
    [[nodiscard]] static FAssetTexts ReadTexts(const FAssetEntry& Entry, const FAuthoringCommandContext& Context);

    /** Gives Visit every place that may name assets. With Wanted, only the places that may name one of them, and not those assets themselves */
    static void VisitSources(const FAuthoringCommandContext& Context, TArrayView<const FAssetId> Wanted,
        const TFunction<void(const FAssetTexts& Texts, const FString& Where, FAssetId Holder)>& Visit);

    /** The open document of Entry, or null */
    [[nodiscard]] static const class MSceneDocument* FindDocument(const FAssetEntry& Entry, const FAuthoringCommandContext& Context);

    /** The objects of Document as they would be saved now */
    [[nodiscard]] static FAssetTexts ReadDocument(const class MSceneDocument& Document);

    /** Adds the text of the file at Path to OutTexts, or why it cannot be read */
    static void ReadInto(FAssetTexts& OutTexts, FStringView Path);

    /** The ids of the assets that Text, one of Texts, points at; fails when it cannot be understood */
    [[nodiscard]] static TResult<TArray<FFoundId>> FindIds(
        const FAssetTexts& Texts, FStringView Text, const FAuthoringCommandContext& Context);

    /** Every open scene and prefab; none for a tool without one */
    [[nodiscard]] static TArray<const class MSceneDocument*> GetDocuments(const FAuthoringCommandContext& Context);
    /** asset.reimport: imports the asset again from its Source, as asset.import --asset does */
    [[nodiscard]] static TResult<FCommandResult> Reimport(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.import */
    [[nodiscard]] static TResult<FCommandResult> Import(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The files that asset.import names, with what each becomes */
    [[nodiscard]] static TResult<TArray<FAssetImport>> PlanImport(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The assets of Context by the path of their file in small letters, for looking up many files */
    [[nodiscard]] static TMap<FString, FAssetEntry> GetByPath(const FAuthoringCommandContext& Context);

    /** Makes File an asset in Folder, at a path of Paths, or in its replaced one's place */
    [[nodiscard]] static TResult<FAssetId> ImportOne(const FAssetImport& File, FStringView Folder,
        const FAuthoringCommandContext& Context, class MFreePaths& Paths, TArray<FAssetMove>& OutMoves);

    /** Fails for a file that cannot be one asset file, such as a .gltf with its data in other files */
    [[nodiscard]] static TResult<void> CheckImportable(FStringView Source);

    /** Gives each new file the import settings in Text and defaults otherwise */
    [[nodiscard]] static TResult<void> SetImport(TArray<FAssetImport>& Files, FStringView Text);

    /** The import settings of Replaced, or those that a new file of the type Type in Folder takes */
    [[nodiscard]] static TResult<FAssetMeta> GetImportMeta(const TOptional<FAssetEntry>& Replaced, FName Type,
        FStringView Folder, const FAuthoringCommandContext& Context);

    /** The import settings that every asset of the type Type in Folder has */
    [[nodiscard]] static FAssetMeta FindAlike(FStringView Folder, FName Type, const FAuthoringCommandContext& Context);

    /** The type named Name, when a new asset of it can be made */
    [[nodiscard]] static TResult<const FAssetTypeDesc*> FindNewType(FStringView Name, const FAuthoringCommandContext& Context);

    /** asset.create */
    [[nodiscard]] static TResult<FCommandResult> Create(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.rename */
    [[nodiscard]] static TResult<FCommandResult> Rename(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.duplicate */
    [[nodiscard]] static TResult<FCommandResult> Duplicate(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** Copies Entry into Folder as a new asset at a path of Paths, and adds what it did to OutMoves. Gives the new id */
    [[nodiscard]] static TResult<FAssetId> DuplicateOne(const FAssetEntry& Entry, FStringView Folder,
        const FAuthoringCommandContext& Context, class MFreePaths& Paths, TArray<FAssetMove>& OutMoves);

    /** The folder named by Entry's id that holds its entity files; empty for a type without them */
    [[nodiscard]] static FString GetOwnFolder(const FAssetEntry& Entry, const FAuthoringCommandContext& Context);

    /** Copies Entry's files into Folder under a free name of Paths and adds the moves to OutMoves */
    [[nodiscard]] static TResult<void> CopyFiles(const FAssetEntry& Entry, FStringView Folder,
        const FAuthoringCommandContext& Context, class MFreePaths& Paths, TArray<FAssetMove>& OutMoves);

    /** Gives each row of the copied table file Table a new id, so that it is an asset of its own */
    static TResult<void> RenewRows(const FString& Table);

    /** What a row with the data Text is: its asset type, and for a data asset the name of its struct */
    [[nodiscard]] static FString FindKind(FName Type, FStringView Text);

    /** What the rows of the table file Table are, by the first one; empty for a table without rows */
    [[nodiscard]] static FString FindTableKind(FStringView Table);

    /** An error when Folder is a table that cannot hold an asset of Type with the data Text.
     * InOutKind is what the table holds, for several assets in turn; empty before the first */
    [[nodiscard]] static TResult<void> CheckFits(FStringView Folder, const struct FAssetTypeDesc* Type, FStringView Text, FString& InOutKind);

    /** table.make */
    [[nodiscard]] static TResult<FCommandResult> MakeTable(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** table.split */
    [[nodiscard]] static TResult<FCommandResult> SplitTable(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.move */
    [[nodiscard]] static TResult<FCommandResult> Move(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.delete */
    [[nodiscard]] static TResult<FCommandResult> Delete(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.cook */
    [[nodiscard]] static TResult<FCommandResult> Cook(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The assets that asset.cook cooks: models, and what other modules cook */
    [[nodiscard]] static TResult<TArray<FAssetEntry>> GetAssetsToCook(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** Cooks Entries, which are no models, a few at once. Gives what went wrong */
    [[nodiscard]] static TArray<FString> CookOthers(const TArray<FAssetEntry>& Entries, const MAssetRegistry& Assets, FStringView Directory, class MJobSystem& Jobs);

    /** The folder in Content that --folder names, as a full path */
    [[nodiscard]] static TResult<FString> GetFolder(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The asset that --asset names; with bChanges, refused for a module's asset */
    [[nodiscard]] static TResult<FAssetEntry> GetAsset(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context, bool bChanges);

    /** The assets that --asset names, separated by commas */
    [[nodiscard]] static TResult<TArray<FAssetEntry>> GetAssets(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context, bool bChanges);

    /** Fails when anything else points at Entries, unless --force; gives what breaks, else empty */
    [[nodiscard]] static TResult<FString> CheckReferences(
        const TArray<FAssetEntry>& Entries, const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The name of the one asset in Entries, or their count, such as "3 assets" */
    [[nodiscard]] static FString Describe(const TArray<FAssetEntry>& Entries);

private: // Functions
    /** The first of Places for a message, each as its Where with its What behind it */
    template <typename PlaceType>
    [[nodiscard]] static FString List(
        const TArray<PlaceType>& Places, FString PlaceType::*Where, FString PlaceType::*What);
};
