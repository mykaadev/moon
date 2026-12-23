#pragma once

#include "Assets/FAssetId.h"
#include "Assets/FAssetsAssetTypes.h"
#include "CoreMinimal.h"
#include "Meshes/MeshesTypes.h"
#include "Terrain/FTerrainAssetTypes.h"

// A flat area under a terrain that cuts away ground inside it
struct MSTRUCT(DisplayName("Area")) FAreaComponent final
{
    /** The radius of the circle, or half the strip's width, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Radius = 1000.0f;

    /** How far the strip goes along the entity's forward axis, in centimeters; 0 for a circle */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Length = 0.0f;
};

// Ground to stand on, centered on the entity: a height image or flat, with what brushes changed on top
struct MSTRUCT(DisplayName("Terrain")) FTerrainComponent final
{
    /** The heights, a 16-bit grayscale image; empty for flat ground */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture),
        Tooltip("16-bit grayscale PNG. Its top row is the back edge (-X), its left column the right edge (+Y). Best "
                "2^n + 1 pixels a side, such as 513. Empty: flat ground"))
    FAssetId Heights;

    /** What brushes changed, on top of the heights; empty for nothing */
    MPROPERTY(EditAnywhere, AssetType(FTerrainAssetTypes::Sculpt),
        Tooltip("What the brushes of the Terrain panel changed. The first stroke makes it"))
    FAssetId Sculpt;

    /** The samples along each side of ground without a height image; a sculpt keeps the number it began with */
    MPROPERTY(EditAnywhere, ClampMin(5), ClampMax(4097),
        Tooltip("How many points the ground has along each side when there is no height image. A sculpt keeps the "
                "number it began with"))
    int32 Resolution = 257;

    /** How far it reaches along X and Y, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"))
    FVector2 Size = FVector2(10000.0f, 10000.0f);

    /** The heights of black (X) and white (Y), in centimeters from the entity */
    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("The heights of black (X) and white (Y), from the entity"))
    FVector2 HeightRange = FVector2(0.0f, 1000.0f);

    /** How many cells each chunk has along a side, a power of two */
    MPROPERTY(EditAnywhere, ClampMin(4), ClampMax(256),
        Tooltip("Cells along a chunk's side, a power of two. Larger chunks mean fewer draws, with smaller ones "
                "a brush stroke builds less anew"))
    int32 ChunkQuads = 64;

    /** How far apart the points of caves, tunnels and arches are at most, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(10.0f), Units("cm"),
        Tooltip("How far apart the points of caves, tunnels and arches are at most. Smaller shows finer walls and takes "
                "longer to build. The ground elsewhere keeps its own points"))
    float CaveDetail = 50.0f;

    /** The most pixels a chunk may stray in a large picture before its finer triangles are in memory; 0 keeps all */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("px"),
        Tooltip("Chunks far from the camera leave out of memory the triangles that change a picture 2160 pixels high by "
                "less than this. 1 looks the same as all of them. For large terrains. 0 keeps every triangle. "
                "Collision always has the full shape"))
    float DetailError = 0.0f;

    /** The material under the layers; empty for plain white */
    MPROPERTY(EditAnywhere, Category("Material"), AssetType(FAssetsAssetTypes::Material),
        Tooltip("The material under the layers, such as Blockout for a grid on the ground. The layers multiply its color"))
    FAssetId Material;

    /** Up to 16 surfaces, such as sand and rock, that brushes paint and images weigh; none draws plain white */
    MPROPERTY(EditAnywhere, Category("Material"),
        Tooltip("Up to 16 surfaces. The first covers the ground until the brush Paint of the Terrain panel or Layer "
                "Weights shows others. Tiling counts repeats across the whole terrain"))
    TArray<FMaterialLayer> Layers;

    /** How much the height in the alpha of the layers' ORM images sharpens the seams between them, from 0 to 1 */
    MPROPERTY(EditAnywhere, Category("Material"), ClampMin(0.0f), ClampMax(1.0f),
        Tooltip("Lets what stands out in one layer, such as stones, cover the next one along their seam. The height is "
                "the alpha of the ORM images"))
    float HeightBlend = 0.0f;

    /** The image whose red, green, blue and alpha weigh layers 1 to 4 over the terrain */
    MPROPERTY(EditAnywhere, Category("Material"), AssetType(FAssetsAssetTypes::Texture),
        Tooltip("Red, green, blue and alpha weigh layers 1 to 4, stretched over the whole terrain. What brushes paint "
                "covers it. Empty: layer 1 alone"))
    FAssetId LayerWeights;

    /** The images that weigh layers 5 to 8, 9 to 12, and 13 to 16 in the same way */
    MPROPERTY(EditAnywhere, Category("Material"), AssetType(FAssetsAssetTypes::Texture),
        Tooltip("More images like Layer Weights: the first weighs layers 5 to 8, then 9 to 12, and 13 to 16"))
    TArray<FAssetId> MoreLayerWeights;

    /** A color image stretched over the whole terrain that tints it; empty for none */
    MPROPERTY(EditAnywhere, Category("Material"), AssetType(FAssetsAssetTypes::Texture),
        Tooltip("Tints the whole terrain, stretched over it, for color that changes over large distances"))
    FAssetId ColorMap;

    /** How much the ground holds what slides on it */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Category("Collision"))
    float Friction = 0.8f;
};
