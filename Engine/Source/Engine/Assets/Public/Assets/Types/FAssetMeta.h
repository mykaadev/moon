#pragma once

#include "Assets/Images/Types/FSpriteSheet.h"
#include "Assets/Images/Types/FTextureImportSettings.h"
#include "Assets/Meshes/Types/FMeshImportSettings.h"
#include "Assets/Types/AssetsTypes.h"
#include "Core/CoreMinimal.h"

// The head of an asset file: who the asset is, where it came from and how it is imported
struct FAssetMeta final
{
public: // Variables

    /** The identity of the asset */
    FAssetId Id;

    /** The type of asset as written, such as "Texture" */
    FString Type;

    /** The file it was imported from, read again by Reimport; empty for an asset made here */
    FString Source;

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
