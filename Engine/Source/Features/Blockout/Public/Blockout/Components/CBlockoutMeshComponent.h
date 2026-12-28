#pragma once

#include "Assets/Types/FAssetsAssetTypes.h"
#include "Blockout/Types/FBlockoutSolid.h"
#include "Core/CoreMinimal.h"

// A mesh made of flat faces, drawn and shaped in the viewport with the Blockout mode, or made by code. It draws, casts
// shadows and collides like any other mesh
struct MSTRUCT(DisplayName("Blockout Mesh")) CBlockoutMeshComponent final
{
    /** Its points and faces */
    MPROPERTY()
    FBlockoutSolid Solid;

    /** The material of the faces that have none of their own */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Material), Tooltip("The material of the faces that have none of their own"))
    FAssetId Material;

    /** False to let everything pass through it */
    MPROPERTY(EditAnywhere, Tooltip("Off: everything passes through it"))
    bool bCollides = true;

    /** How much it grips what slides on it: 0 is ice */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f), EditCondition("bCollides"))
    float Friction = 0.6f;

    /** True to cast shadows */
    MPROPERTY(EditAnywhere)
    bool bCastShadows = true;

    /** True when both are the same mesh */
    [[nodiscard]] bool operator==(const CBlockoutMeshComponent& Other) const = default;
};
