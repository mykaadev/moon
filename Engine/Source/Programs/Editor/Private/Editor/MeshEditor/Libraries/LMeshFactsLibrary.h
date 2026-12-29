#pragma once

#include "Assets/Meshes/Types/FMeshData.h"
#include "Core/CoreMinimal.h"
#include "Editor/MeshEditor/Types/FAssetSizeHintView.h"

// What there is to say about a mesh
class LMeshFactsLibrary final
{
public: // Functions
    LMeshFactsLibrary() = delete;

    /** Adds the Geometry, Materials, Collision and Warnings of Mesh to Sections */
    static void AddFacts(TArray<struct FAssetFactSectionView>& Sections, const FMeshData& Mesh);

    /** What looks wrong with a mesh that measures Size, in centimeters, and how to fix it */
    [[nodiscard]] static TOptional<FAssetSizeHintView> FindSizeHint(const FVector& Size);

private: // Functions
    /** The materials by slot: their images, and metal and roughness in the tooltip */
    [[nodiscard]] static FAssetFactSectionView MakeMaterials(const FMeshData& Mesh);
};
