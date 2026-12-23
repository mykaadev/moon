#pragma once

#include "Assets/FAssetId.h"
#include "Blockout/Data/FBlockoutSolid.h"
#include "CoreMinimal.h"
#include "Meshes/Data/FMeshData.h"

// Makes the meshes that blockout meshes are drawn and collide with
class FBlockoutMeshes final
{
public: // Functions
    FBlockoutMeshes() = delete;

    /** The materials of Solid's faces, once each, those without one as an empty id */
    [[nodiscard]] static TArray<FAssetId> GetMaterials(const FBlockoutSolid& Solid);

    /** The faces of Solid of Material as a mesh with one material. A meter of a face is one whole image, wherever the
     * face is, so images run on over faces beside each other */
    [[nodiscard]] static FMeshData Build(const FBlockoutSolid& Solid, FAssetId Material);

    /** A hash of what Build makes */
    [[nodiscard]] static uint64 GetKey(const FBlockoutSolid& Solid, FAssetId Material);
};
