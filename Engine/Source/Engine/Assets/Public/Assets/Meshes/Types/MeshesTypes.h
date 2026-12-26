#pragma once

#include "Assets/Materials/Types/MaterialsTypes.h"
#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FLinearColor.h"

// A corner of a mesh's triangles
struct FMeshVertex final
{
    /** Where it is, in centimeters */
    FVector Position;

    /** The direction the surface faces */
    FVector Normal;

    /** The point of the texture, from 0 to 1 across and down */
    FVector2 TextureCoordinate;
};

// The direction a corner's texture runs across the surface, for normal maps
struct FMeshTangent final
{
    /** The direction in which the texture's U grows, along the surface */
    FVector Direction;

    /** 1 or -1: whether the image's top follows the cross of the normal and Direction */
    float Sign = 1.0f;
};

// An image a mesh's materials use: which of its file's images, and how its colors are stored
struct FMeshImage final
{
    /** The image's place among those of the file */
    int32 FileImage = 0;

    /** True when it holds display-encoded color, false for linear values */
    bool bSrgb = false;

    /** For a cut-out's base color, the alpha below which pixels are cut; 0 for other images */
    float Cutoff = 0.0f;

    /** True when both name the same image decoded the same way */
    [[nodiscard]] bool operator==(const FMeshImage& Other) const = default;
};

// One blended surface layer, such as rock or sand, repeated Tiling times across the mesh
struct MSTRUCT(DisplayName("Material Layer")) FMaterialLayer final
{
    /** What people call it, such as Sand */
    MPROPERTY(EditAnywhere, Tooltip("What the Terrain panel calls it, such as Sand"))
    FString Name;

    /** The color image, display-encoded; empty for white */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
    FAssetId BaseColor;

    /** The normal map, its tilt in red and green; empty for a flat surface */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
    FAssetId Normal;

    /** The image with occlusion in red, roughness in green and metalness in blue */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture), DisplayName("ORM"),
        Tooltip("Ambient occlusion in red, roughness in green, metalness in blue. Empty: fully rough, not metal"))
    FAssetId Orm;

    /** A color that multiplies the color image */
    MPROPERTY(EditAnywhere, Tooltip("Multiplies the color image, or is the color where there is none"))
    FColor Color = FColor::White();

    /** 0 for a mirror, 1 for chalk; the ORM image multiplies it */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f))
    float Roughness = 1.0f;

    /** How many times the images repeat across the mesh's texture coordinates */
    MPROPERTY(EditAnywhere, ClampMin(0.001f), Tooltip("How many times the images repeat across the whole surface"))
    float Tiling = 1.0f;

    /** True when steep ground shows the images from the side, where from above they would stretch */
    MPROPERTY(EditAnywhere, Tooltip("Steep ground shows the images from the side, so they do not stretch down a cliff"))
    bool bWrapSteep = true;

    /** True when both name the same images the same way */
    [[nodiscard]] bool operator==(const FMaterialLayer& Other) const = default;
};

// How a surface reflects and gives off light
struct FMeshMaterial final
{
    /** The color of diffuse light for non-metals, of reflections for metals; linear. Alpha is the opacity of glass */
    FLinearColor BaseColor = FLinearColor(1.0f, 1.0f, 1.0f, 1.0f);

    /** 0 for non-metals, 1 for metals */
    float Metallic = 0.0f;

    /** 0 for a mirror, 1 for chalk */
    float Roughness = 0.5f;

    /** The light the surface gives off itself, in nits */
    FLinearColor Emissive = FLinearColor(0.0f, 0.0f, 0.0f, 0.0f);

    /** The image among the mesh's that the base color multiplies, its alpha the coverage, or -1 */
    int32 BaseColorImage = -1;

    /** The image whose green multiplies the roughness and whose blue multiplies the metalness, or -1 */
    int32 MetalRoughImage = -1;

    /** The normal map among the mesh's images, or -1; when there is one, the mesh has tangents */
    int32 NormalImage = -1;

    /** How strongly the normal map tilts the surface: 1 as painted, 0 flat */
    float NormalScale = 1.0f;

    /** The image whose red is how much ambient light reaches each point, or -1 */
    int32 OcclusionImage = -1;

    /** How much of the occlusion image applies: 0 none, 1 all */
    float OcclusionStrength = 1.0f;

    /** The image that the emissive light multiplies, or -1 */
    int32 EmissiveImage = -1;

    /** Points whose coverage is below this are cut out; 0 for a surface drawn whole */
    float AlphaCutoff = 0.0f;

    /** What the surface is made of; glass hides what lies behind it by the alpha of the base color */
    EMaterialKind Kind = EMaterialKind::Solid;

    /** What it looks like as water */
    FWaterLook Water;

    /** How the wind moves it */
    FWindSway Wind;

    /** True when cloth stays with its entity where this material is */
    bool bClothHeld = false;

    /** Which sides are drawn */
    EMaterialSides Sides = EMaterialSides::Both;

    /** How many cells across the images are split into */
    int32 CellColumns = 1;

    /** How many cells down the images are split into */
    int32 CellRows = 1;

    /** Up to MaxLayers surfaces blended by LayerWeights; the values above multiply their result */
    TArray<FMaterialLayer> Layers;

    /** The image asset whose channels weigh layers 1 to 4; empty shows the first alone */
    FAssetId LayerWeights;

    /** The image assets whose channels weigh layers 5 to 8, 9 to 12 and 13 to 16 */
    TArray<FAssetId> MoreLayerWeights;

    /** Image assets for four layers each that lie over the weights: where their sum is below 1, the weights show */
    TArray<FAssetId> LayerPaint;

    /** The columns and rows of LayerPaint when its outer pixels lie on the edges of the texture coordinates */
    int32 PaintColumns = 1;
    int32 PaintRows = 1;

    /** How many centimeters along the mesh's X and Y the texture coordinates grow by 1; 0 wraps no steep layer */
    FVector2 LayerSpan;

    /** How much the height in the alpha of the ORM images sharpens the seams between layers, from 0 to 1 */
    float LayerHeightBlend = 0.0f;

    /** A display-encoded image that multiplies the base color instead of BaseColorImage */
    FAssetId ColorMap;

    /** A normal map that is an asset, used instead of NormalImage */
    FAssetId NormalMap;

    /** An asset with occlusion, roughness and metalness, used instead of the mesh's images */
    FAssetId OrmMap;

    /** How many times the images repeat across the texture coordinates; 1 with layers */
    float Tiling = 1.0f;

    /** The color of the grid lines, display-encoded */
    FColor LineColor = FColor::Black();

    /** How wide a square of that grid is, in centimeters; 0 for no grid. A model's materials have none */
    float Square = 0.0f;

    /** The most layers a material blends */
    static constexpr int32 MaxLayers = 16;
};

// A run of triangles with one material
struct FMeshSection final
{
    /** The first of its indices */
    uint32 FirstIndex = 0;

    /** How many indices: three per triangle */
    uint32 IndexCount = 0;

    /** Its material among the mesh's */
    int32 Material = 0;

    /** The part it belongs to among the mesh's, or -1 for the body */
    int32 Part = -1;

    /** True when its part's triangles close a solid, so no light finds a back first; found when it is cut */
    bool bClosed = false;
};

// A named place in a mesh's tree of parts, as the modeling tool made it
struct FMeshNode final
{
    /** The name it has in the file */
    FString Name;

    /** The node it hangs from among the mesh's, or -1 at the top */
    int32 Parent = -1;

    /** Where it is relative to its parent, or to the mesh at the top, in centimeters, in the rest pose */
    FTransform Transform;

    /** True for a node with no triangles and no children: a point to attach things to */
    bool bSocket = false;
};

// A piece of a mesh that moves on its own, such as a radar dish
struct FMeshPart final
{
    /** Its node among the mesh's */
    int32 Node = 0;

    /** The part it hangs from among the mesh's, or -1 for the body */
    int32 Parent = -1;

    /** The corners of the box around its full detail, in its own space */
    FVector BoundsMin;
    FVector BoundsMax;
};

// A lamp inside a mesh, such as a headlight, lit wherever the mesh is drawn
struct FMeshLight final
{
    /** Where it is in the mesh, in centimeters */
    FVector Position;

    /** The direction it shines along in the mesh, for a spot light */
    FVector Direction = FVector(1.0f, 0.0f, 0.0f);

    /** Its color, linear */
    FLinearColor Color = FLinearColor(1.0f, 1.0f, 1.0f, 1.0f);

    /** How bright it is along its axis, in candela */
    float Intensity = 100.0f;

    /** How far it reaches, in centimeters; 0 to end where it falls to 1 lux */
    float Range = 0.0f;

    /** The angle from its axis inside which it shines fully, in degrees */
    float InnerConeAngle = 0.0f;

    /** The angle from its axis where its light ends, in degrees */
    float OuterConeAngle = 180.0f;
};

// The type of shape a collision node of a mesh stands for
enum class EMeshCollisionShape : uint8
{
    Box,     // The box around the points
    Sphere,  // The ball around the points
    Capsule, // The capsule around the points
    Hull,    // The convex hull of the points
};

// A shape that the art gives for collision, never drawn
struct FMeshCollision final
{
    /** What the points stand for */
    EMeshCollisionShape Shape = EMeshCollisionShape::Hull;

    /** The node the shape belongs to among the mesh's, which places the points; -1 for the mesh itself */
    int32 Node = -1;

    /** The part it moves with among the mesh's, or -1 for the body */
    int32 Part = -1;

    /** The corners of the shape's triangles, in the node's space, in centimeters */
    TArray<FVector> Points;
};

// A box in a mesh's tree of boxes around its triangles, for finding the triangles a line meets
struct FMeshBvhNode final
{
    /** The corners of the box, in the mesh's space */
    FVector Min;

    /** With Count above 0, its first triangle in the tree; otherwise its first child */
    int32 FirstOrChild = 0;

    /** The other corner of the box */
    FVector Max;

    /** How many triangles it holds; 0 for a box that holds two boxes */
    int32 Count = 0;
};
