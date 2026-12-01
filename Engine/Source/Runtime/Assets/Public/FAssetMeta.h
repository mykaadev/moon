#pragma once

#include "FAssetId.h"
#include "EAssetType.h"
#include "CoreMinimal.h"

// The companion file that gives a source file (an image, a font, a data file) its asset
// identity. It sits next to the source file, with ".meta" added to the name:
//
//     Ship.png
//     Ship.png.meta     [Asset]
//                       Id = "8cf913e2-72b4-4c3a-9218-093f128ead01"
//                       Type = "Texture"
//
// Move or rename both files together and the asset keeps its id
struct FAssetMeta final
{
public: // Functions
    /** Reads and validates a .meta file */
    [[nodiscard]] static TResult<FAssetMeta> Load(FStringView MetaPath);

    /** Writes the .meta file, and replaces it when it exists */
    TResult<void> Save(FStringView MetaPath) const;

    /** The path of the .meta file of SourcePath */
    [[nodiscard]] static FString GetMetaPath(FStringView SourcePath);

    /** True when Path is a .meta file */
    [[nodiscard]] static bool IsMetaPath(FStringView Path);

public: // Variables
    /** The extension of meta files, without the dot */
    static constexpr FStringView FileExtension = "meta";

    /** The identity of the asset */
    FAssetId Id;

    /** The kind of asset */
    EAssetType Type = EAssetType::Data;
};
