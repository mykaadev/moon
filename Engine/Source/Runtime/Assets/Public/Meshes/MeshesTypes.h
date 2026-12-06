#pragma once

#include "CoreMinimal.h"
#include "Math/FLinearColor.h"

// A corner of a mesh's triangles
struct FMeshVertex final
{
    /** Where it is, in centimeters */
    FVector Position{};

    /** The direction the surface faces */
    FVector Normal{};

    /** The point of the texture, from 0 to 1 across and down */
    FVector2 TextureCoordinate{};
};

// The direction a corner's texture runs across the surface, for normal maps
struct FMeshTangent final
{
    /** The direction in which the texture's U grows, along the surface */
    FVector Direction{};

    /** 1 or -1: the direction toward the top of the image, where V shrinks, is Sign times the cross product of the normal and Direction */
    float Sign = 1.0f;
};

// How a surface reflects and gives off light
struct FMeshMaterial final
{
    /** The color of diffuse light for non-metals, of reflections for metals; linear */
    FLinearColor BaseColor{1.0f, 1.0f, 1.0f, 1.0f};

    /** 0 for non-metals, 1 for metals */
    float Metallic = 0.0f;

    /** 0 for a mirror, 1 for chalk */
    float Roughness = 0.5f;

    /** The light the surface gives off itself, in nits */
    FLinearColor Emissive{0.0f, 0.0f, 0.0f, 0.0f};

    /** The image among the mesh's that the base color multiplies, or -1 */
    int32 BaseColorImage = -1;

    /** True when the material has a normal map, so the mesh needs tangents */
    bool bNormalImage = false;
};

// A run of triangles with one material, at one level of detail
struct FMeshSection final
{
    /** The first of its indices */
    uint32 FirstIndex = 0;

    /** How many indices: three per triangle */
    uint32 IndexCount = 0;

    /** Its material among the mesh's */
    int32 Material = 0;

    /** Its level of detail: 0 for the full mesh, higher for simpler ones seen from farther away */
    int32 Lod = 0;

    /** The part it belongs to among the mesh's, or -1 for the body */
    int32 Part = -1;
};

// A named place in a mesh's tree of parts, as the modeling tool made it
struct FMeshNode final
{
    /** The name it has in the file */
    FString Name{};

    /** The node it hangs from among the mesh's, or -1 at the top */
    int32 Parent = -1;

    /** Where it is relative to its parent, or to the mesh at the top, in centimeters, in the rest pose */
    FTransform Transform{};

    /** True for a node with no triangles and no children: a point to attach things to */
    bool bSocket = false;
};

// The kind of shape a collision node of a mesh stands for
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

    /** The corners of the shape's triangles, in the node's space, in centimeters */
    TArray<FVector> Points{};
};

// A box in a mesh's tree of boxes around its triangles, for finding the triangles a line meets
struct FMeshBvhNode final
{
    /** The corners of the box, in the mesh's space */
    FVector Min{};

    /** With Count above 0, the first of its triangles among the tree's; otherwise its first child, followed by the second */
    int32 FirstOrChild = 0;

    /** The other corner of the box */
    FVector Max{};

    /** How many triangles it holds; 0 for a box that holds two boxes */
    int32 Count = 0;
};
