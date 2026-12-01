#pragma once

#include "AssetId.h"
#include "AssetType.h"
#include "CoreMinimal.h"

// One asset that the registry knows
struct FAssetEntry final
{
    /** The identity of the asset */
    FAssetId Id;

    /** The kind of asset */
    EAssetType Type = EAssetType::Data;

    /** The source file, such as Content/Sprites/Ship.png */
    FString SourcePath;
};

// Finds the assets of a content folder: every .meta file names one asset. The registry is
// an index that can be rebuilt at any time; the .meta files are the source of identity
//
//     TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(ContentDirectory);
//     if (const FAssetEntry* Entry = Registry.GetValue()->Find(Id)) { ... Entry->SourcePath ... }
//
// Owner of:   the index from asset id to source file
// Writes:     Rescan
// Reads:      Find, Num, GetEntries, GetContentDirectory
// Events:     none
// Uses:       Core
// Saved:      nothing; the .meta files are the saved data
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
