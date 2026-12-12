#pragma once

#include "Assets/FAssetId.h"
#include "Assets/FAssetsAssetTypes.h"
#include "CoreMinimal.h"
#include "Meshes/MeshesTypes.h"
#include "Reflection/PropertyMarkers.h"
#include "Terrain/TerrainTypes.h"

// A flat area on the ground: a circle around the entity, stretched along its forward axis into
// a strip with round ends. A Clear area keeps every scatter out, thinning it over Falloff; a
// Hole area, placed under a terrain, cuts the terrain's ground away inside it
//
//     Road.AddComponent<FAreaComponent>({.Radius = 400.0f, .Length = 6000.0f, .Falloff = 300.0f});
//     CaveMouth.SetParent(Terrain);
//     CaveMouth.AddComponent<FAreaComponent>({.Radius = 800.0f, .Use = EAreaUse::Hole});
struct MSTRUCT(DisplayName("Area")) FAreaComponent final
{
    /** The radius of the circle, or half the strip's width, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Radius = 1000.0f;

    /** How far the strip goes along the entity's forward axis, in centimeters; 0 for a circle */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Length = 0.0f;

    /** How far past the edge a scatter thins back to its full density, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), EditCondition("Use == Clear"),
        Tooltip("How far past the edge scatters thin back to their full density"))
    float Falloff = 0.0f;

    /** What the area does */
    MPROPERTY(EditAnywhere, Tooltip("Clear keeps scatters out; Hole cuts the ground of the terrain it hangs from"))
    EAreaUse Use = EAreaUse::Clear;
};

// Ground made from a 16-bit grayscale height image, Size across and centered on the entity: the
// image's top row is the back edge (-X), its left column the right edge (+Y), and black and white
// stand for the heights HeightRange.X and HeightRange.Y. It draws as square chunks of ChunkQuads
// cells, each with simpler levels of detail for the distance, and collides as a height field.
// Hole areas among its children cut its ground away
//
//     Ground.AddComponent<FTerrainComponent>({.Heights = HeightImage, .Size = {50000.0f, 50000.0f}, .HeightRange = {-2000.0f, 1200.0f}});
struct MSTRUCT(DisplayName("Terrain")) FTerrainComponent final
{
    /** The heights, a 16-bit grayscale image */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture),
        Tooltip("16-bit grayscale PNG. Its top row is the back edge (-X), its left column the right edge (+Y). Best "
                "2^n + 1 pixels a side, such as 513"))
    FAssetId Heights{};

    /** How far it reaches along X and Y, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"))
    FVector2 Size{10000.0f, 10000.0f};

    /** The heights of black (X) and white (Y), in centimeters from the entity */
    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("The heights of black (X) and white (Y), from the entity"))
    FVector2 HeightRange{0.0f, 1000.0f};

    /** How many cells each chunk has along a side, a power of two; its simplest level of detail has 4 */
    MPROPERTY(EditAnywhere, ClampMin(4), ClampMax(256),
        Tooltip("Cells along a chunk's side, a power of two. Larger chunks mean fewer draws, smaller ones a finer "
                "choice of detail"))
    int32 ChunkQuads = 64;

    /** Up to four surfaces, such as sand and rock, blended by LayerWeights; none draws plain white */
    MPROPERTY(EditAnywhere, Category("Material"),
        Tooltip("Up to four surfaces blended by Layer Weights. Tiling counts repeats across the whole terrain"))
    TArray<FMaterialLayer> Layers{};

    /** The image whose red, green, blue and alpha weigh the layers in order, stretched over the whole terrain; empty weighs them equally */
    MPROPERTY(EditAnywhere, Category("Material"), AssetType(FAssetsAssetTypes::Texture),
        Tooltip("Red, green, blue and alpha weigh layers 1 to 4, stretched over the whole terrain"))
    FAssetId LayerWeights{};

    /** A color image stretched over the whole terrain that tints it; empty for none */
    MPROPERTY(EditAnywhere, Category("Material"), AssetType(FAssetsAssetTypes::Texture),
        Tooltip("Tints the whole terrain, stretched over it, for color that changes over large distances"))
    FAssetId ColorMap{};

    /** How much the ground holds what slides on it */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Category("Collision"))
    float Friction = 0.8f;
};

// A rule that changes a scatter's density with what it measures: inside Range the density is
// multiplied by a factor going from Factor.X at Range.X to Factor.Y at Range.Y; outside it, by 0
//
//     Rocks.Rules.Add({.Type = EScatterRule::Slope, .Range = {0.0f, 38.0f}, .Factor = {1.0f, 3.0f}});
//     Rocks.Rules.Add({.Type = EScatterRule::Noise, .Range = {0.0f, 1.0f}, .Factor = {0.4f, 1.0f}, .NoiseSize = 3000.0f});
struct MSTRUCT(DisplayName("Scatter Rule")) FScatterRule final
{
    /** What the rule measures */
    MPROPERTY(
        EditAnywhere, Tooltip("Slope: the ground's steepness in degrees. Noise: a smooth random value from 0 to 1"))
    EScatterRule Type = EScatterRule::Slope;

    /** The values that keep meshes; outside them the rule leaves none */
    MPROPERTY(EditAnywhere, Tooltip("The values that keep meshes; outside them the rule leaves none"))
    FVector2 Range{0.0f, 40.0f};

    /** The density's factor at the start (X) and the end (Y) of Range */
    MPROPERTY(EditAnywhere, ClampMin(0.0f),
        Tooltip("The density's factor at the start (X) and end (Y) of Range: above 1 gathers meshes there"))
    FVector2 Factor{1.0f, 1.0f};

    /** How far apart the noise's clumps are, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(100.0f), Units("cm"), EditCondition("Type == Noise"))
    float NoiseSize = 2000.0f;

    /** True when every setting is the same */
    [[nodiscard]] bool operator==(const FScatterRule& Other) const = default;
};

// One type of mesh a scatter places: how often it comes up, how large it is, how deep it sits
// in the ground and whether it blocks
struct MSTRUCT(DisplayName("Scatter Mesh")) FScatterMesh final
{
    /** The mesh; empty leaves this type out */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Mesh))
    FAssetId Mesh{};

    /** Its share of the meshes placed, against the other types' weights */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("Its share of the meshes placed, against the other types' weights"))
    float Weight = 1.0f;

    /** The smallest scale it is placed at */
    MPROPERTY(EditAnywhere, ClampMin(0.01f))
    float MinScale = 1.0f;

    /** The largest scale it is placed at */
    MPROPERTY(EditAnywhere, ClampMin(0.01f))
    float MaxScale = 1.0f;

    /** How deep it sits in the ground at scale 1, in centimeters, so it looks embedded rather than set down */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("Into the ground at scale 1; grows with the scale"))
    float Sink = 0.0f;

    /** True to give each one a convex hull collider, so bodies stop at it */
    MPROPERTY(EditAnywhere, Tooltip("A convex hull collider of the mesh, so bodies stop at it"))
    bool bCollides = false;

    /** How much bodies grip the placed meshes that collide: 0 slides freely */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), EditCondition("bCollides"))
    float Friction = 0.9f;

    /** True when every setting is the same */
    [[nodiscard]] bool operator==(const FScatterMesh& Other) const = default;
};

// Places meshes, such as rocks, over the terrain under the entity, Size across around it, the
// same for the same seed: Density meshes per square meter, times the factor of each rule and of
// every Clear area nearby. The meshes are generated children, never saved
//
//     Rocks.AddComponent<FScatterComponent>({.Size = {49000.0f, 49000.0f}, .Density = 0.08f, .Meshes = {{.Mesh = Rock}}});
struct MSTRUCT(DisplayName("Scatter")) FScatterComponent final
{
    /** The size of the rectangle around the entity that gets meshes, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    FVector2 Size{10000.0f, 10000.0f};

    /** How far in from the area's edge the meshes thin out to none, as a fraction of its half size; above 0 rounds the area */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f),
        Tooltip("The outer part of the area where meshes thin out to none, as a fraction of its half size; above 0 "
                "makes the area round"))
    float Falloff = 0.0f;

    /** How many meshes it places per square meter, before its rules and areas */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(100.0f),
        Tooltip("Meshes per square meter before the rules and areas; the setting scatter.Density multiplies every "
                "scatter's"))
    float Density = 0.05f;

    /** The seed: the same seed places the same meshes in the same places */
    MPROPERTY(EditAnywhere)
    int32 Seed = 1;

    /** What thins the meshes out or gathers them, each a factor of the density */
    MPROPERTY(EditAnywhere, Category("Rules"))
    TArray<FScatterRule> Rules{};

    /** How the sizes spread between each type's smallest and largest: 1 evenly, above 1 more small ones */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), Category("Placement"),
        Tooltip("1 spreads sizes evenly; above 1 makes small ones more common, as in nature"))
    float SizeBias = 1.0f;

    /** How far each mesh leans with the ground: 0 stands upright, 1 follows the slope */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f), Category("Placement"))
    float GroundAlignment = 0.7f;

    /** The most each mesh leans further, at random, in degrees */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(90.0f), Units("\xC2\xB0"), Category("Placement"))
    float MaxTilt = 8.0f;

    /** How much each axis of a mesh's scale varies on its own, as a fraction, so few meshes give many shapes */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(0.9f), Category("Placement"))
    float ShapeVariation = 0.15f;

    /** The types of mesh it places */
    MPROPERTY(EditAnywhere, Category("Meshes"))
    TArray<FScatterMesh> Meshes{};

    /** True when every setting is the same */
    [[nodiscard]] bool operator==(const FScatterComponent& Other) const = default;
};
