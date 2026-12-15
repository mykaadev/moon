#pragma once

#include "Assets/AssetsTypes.h"
#include "Assets/MAssetTypes.h"
#include "CoreMinimal.h"
#include "FileSystem/FileSystemTypes.h"

// Finds the assets of a content folder: every .meta file names one asset. The registry is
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
     * ContentDirectory gives an empty registry. InAssetTypes must outlive the registry
     */
    [[nodiscard]] static TResult<TUniquePtr<MAssetRegistry>> Create(FStringView ContentDirectory, const MAssetTypes& InAssetTypes);

    /** Stops watching */
    ~MAssetRegistry();

    MAssetRegistry(const MAssetRegistry&) = delete;
    MAssetRegistry& operator=(const MAssetRegistry&) = delete;

    /** Scans the content directory again, for example after files were added */
    TResult<void> Rescan();

    /** Starts watching the content directory for files that other programs change, outside Shipping builds; logs why
     *  when it cannot */
    void WatchFiles();

    /** Finds the files that changed since the last call, and scans again when files were added, moved or removed or a
     *  .meta file changed. The application calls it once per frame */
    void PollChanges();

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

    /** The scanned directory */
    [[nodiscard]] const FString& GetContentDirectory() const { return ContentDirectory; }

    /** The path of Entry in the content directory, such as "Sprites/Ship.png" */
    [[nodiscard]] FString GetContentPath(const FAssetEntry& Entry) const;

    /**
     * The path people see for Entry: in Content and without the extension, such as "Content/Meshes/Crate". A scene or
     * prefab named after its folder is shown as the folder, such as "Content/Scenes/Arena"
     */
    [[nodiscard]] FString GetDisplayPath(const FAssetEntry& Entry) const;

    /** The one line that names Entry in tooltips: its name, type and path, such as "Crate · Mesh · Content/Meshes/Crate" */
    [[nodiscard]] FString Describe(const FAssetEntry& Entry) const;

    /** The name people see for Entry: its file's name without the extension, such as "Ship" */
    [[nodiscard]] static FString GetDisplayName(const FAssetEntry& Entry);

    /**
     * The asset that Text names, of one of the types Wanted when any are given. Text is an id, a path in the content
     * directory with or without its extension, the folder of a scene or a prefab, or a name unique among the assets
     * of those types, compared without spaces. An ambiguous name fails with the paths of every match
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
    MAssetRegistry(FStringView InContentDirectory, const MAssetTypes& InAssetTypes);

    /** True when Wanted names the asset at Path: without a slash, by its name with or without the extension and
     *  spaces; with one, by its path with or without the extension, or, for a folder asset, by its folder */
    [[nodiscard]] static bool IsNamedBy(FStringView Path, bool bFolderAsset, FStringView Wanted);

    /** The name of Type, a type no module registered, kept alive by the registry; warns the first time it is seen */
    [[nodiscard]] FName GetUnknownType(const FString& Type);

private: // Variables
    /** The types the registry knows */
    const MAssetTypes& AssetTypes;

    /** The scanned directory */
    FString ContentDirectory;

    /** The assets, by id */
    TMap<FAssetId, FAssetEntry> Entries;

    /** The types no module registered that scans found, which their entries' names point into; never shrinks */
    TArray<TUniquePtr<FString>> UnknownTypes;

    /** Watches the content directory once WatchFiles started it; null otherwise */
    TUniquePtr<class MFileWatcher> Watcher;

    /** The files that changed, as the last PollChanges found them */
    TArray<FFileChange> ChangedFiles;

    /** The assets whose source files changed, as the last PollChanges found them */
    TArray<FAssetId> ChangedAssets;
};
