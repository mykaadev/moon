#pragma once

#include "CoreMinimal.h"
#include "Math/FLinearColor.h"
#include "Math/FVector.h"
#include "Rendering/Data/FImage.h"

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
};

// A 3D model as the CPU reads it from a file, before the GPU has it
struct FMeshData final
{
    /** The corners */
    TArray<FMeshVertex> Vertices;

    /** Three per triangle, each naming a corner */
    TArray<uint32> Indices;

    /** The runs of triangles, one per material */
    TArray<FMeshSection> Sections;

    /** The materials */
    TArray<FMeshMaterial> Materials;

    /** The images the materials use, display-encoded */
    TArray<FImage> Images;

    /** The box around every corner */
    FVector BoundsMin;
    FVector BoundsMax;
};
