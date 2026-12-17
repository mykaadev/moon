#pragma once

#include "Assets/Data/FAssetMeta.h"
#include "CoreMinimal.h"

// Reads and writes .meta files, and finds the .meta file of a source file
class FAssetMetaFile final
{
public: // Functions
    FAssetMetaFile() = delete;

    /** Reads and validates a .meta file; a bad [Import] keeps defaults and adds to OutWarnings */
    [[nodiscard]] static TResult<FAssetMeta> Load(FStringView MetaPath, TArray<FString>* OutWarnings = nullptr);

    /** What the .meta file of SourcePath holds, or the defaults when unreadable */
    [[nodiscard]] static FAssetMeta LoadOf(FStringView SourcePath);

    /** The file in Directory with the asset Id and Extension, for tools without a registry; empty when none */
    [[nodiscard]] static FString FindFile(FStringView Directory, const FAssetId& Id, TArrayView<const FStringView> Extensions);

    /** The import settings in Meta that its type has */
    [[nodiscard]] static FImportSettings FindImport(FAssetMeta& Meta);

    /** Writes a new .meta file for SourcePath, with a new id */
    static TResult<FAssetMeta> Create(FStringView SourcePath, FStringView Type);

    /** Writes Meta to MetaPath, and replaces the file when it exists */
    static TResult<void> Save(const FAssetMeta& Meta, FStringView MetaPath);

    /** The path of the .meta file of SourcePath */
    [[nodiscard]] static FString GetMetaPath(FStringView SourcePath);

    /** True when Path is a .meta file */
    [[nodiscard]] static bool IsMetaPath(FStringView Path);

private: // Functions
    /** Adds Message to OutWarnings, when the caller asked for warnings */
    static void AddWarning(TArray<FString>* OutWarnings, FString Message);
};
