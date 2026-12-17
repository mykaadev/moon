#pragma once

#include "Assets/AssetsTypes.h"
#include "Assets/MAssetTypes.h"
#include "CoreMinimal.h"
#include "FileSystem/FileSystemTypes.h"
#include "Modules/MModule.h"

// Finds the assets of the project's content folder, and of the Content folders of the modules it
// links, which it only reads: every .meta file names one asset. The registry is
// an index that can be rebuilt at any time; the .meta files are the source of identity. Once
// watching, it also finds the content files that other programs change, so each cache of
// loaded assets drops the ones whose files changed
//
//     TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(ContentDirectory, AssetTypes);
//     if (const FAssetEntry* Entry = Registry.GetValue()->Find(Id)) { ... Entry->SourcePath ... }
//     for (const FAssetId Changed : Registry.GetValue()->GetChangedAssets()) { Cache.Remove(Changed); }
class MAssetRegistry final
{
public: // Functions
    /**
     * Scans ContentDirectory and its subdirectories. Fails with a list of every problem when
     * two .meta files share an id, a .meta file is invalid, or its source file is missing.
     * An asset of a type that InAssetTypes does not hold is kept under its raw type name, with one warning per type. A missing
     * ContentDirectory has no assets. The folders of ModuleContent are scanned after it. InAssetTypes must outlive the registry
     */
    [[nodiscard]] static TResult<TUniquePtr<MAssetRegistry>> Create(
        FStringView ContentDirectory, const MAssetTypes& InAssetTypes, TArray<FModuleContent> ModuleContent = {});

    /** Stops watching */
    ~MAssetRegistry();

    MAssetRegistry(const MAssetRegistry&) = delete;
    MAssetRegistry& operator=(const MAssetRegistry&) = delete;

    /** Scans the content folders again, for example after files were added */
    TResult<void> Rescan();

    /** How often the content folders were scanned: a view of them made at the same count is still right */
    [[nodiscard]] uint64 GetScanCount() const { return ScanCount; }

    /** Starts watching the project's content folder for files that other programs change, outside Shipping builds;
     *  logs why when it cannot. The modules' folders are not watched */
    void WatchFiles();

    /** Finds the files that changed since the last call, and scans again when files were added, moved or removed or a
     *  .meta file changed. The application calls it once per frame */
    void PollChanges();

    /** Has the next PollChanges find what changed until now, for a tool that just wrote a content file itself */
    void PollSoon();

    /** The content files that changed outside the program, as the last PollChanges found them */
    [[nodiscard]] const TArray<FFileChange>& GetChangedFiles() const { return ChangedFiles; }

    /** The ids whose source changed, appeared, disappeared, moved or changed type in the last PollChanges; caches can
     *  drop them so they load fresh */
    [[nodiscard]] const TArray<FAssetId>& GetChangedAssets() const { return ChangedAssets; }

    /** The text of the asset Id's file, read now, after checking that it is of the type Expected, such as a .widget
     *  file */
    [[nodiscard]] TResult<FString> LoadText(FAssetId Id, FName Expected) const;

    /** The asset with Id, or null when there is none */
    [[nodiscard]] const FAssetEntry* FindAsset(FAssetId Id) const { return Entries.Find(Id); }

    /** The source file of the asset Id, after checking that the asset exists and is of the type Expected */
    [[nodiscard]] TResult<FString> FindSourcePath(FAssetId Id, FName Expected) const;

    /** Number of assets */
    [[nodiscard]] int32 Num() const { return Entries.Num(); }

    /** Every asset, sorted by source path, for tools that list them */
    [[nodiscard]] TArray<FAssetEntry> GetEntries() const;

    /** Every asset of the type Type, sorted by source path */
    [[nodiscard]] TArray<FAssetEntry> GetEntries(FName Type) const;

    /** The project's content folder, where new assets go */
    [[nodiscard]] const FString& GetContentDirectory() const { return ContentDirectory; }

    /** The modules whose Content folders were scanned */
    [[nodiscard]] const TArray<FModuleContent>& GetModuleContent() const { return ModuleContent; }

    /** Fails for an asset of a module, which a project uses but never changes; the message says how to get a copy that
     *  can change */
    [[nodiscard]] static TResult<void> CheckCanChange(const FAssetEntry& Entry);

    /** What the path people see for Entry starts with: "Content", or the name of its module */
    [[nodiscard]] static FString GetRootName(const FAssetEntry& Entry);

    /** The path of Entry in the content folder that holds it, the project's or its module's, such as "Sprites/Ship.png" */
    [[nodiscard]] FString GetContentPath(const FAssetEntry& Entry) const;

    /**
     * The path people see for Entry: from its root and without the extension, such as "Content/Meshes/Crate" or
     * "Blockout/Shapes/Box". A scene or prefab named after its folder is shown as the folder, such as
     * "Content/Scenes/Arena"
     */
    [[nodiscard]] FString GetDisplayPath(const FAssetEntry& Entry) const;

    /** The one line that names Entry in tooltips: its name, type and path, such as "Crate · Mesh · Content/Meshes/Crate" */
    [[nodiscard]] FString Describe(const FAssetEntry& Entry) const;

    /** The name people see for Entry: its file's name without the extension, such as "Ship" */
    [[nodiscard]] static FString GetDisplayName(const FAssetEntry& Entry);

    /**
     * The asset that Text names, of one of the types Wanted when any are given. Text is an id, a path in the project's
     * content folder with or without its extension, the path people see, the folder of a scene or a prefab, or a name
     * unique among the assets of those types, compared without spaces. A name that the project has is its own asset,
     * also when a module has it too. An ambiguous name fails with the paths of every match
     */
    [[nodiscard]] TResult<FAssetEntry> Resolve(FStringView Text, TArrayView<const FName> Wanted = {}) const;

    /** The asset that Text names, of the type Type */
    [[nodiscard]] TResult<FAssetEntry> Resolve(FStringView Text, FName Type) const
    {
        return Resolve(Text, TArrayView<const FName>(&Type, 1));
    }

    /** The word for Type in messages, such as "texture" or "input actions" */
    [[nodiscard]] FString GetNoun(FName Type) const;

    /** The name people see for Type, such as "Input" for input actions */
    [[nodiscard]] FString GetLabel(FName Type) const;

    /** Whether assets of the type Type are folders of objects with their file inside, shown and found as the folder,
     *  such as a scene */
    [[nodiscard]] bool IsFolderAsset(FName Type) const;

    /** The types the registry knows */
    [[nodiscard]] const MAssetTypes& GetAssetTypes() const { return AssetTypes; }

private:
    /** Constructor */
    MAssetRegistry(FStringView InContentDirectory, const MAssetTypes& InAssetTypes, TArray<FModuleContent> InModuleContent);

    /** Adds the assets of Directory, the Content folder of Module or the project's when Module is empty, and what is wrong
     *  with them to Problems */
    TResult<void> ScanFolder(FStringView Directory, FStringView Module, TArray<FString>& Problems);

    /** True when Wanted names the asset at Path: without a slash, by its name with or without the extension and
     *  spaces; with one, by its path with or without the extension, or, for a folder asset, by its folder */
    [[nodiscard]] static bool IsNamedBy(FStringView Path, bool bFolderAsset, FStringView Wanted);

    /** The name of Type, a type no module registered, kept alive by the registry; warns the first time it is seen */
    [[nodiscard]] FName GetUnknownType(const FString& Type);

private: // Variables
    /** The types the registry knows */
    const MAssetTypes& AssetTypes;

    /** The project's content folder */
    FString ContentDirectory;

    /** The Content folders of the modules */
    TArray<FModuleContent> ModuleContent;

    /** The assets, by id */
    TMap<FAssetId, FAssetEntry> Entries;

    /** How often the content folders were scanned */
    uint64 ScanCount = 0;

    /** The types no module registered that scans found, which their entries' names point into; never shrinks */
    TArray<TUniquePtr<FString>> UnknownTypes;

    /** Watches the project's content folder once WatchFiles started it; null otherwise */
    TUniquePtr<class MFileWatcher> Watcher;

    /** The files that changed, as the last PollChanges found them */
    TArray<FFileChange> ChangedFiles;

    /** The assets whose source files changed, as the last PollChanges found them */
    TArray<FAssetId> ChangedAssets;
};
