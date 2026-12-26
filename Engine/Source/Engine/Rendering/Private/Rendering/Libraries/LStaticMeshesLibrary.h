#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/RenderingTypes.h"

// Fills a new mesh from mesh data, including its place in GPU memory
class LStaticMeshesLibrary final
{
public: // Functions
    LStaticMeshesLibrary() = delete;

    /** Fills the empty Mesh from Data; Name names it in warnings and errors */
    [[nodiscard]] static TResult<void> Fill(class AStaticMeshAsset& Mesh, const struct FMeshData& Data,
        TArrayView<const uint32> ImageTextures, const FFindAssetTexture& FindAssetTexture, FStringView Name);

    /** Fills the empty Mesh with a copy of Rest whose corners can follow a pose. With bLevels it gets simpler far away as Rest
     * does; without, for corners that go anywhere, such as those of a cloth that lies flat at rest, it is drawn whole */
    [[nodiscard]] static TResult<void> FillPosed(
        class AStaticMeshAsset& Mesh, const TSharedPtr<const class AStaticMeshAsset>& Rest, bool bLevels);

    /** Material as the GPU reads it, without its layers */
    [[nodiscard]] static struct FGpuMaterial MakeMaterial(const struct FMeshMaterial& Material,
        TArrayView<const uint32> ImageTextures, const FFindAssetTexture& FindAssetTexture,
        TArray<TSharedPtr<class ATextureAsset>>& OutTextures);

private:
    /** Adds a section per drawn section of Data to Mesh; returns their materials */
    static TArray<struct FGpuMaterial> AddSections(const struct FMeshData& Data,
        TArrayView<const uint32> ImageTextures, const FFindAssetTexture& FindAssetTexture, class AStaticMeshAsset& Mesh);

    /** Adds Material and then its layers to Materials; returns the material's slot */
    static uint32 AddMaterial(const struct FMeshMaterial& Material, TArrayView<const uint32> ImageTextures,
        const FFindAssetTexture& FindAssetTexture, class AStaticMeshAsset& Mesh, TArray<struct FGpuMaterial>& Materials);

    /** The place among all textures of the image asset Id, kept in OutTextures; 0 for none */
    [[nodiscard]] static uint32 GetAssetTexture(FAssetId Id, bool bSrgb, const FFindAssetTexture& FindAssetTexture,
        TArray<TSharedPtr<class ATextureAsset>>& OutTextures);
};
