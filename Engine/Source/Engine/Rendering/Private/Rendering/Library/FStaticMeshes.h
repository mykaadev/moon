#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"

// Fills a new mesh from mesh data: its drawn levels of detail, its runs of triangles with their materials, its lamps,
// box and parts, and its place in GPU memory
//
//     TUniquePtr<MStaticMesh> Mesh(new MStaticMesh(Store));
//     const TResult<void> Filled = FStaticMeshes::Fill(*Mesh, Data, ImageTextures, FindAssetTexture, Name);
class FStaticMeshes final
{
public: // Functions
    FStaticMeshes() = delete;

    /**
     * Fills the empty Mesh from Data, its materials reading images by index through ImageTextures and image assets
     * through FindAssetTexture. Name names it in warnings and errors
     */
    [[nodiscard]] static TResult<void> Fill(class MStaticMesh& Mesh, const struct FMeshData& Data,
        TArrayView<const uint32> ImageTextures, const FFindAssetTexture& FindAssetTexture, FStringView Name);

    /** Material as the GPU reads it, without its layers: its images read by index through ImageTextures, and its image
     *  assets through FindAssetTexture, which OutTextures keeps */
    [[nodiscard]] static struct FGpuMaterial MakeMaterial(const struct FMeshMaterial& Material,
        TArrayView<const uint32> ImageTextures, const FFindAssetTexture& FindAssetTexture,
        TArray<TSharedPtr<class MTexture>>& OutTextures);

private:
    /**
     * The levels of detail of Data that are drawn, in order, at most as many as a mesh holds and ending before the
     * first with no measured error; fills the error of each into Mesh
     */
    static TArray<int32> GetDrawnLevels(const struct FMeshData& Data, FStringView Name, class MStaticMesh& Mesh);

    /**
     * Adds to Mesh a section per drawn section of Data, on the levels Levels; returns their materials, one slot per
     * section and its layers after it
     */
    static TArray<struct FGpuMaterial> AddSections(const struct FMeshData& Data, const TArray<int32>& Levels,
        TArrayView<const uint32> ImageTextures, const FFindAssetTexture& FindAssetTexture, class MStaticMesh& Mesh);

    /**
     * Adds Material and then its layers to Materials, reading images through ImageTextures and image assets through
     * FindAssetTexture, which Mesh keeps; returns the material's slot
     */
    static uint32 AddMaterial(const struct FMeshMaterial& Material, TArrayView<const uint32> ImageTextures,
        const FFindAssetTexture& FindAssetTexture, class MStaticMesh& Mesh, TArray<struct FGpuMaterial>& Materials);

    /** The place among all textures of the image asset Id, found through FindAssetTexture and kept in OutTextures; 0 for
     *  none */
    [[nodiscard]] static uint32 GetAssetTexture(FAssetId Id, bool bSrgb, const FFindAssetTexture& FindAssetTexture,
        TArray<TSharedPtr<class MTexture>>& OutTextures);
};
