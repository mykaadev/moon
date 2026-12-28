#pragma once

#include "Assets/Materials/Types/FMaterialValue.h"
#include "Assets/Materials/Types/MaterialsTypes.h"
#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"

// How a surface looks, as a .material file holds it
struct MSTRUCT(DisplayName("Material")) FMaterial final
{
    /** The material that gives every value this one does not change; empty for none */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Material),
        Tooltip("The material that gives every value this one does not change"))
    FAssetId BasedOn;

    /** The color of the surface, or of its reflections for a metal; its alpha is not used */
    MPROPERTY(EditAnywhere, Category("Surface"), Tooltip("The color of the surface. Only red, green and blue count"))
    FColor Color = FColor::White();

    /** 0 for most surfaces, 1 for bare metal */
    MPROPERTY(EditAnywhere, Category("Surface"), ClampMin(0.0f), ClampMax(1.0f), Tooltip("0 for most surfaces, 1 for bare metal"))
    float Metallic = 0.0f;

    /** 0 for a mirror, 1 for chalk */
    MPROPERTY(EditAnywhere, Category("Surface"), ClampMin(0.0f), ClampMax(1.0f), Tooltip("0 for a mirror, 1 for chalk"))
    float Roughness = 0.8f;

    /** What the surface is made of */
    MPROPERTY(EditAnywhere, Category("Surface"),
        Tooltip("Solid hides what lies behind. Glass shows it, tinted by the color. Water has waves, and the ground "
                "below fades into its color with depth"))
    EMaterialKind Kind = EMaterialKind::Solid;

    /** How much of what lies behind glass it hides, from 0 for clear to 1 for frosted paint */
    MPROPERTY(EditAnywhere, Category("Surface"), EditCondition("Kind == Glass"), ClampMin(0.0f), ClampMax(1.0f),
        Tooltip("How much it hides of what lies behind it"))
    float Opacity = 0.1f;

    /** Which sides of its triangles show */
    MPROPERTY(EditAnywhere, Category("Surface"),
        Tooltip("Mesh shows the sides that the mesh's own material does. Front is for what is closed. Both is for cloth and paper. "
                "Alike shows both and lights the back like the front, for leaves and grass"))
    EMaterialSides Sides = EMaterialSides::Mesh;

    /** True when the surface has holes where the alpha of the Color Map is below half */
    MPROPERTY(EditAnywhere, Category("Surface"), EditCondition("Kind == Solid"), DisplayName("Cut Out"),
        Tooltip("Holes where the alpha of the Color Map is below half, for leaves and fences"))
    bool bCutOut = false;

    /** What it looks like as water */
    MPROPERTY(EditAnywhere, Category("Water"), EditCondition("Kind == Water"))
    FWaterLook Water;

    /** The image that the color multiplies; empty for the color alone */
    MPROPERTY(EditAnywhere, Category("Images"), AssetType(FAssetsAssetTypes::Texture), Tooltip("The image that the color multiplies"))
    FAssetId ColorMap;

    /** The normal map, its tilt in red and green; empty for a smooth surface */
    MPROPERTY(EditAnywhere, Category("Images"), AssetType(FAssetsAssetTypes::Texture), Tooltip("The bumps of the surface"))
    FAssetId NormalMap;

    /** How strong the bumps of the normal map are: 1 as painted, 0 flat */
    MPROPERTY(EditAnywhere, Category("Images"), ClampMin(0.0f), ClampMax(4.0f), Tooltip("1 as painted, 0 flat"))
    float NormalStrength = 1.0f;

    /** The image with occlusion in red, roughness in green and metalness in blue */
    MPROPERTY(EditAnywhere, Category("Images"), AssetType(FAssetsAssetTypes::Texture), DisplayName("ORM Map"),
        Tooltip("Occlusion in red, roughness in green, metalness in blue. They multiply Roughness and Metallic"))
    FAssetId OrmMap;

    /** How many times the images repeat across the mesh's texture coordinates */
    MPROPERTY(EditAnywhere, Category("Images"), ClampMin(0.001f), Tooltip("How many times the images repeat across the surface"))
    float Tiling = 1.0f;

    /** The color of the light it gives off */
    MPROPERTY(EditAnywhere, Category("Light"), Tooltip("The color of the light it gives off"))
    FColor Emissive = FColor::White();

    /** How much light it gives off, in nits: 0 for none, 200 for a screen, 5000 for a lamp */
    MPROPERTY(EditAnywhere, Category("Light"), ClampMin(0.0f), Units("nits"),
        Tooltip("How much light it gives off: 0 for none, 200 for a screen, 5000 for a lamp"))
    float EmissiveStrength = 0.0f;

    /** The color of the grid's lines; its alpha is how much they cover the color of the surface */
    MPROPERTY(EditAnywhere, Category("Grid"),
        Tooltip("The color of the lines of the grid. Alpha is how much they cover the color of the surface"))
    FColor LineColor = FColor(0, 0, 0, 128);

    /** How wide a square of the grid is, in centimeters; 0 for no grid */
    MPROPERTY(EditAnywhere, Category("Grid"), ClampMin(0.0f), Units("cm"),
        Tooltip("How wide a square of the grid is. 0 for no grid. Near the eye each square shows ten smaller ones"))
    float Square = 0.0f;

    /** The graph that says how the surface looks, in place of the color, the images, the light and the grid; empty for none */
    MPROPERTY(EditAnywhere, Category("Graph"), EditCondition("Kind == Solid|Glass"), AssetType("MaterialGraph"),
        Tooltip("A material graph that says how the surface looks, in place of the values above. Many materials can share one"))
    FAssetId Graph;

    /** What it changes of the named values of the graph */
    MPROPERTY(EditAnywhere, Category("Graph"), EditCondition("Kind == Solid|Glass"),
        Tooltip("What this material changes of the values that have a name in the graph"))
    TArray<FMaterialValue> Values;

    /** True when both look the same and are based on the same material */
    [[nodiscard]] bool operator==(const FMaterial& Other) const = default;
};
