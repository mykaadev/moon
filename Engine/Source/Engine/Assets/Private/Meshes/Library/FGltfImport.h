#pragma once

#include "CoreMinimal.h"
#include "Math/FMatrix44.h"
#include "Meshes/Data/FMeshData.h"

// The triangles of one glTF primitive, before they are put in order
struct FGltfRun final
{
    /** Its level of detail */
    int32 Lod = 0;

    /** Its material among the mesh's */
    int32 Material = 0;

    /** Its part among the mesh's, or -1 for the body */
    int32 Part = -1;

    /** Its first corner among the mesh's */
    int32 FirstVertex = 0;

    /** How many corners it adds, in a row from FirstVertex */
    int32 VertexCount = 0;

    /** Three per triangle, each naming a corner among the mesh's */
    TArray<uint32> Indices{};
};

// The lists of one glTF primitive's corners, each null when the file gives none
struct FGltfAttributes final
{
    /** Places */
    const struct cgltf_accessor* Positions = nullptr;

    /** Normals */
    const struct cgltf_accessor* Normals = nullptr;

    /** First texture coordinates */
    const struct cgltf_accessor* Coordinates = nullptr;

    /** Tangents with their sign in W */
    const struct cgltf_accessor* Tangents = nullptr;
};

// A glTF model being read: the file, the mesh it becomes, and what is gathered on the way
struct FGltfImport final
{
    /** The parsed file, until it is freed */
    const struct cgltf_data* Data = nullptr;

    /** The mesh it becomes */
    FMeshData Mesh{};

    /** The triangles of each primitive, in the order of the nodes */
    TArray<FGltfRun> Runs{};

    /** For each part, its node's world matrix inverted, in the file's axes and meters */
    TArray<FMatrix44> PartInverses{};

    /** For each corner, 1 when the file gives its tangent */
    TArray<uint8> FileTangents{};

    /** True when a material has a normal map, so every corner needs a tangent */
    bool bTangents = false;

    /** The levels of detail beside the full mesh that nodes hold, one bit each: bit 1 for _LOD1 up to bit 7 */
    uint8 LodMask = 0;
};
