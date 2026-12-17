#pragma once

#include "Assets/Data/FAssetMeta.h"
#include "CoreMinimal.h"

// Reads and writes .meta files, and finds the .meta file of a source file
class FAssetMetaFile final
{
public: // Functions
    FAssetMetaFile() = delete;

    /** Reads and validates a .meta file. An [Import] that cannot be read, or holds keys it does not know, keeps the default settings and adds a message to OutWarnings */
    [[nodiscard]] static TResult<FAssetMeta> Load(FStringView MetaPath, TArray<FString>* OutWarnings = nullptr);

    /** What the .meta file of SourcePath holds, or the defaults, with no id, when it has none that can be read */
    [[nodiscard]] static FAssetMeta LoadOf(FStringView SourcePath);

    /** The import settings in Meta that its type has */
    [[nodiscard]] static FImportSettings FindImport(FAssetMeta& Meta);

    /** Writes a new .meta file for SourcePath, an asset of Type, with a new id, and gives what it holds */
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
