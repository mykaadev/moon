#pragma once

#include "Assets/AssetsTypes.h"
#include "CoreMinimal.h"
#include "Meshes/Data/FMeshImportSettings.h"

// The companion file that gives a source file (an image, a font, a data file) its asset
// identity. It sits next to the source file, with ".meta" added to the name:
//
//     Ship.png
//     Ship.png.meta     [Asset]
//                       Id = "8cf913e2-72b4-4c3a-9218-093f128ead01"
//                       Type = "Texture"
//
// A mesh may add its import settings under [Import].
// Move or rename both files together and the asset keeps its id. FAssetMetaFile reads and
// writes it
struct FAssetMeta final
{
public: // Variables
    /** The extension of meta files, without the dot */
    static constexpr FStringView FileExtension = "meta";

    /** The identity of the asset */
    FAssetId Id;

    /** The kind of asset as written, such as "Texture"; kept as text so an unknown kind saves back unchanged */
    FString Kind;

    /** How a mesh is imported; the defaults for every other kind */
    FMeshImportSettings Import{};
};
