#pragma once

#include "Assets/AssetsTypes.h"
#include "CoreMinimal.h"
#include "Images/Data/FTextureImportSettings.h"
#include "Meshes/Data/FMeshImportSettings.h"

// The companion file that gives a source file (an image, a font, a data file) its asset
// identity. It sits next to the source file, with ".meta" added to the name:
//
//     Ship.png
//     Ship.png.meta     [Asset]
//                       Id = "8cf913e2-72b4-4c3a-9218-093f128ead01"
//                       Type = "Texture"
//
// A mesh or a texture may add its import settings under [Import].
// Move or rename both files together and the asset keeps its id. FAssetMetaFile reads and
// writes it
struct FAssetMeta final
{
public: // Variables
    /** The extension of meta files, without the dot */
    static constexpr FStringView FileExtension = "meta";

    /** The identity of the asset */
    FAssetId Id;

    /** The type of asset as written, such as "Texture"; kept as text so an unknown type saves back unchanged */
    FString Type;

    /** How a mesh is imported; the defaults for every other type */
    FMeshImportSettings MeshImport;

    /** How a texture is imported; the defaults for every other type */
    FTextureImportSettings TextureImport;

    /** True when Other is imported the same way */
    [[nodiscard]] bool HasSameImport(const FAssetMeta& Other) const
    {
        return MeshImport == Other.MeshImport && TextureImport == Other.TextureImport;
    }
};

// The import settings that an asset's type has, such as a mesh's scale, for code that takes any type's
struct FImportSettings final
{
    /** What describes them; null for a type without any */
    const struct FStructInfo* Struct = nullptr;

    /** The settings, part of the meta they were asked from */
    void* Values = nullptr;
};
