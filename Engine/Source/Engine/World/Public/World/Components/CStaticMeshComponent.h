#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"

// A 3D model drawn at the entity's world transform
struct CStaticMeshComponent final
{
    /** The mesh, an asset id */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Mesh))
    FAssetId Mesh;

    /** Empty draws the mesh's body; else the name of a part, such as PART_Dish */
    MPROPERTY(EditAnywhere, Advanced, MeshPartOf("Mesh"), Tooltip("Empty draws the mesh's body; the name of a part (a PART_ node) draws only that piece, moved by this entity"))
    FString Part;

    /** The material of its whole surface, in place of the mesh's own ones; empty for those */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Material),
        Tooltip("The material of its whole surface. Empty draws the materials that the mesh comes with"))
    FAssetId Material;

    /** Multiplies the base color of its materials; its alpha is not used */
    MPROPERTY(EditAnywhere, Tooltip("Multiplies the base color of its materials. Only red, green and blue count"))
    FColor Tint = FColor::White();

    /** Multiplies the light its glowing materials emit, so a lamp can outshine sunlit paint */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f), Tooltip("Multiplies the nits its glowing materials give off: above 1 for a lamp that must outshine sunlit paint. The lights inside the mesh keep their own brightness; 0 turns them off"))
    float EmissiveScale = 1.0f;

    /** Which cell of its materials' numbered images it shows, counted across then down from 0 */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0), Tooltip("Picks the cell of a numbered image, such as a crate's label: counted across, then down, from 0"))
    int32 Cell = 0;

    /** False to hide the mesh without removing it */
    MPROPERTY(EditAnywhere)
    bool bVisible = true;

    /** True to cast shadows from the sun */
    MPROPERTY(EditAnywhere)
    bool bCastShadows = true;

    /** True to keep a cube's round edges as wide as at scale 1 */
    MPROPERTY(EditAnywhere, Advanced, Tooltip("For a cube with round edges, such as RoundBox: scaling it keeps the width of its edges"))
    bool bKeepRoundEdges = false;
};
