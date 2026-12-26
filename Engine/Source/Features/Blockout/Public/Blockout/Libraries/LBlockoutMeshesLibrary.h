#pragma once

#include "Assets/Meshes/Types/FMeshData.h"
#include "Assets/Types/FAssetId.h"
#include "Blockout/Types/FBlockoutSolid.h"
#include "Core/CoreMinimal.h"

// Makes the meshes that blockout meshes are drawn and collide with
class LBlockoutMeshesLibrary final
{
public: // Functions
    LBlockoutMeshesLibrary() = delete;

    /** The materials of Solid's faces, once each, those without one as an empty id */
    [[nodiscard]] static TArray<FAssetId> GetMaterials(const FBlockoutSolid& Solid);

    /** The faces of Solid of Material as a mesh with one material. A meter of a face is one whole image, wherever the
     * face is, so images run on over faces beside each other */
    [[nodiscard]] static FMeshData Build(const FBlockoutSolid& Solid, FAssetId Material);

    /** A hash of what Build makes */
    [[nodiscard]] static uint64 GetKey(const FBlockoutSolid& Solid, FAssetId Material);
};
