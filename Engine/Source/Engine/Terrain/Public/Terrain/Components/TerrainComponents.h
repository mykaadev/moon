#pragma once

#include "Assets/FAssetId.h"
#include "Assets/FAssetsAssetTypes.h"
#include "CoreMinimal.h"
#include "Meshes/MeshesTypes.h"
#include "Reflection/PropertyMarkers.h"

// A flat area under a terrain that cuts the terrain's ground away inside it, such as a cave
// mouth: a circle around the entity, stretched along its forward axis into a strip with round ends
//
//     CaveMouth.SetParent(Terrain);
//     CaveMouth.AddComponent<FAreaComponent>().Radius = 800.0f;
struct MSTRUCT(DisplayName("Area")) FAreaComponent final
{
    /** The radius of the circle, or half the strip's width, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Radius = 1000.0f;

    /** How far the strip goes along the entity's forward axis, in centimeters; 0 for a circle */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Length = 0.0f;
};

// Ground made from a 16-bit grayscale height image, Size across and centered on the entity: the
// image's top row is the back edge (-X), its left column the right edge (+Y), and black and white
// stand for the heights HeightRange.X and HeightRange.Y. It draws as square chunks of ChunkQuads
// cells, each with simpler levels of detail for the distance, and collides as a height field.
// Areas among its children cut its ground away
//
//     FTerrainComponent Hills;
//     Hills.Heights = HeightImage;
//     Hills.Size = FVector2(50000.0f, 50000.0f);
//     Hills.HeightRange = FVector2(-2000.0f, 1200.0f);
//     Ground.AddComponent(Hills);
struct MSTRUCT(DisplayName("Terrain")) FTerrainComponent final
{
    /** The heights, a 16-bit grayscale image */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture),
        Tooltip("16-bit grayscale PNG. Its top row is the back edge (-X), its left column the right edge (+Y). Best "
                "2^n + 1 pixels a side, such as 513"))
    FAssetId Heights;

    /** How far it reaches along X and Y, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"))
    FVector2 Size = FVector2(10000.0f, 10000.0f);

    /** The heights of black (X) and white (Y), in centimeters from the entity */
    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("The heights of black (X) and white (Y), from the entity"))
    FVector2 HeightRange = FVector2(0.0f, 1000.0f);

    /** How many cells each chunk has along a side, a power of two; its simplest level of detail has 4 */
    MPROPERTY(EditAnywhere, ClampMin(4), ClampMax(256),
        Tooltip("Cells along a chunk's side, a power of two. Larger chunks mean fewer draws, smaller ones a finer "
                "choice of detail"))
    int32 ChunkQuads = 64;

    /** The material under the layers, whose colors multiply its own, such as one with a grid; empty for plain white */
    MPROPERTY(EditAnywhere, Category("Material"), AssetType(FAssetsAssetTypes::Material),
        Tooltip("The material under the layers, such as Blockout for a grid on the ground. The layers multiply its color"))
    FAssetId Material;

    /** Up to four surfaces, such as sand and rock, blended by LayerWeights; none draws plain white */
    MPROPERTY(EditAnywhere, Category("Material"),
        Tooltip("Up to four surfaces blended by Layer Weights. Tiling counts repeats across the whole terrain"))
    TArray<FMaterialLayer> Layers;

    /** The image whose red, green, blue and alpha weigh the layers in order, stretched over the whole terrain; empty weighs them equally */
    MPROPERTY(EditAnywhere, Category("Material"), AssetType(FAssetsAssetTypes::Texture),
        Tooltip("Red, green, blue and alpha weigh layers 1 to 4, stretched over the whole terrain"))
    FAssetId LayerWeights;

    /** A color image stretched over the whole terrain that tints it; empty for none */
    MPROPERTY(EditAnywhere, Category("Material"), AssetType(FAssetsAssetTypes::Texture),
        Tooltip("Tints the whole terrain, stretched over it, for color that changes over large distances"))
    FAssetId ColorMap;

    /** How much the ground holds what slides on it */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Category("Collision"))
    float Friction = 0.8f;
};
