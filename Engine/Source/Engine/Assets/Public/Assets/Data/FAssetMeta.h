#pragma once

#include "Assets/AssetsTypes.h"
#include "CoreMinimal.h"
#include "Images/Data/FSpriteSheet.h"
#include "Images/Data/FTextureImportSettings.h"
#include "Meshes/Data/FMeshImportSettings.h"

// The companion file that gives a source file its asset identity
struct FAssetMeta final
{
public: // Variables
    /** The extension of meta files, without the dot */
    static constexpr FStringView FileExtension = "meta";

    /** The identity of the asset */
    FAssetId Id;

    /** The type of asset as written, such as "Texture" */
    FString Type;

    /** How a mesh is imported; the defaults for every other type */
    FMeshImportSettings MeshImport;

    /** How a texture is imported; the defaults for every other type */
    FTextureImportSettings TextureImport;

    /** The pieces that sprites show of a texture; the defaults for every other type */
    FSpriteSheet Sprites;

    /** True when Other is imported the same way */
    [[nodiscard]] bool HasSameImport(const FAssetMeta& Other) const
    {
        return MeshImport == Other.MeshImport && TextureImport == Other.TextureImport;
    }
};

// The import settings that an asset's type has, such as a mesh's scale
struct FImportSettings final
{
    /** What describes them; null for a type without any */
    const struct FStructInfo* Struct = nullptr;

    /** The settings, part of the meta they were asked from */
    void* Values = nullptr;
};
