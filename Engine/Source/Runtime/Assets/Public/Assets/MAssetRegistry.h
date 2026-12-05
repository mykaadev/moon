#pragma once

#include "Assets/AssetsTypes.h"
#include "CoreMinimal.h"

// Finds the assets of a content folder: every .meta file names one asset. The registry is
// an index that can be rebuilt at any time; the .meta files are the source of identity
//
//     TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(ContentDirectory);
//     if (const FAssetEntry* Entry = Registry.GetValue()->Find(Id)) { ... Entry->SourcePath ... }
class MAssetRegistry final
{
public: // Functions
    /**
     * Scans ContentDirectory and its subdirectories. Fails with a list of every problem when
     * two .meta files share an id, a .meta file is invalid, or its source file is missing.
     * A missing ContentDirectory gives an empty registry
     */
    [[nodiscard]] static TResult<TUniquePtr<MAssetRegistry>> Create(FStringView ContentDirectory);

    MAssetRegistry(const MAssetRegistry&) = delete;
    MAssetRegistry& operator=(const MAssetRegistry&) = delete;

    /** Scans the content directory again, for example after files were added */
    TResult<void> Rescan();

    /** The asset with Id, or null when there is none */
    [[nodiscard]] const FAssetEntry* Find(FAssetId Id) const { return Entries.Find(Id); }

    /** The source file of the asset Id, after checking that the asset exists and is of the type Expected */
    [[nodiscard]] TResult<FString> FindSourcePath(FAssetId Id, EAssetType Expected) const;

    /** Number of assets */
    [[nodiscard]] int32 Num() const { return Entries.Num(); }

    /** Every asset, sorted by source path, for tools that list them */
    [[nodiscard]] TArray<FAssetEntry> GetEntries() const;

    /** The scanned directory */
    [[nodiscard]] const FString& GetContentDirectory() const { return ContentDirectory; }

private:
    /** Constructor */
    explicit MAssetRegistry(FStringView InContentDirectory);

private: // Variables
    /** The scanned directory */
    FString ContentDirectory;

    /** The assets, by id */
    TMap<FAssetId, FAssetEntry> Entries;
};
