#pragma once

#include "CoreMinimal.h"
#include "Rendering/Data/FMeshData.h"

// Reads glTF 2.0 models (.gltf with its files, or .glb) into one mesh: every mesh of the default
// scene, placed as its nodes place it, in the engine's axes (X forward, Y right, Z up) and in
// centimeters. Materials keep their base color, metalness, roughness, emission and base color
// image; images must be PNG
class FGltfFile final
{
public: // Functions
    FGltfFile() = delete;

    /** Reads the model at FilePath */
    [[nodiscard]] static TResult<FMeshData> Load(FStringView FilePath);

private:
    /** Adds the triangles of Node and its children to Mesh */
    static TResult<void> AddNode(const struct cgltf_data& Data, const struct cgltf_node& Node, FMeshData& Mesh);

    /** Adds one primitive of a mesh, moved by the node's World matrix, to Mesh */
    static TResult<void> AddPrimitive(const struct cgltf_data& Data, const struct cgltf_primitive& Primitive, const float (&World)[16], FMeshData& Mesh);

    /** Reads the materials and their images */
    static void AddMaterials(const struct cgltf_data& Data, FStringView FilePath, FMeshData& Mesh);

    /** A point or direction from glTF's axes, in meters, to the engine's, in centimeters */
    [[nodiscard]] static FVector ToEngine(float X, float Y, float Z, float Scale);
};
