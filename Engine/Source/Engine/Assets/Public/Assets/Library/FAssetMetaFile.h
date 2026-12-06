#pragma once

#include "Assets/Data/FAssetMeta.h"
#include "CoreMinimal.h"

// Reads and writes .meta files, and finds the .meta file of a source file
class FAssetMetaFile final
{
public: // Functions
    FAssetMetaFile() = delete;

    /** Reads and validates a .meta file */
    [[nodiscard]] static TResult<FAssetMeta> Load(FStringView MetaPath);

    /** Writes Meta to MetaPath, and replaces the file when it exists */
    static TResult<void> Save(const FAssetMeta& Meta, FStringView MetaPath);

    /** The path of the .meta file of SourcePath */
    [[nodiscard]] static FString GetMetaPath(FStringView SourcePath);

    /** True when Path is a .meta file */
    [[nodiscard]] static bool IsMetaPath(FStringView Path);
};
