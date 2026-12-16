#pragma once

#include "Assets/FAssetId.h"
#include "Assets/FAssetsAssetTypes.h"
#include "CoreMinimal.h"
#include "Reflection/PropertyMarkers.h"

// How a surface looks, as a .material file holds it in its [Material] table. A material may be based on another: its file
// then holds only the values that it changes, and follows the other one in everything else
//
//     [Material]
//     BasedOn = "<the id of another material>"
//     Color = "#C8553DFF"
struct MSTRUCT(DisplayName("Material")) FMaterial final
{
    /** The material that gives every value this one does not change; empty for none */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Material),
        Tooltip("The material that gives every value this one does not change"))
    FAssetId BasedOn{};

    /** The color of the surface, or of its reflections for a metal; its alpha is not used */
    MPROPERTY(EditAnywhere, Category("Surface"), Tooltip("The color of the surface. Only red, green and blue count"))
    FColor Color = FColor::White();

    /** 0 for most surfaces, 1 for bare metal */
    MPROPERTY(EditAnywhere, Category("Surface"), ClampMin(0.0f), ClampMax(1.0f), Tooltip("0 for most surfaces, 1 for bare metal"))
    float Metallic = 0.0f;

    /** 0 for a mirror, 1 for chalk */
    MPROPERTY(EditAnywhere, Category("Surface"), ClampMin(0.0f), ClampMax(1.0f), Tooltip("0 for a mirror, 1 for chalk"))
    float Roughness = 0.8f;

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

    /** True when both look the same and are based on the same material */
    [[nodiscard]] bool operator==(const FMaterial& Other) const = default;
};
