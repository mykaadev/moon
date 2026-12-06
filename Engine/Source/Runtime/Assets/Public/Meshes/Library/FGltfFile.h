#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FImage.h"
#include "Meshes/Data/FMeshData.h"

// Reads glTF 2.0 models (.gltf with its files, or .glb) into one mesh: every mesh of the default
// scene, placed as its nodes place it, in the engine's axes (X forward, Y right, Z up) and in
// centimeters, with the tree of nodes kept by name. Names give nodes a role, matched without regard
// to case, and nodes under a node keep its role unless their own name gives another:
//   COL_Box_, COL_Sphere_, COL_Capsule_, COL_Hull_   a shape for collision, never drawn
//   <Name>_LOD1 to <Name>_LOD7                       a simpler level of detail
//   PART_<Name>                                      a piece that moves on its own, such as a dish
//                                                    that turns; an entity whose mesh component
//                                                    names the part draws it, the mesh alone does not
//   a node with no mesh and no children              a socket, a point to attach things to
// Materials keep the full metal-roughness set of glTF: base color, metal-roughness, normal,
// occlusion and emissive images with their scales, the coverage cutoff (see-through surfaces cut
// out at half), whether both sides draw, and a split into cells from the extras "Cells": [4, 2].
// Images are PNG or JPEG, listed by Load and decoded separately by LoadImages, once for each color
// space they are used in
//
//     TResult<FMeshData> Rover = FGltfFile::Load("Content/Rover.glb");
//     TArray<FString> ImageWarnings;
//     TResult<TArray<FImage>> RoverImages = FGltfFile::LoadImages("Content/Rover.glb", Rover->Images, ImageWarnings);
class FGltfFile final
{
public: // Functions
    FGltfFile() = delete;

    /** Reads the model at FilePath without its images, with its box and tree of boxes made, and what it left out or could not do well in its warnings */
    [[nodiscard]] static TResult<FMeshData> Load(FStringView FilePath);

    /** Decodes MeshImages, the image list Load gave for the model at FilePath, in that order and with all their sizes. Those that cannot be read stay empty, each with a sentence in OutWarnings */
    [[nodiscard]] static TResult<TArray<FImage>> LoadImages(FStringView FilePath, const TArray<FMeshImage>& MeshImages, TArray<FString>& OutWarnings);

private:
    /** The parsed file with its data files, which the caller frees with cgltf_free */
    [[nodiscard]] static TResult<struct cgltf_data*> Open(FStringView FilePath);

    /** Reads the materials */
    static void AddMaterials(struct FGltfImport& Import);

    /** Adds Node, under the node Parent among the mesh's, and its children; ParentLod, ParentPart and ParentCollision are the roles of the node above it */
    static TResult<void> AddNode(struct FGltfImport& Import, const struct cgltf_node& Node, int32 Parent, int32 ParentLod, int32 ParentPart, TOptional<EMeshCollisionShape> ParentCollision);

    /** Adds Light, held by a node at the file's World matrix, to the mesh's lamps; a directional light, or one held under a level of detail Lod above 0, is warned about and left out. Name names the node in warnings */
    static void AddLight(struct FGltfImport& Import, const struct cgltf_light& Light, const float (&World)[16], int32 Lod, FStringView Name);

    /** Adds one primitive of a mesh, moved by the node's World matrix, at the level of detail Lod, in the part Part or -1 for the body; Name names the node in warnings */
    static TResult<void> AddPrimitive(struct FGltfImport& Import, const struct cgltf_primitive& Primitive, const float (&World)[16], int32 Lod, int32 Part, FStringView Name);

    /** Adds the corners of Node's triangles, in its own space, as the collision shape Shape of the mesh's node NodeIndex, moving with the part Part or the body for -1 */
    static void AddCollision(struct FGltfImport& Import, const struct cgltf_node& Node, EMeshCollisionShape Shape, int32 NodeIndex, int32 Part, FStringView Name);

    /** The image a material's View shows among the mesh's, added the first time it is used with the color space bSrgb and the cut-out alpha Cutoff (0 for none), or -1 for none; Name names the material in warnings */
    [[nodiscard]] static int32 AddImage(struct FGltfImport& Import, const struct cgltf_texture_view& View, bool bSrgb, float Cutoff, FStringView Name);

    /** Reads "Cells": [Columns, Rows], a key of a material's JSON extras object, into Material; false when it is there but not two whole numbers from 1 to 256 */
    [[nodiscard]] static bool ReadCells(const char* Extras, FMeshMaterial& Material);

    /** Puts the triangles and their corners in order of level of detail, then part, then material, then node, with one section for each level, part and material */
    static void AddSections(struct FGltfImport& Import);

    /** Makes the tangents of the corners that the file gives none, from the corners' places, normals and texture points */
    static void MakeTangents(struct FGltfImport& Import);

    /** The image Image of the file, decoded; Directory holds the model, for an image in a file of its own */
    [[nodiscard]] static TResult<FImage> ReadImage(const struct cgltf_image& Image, FStringView Directory);

    /** The shape a node called Name stands for, when it is a collision node */
    [[nodiscard]] static TOptional<EMeshCollisionShape> GetCollisionShape(FStringView Name);

    /** Out is Matrix inverted, both by columns, for a matrix that turns, scales and moves; all zeros but the last for one that flattens space */
    static void InvertAffine(const float (&Matrix)[16], float (&Out)[16]);

    /** Out is Left times Right, all by columns, so it moves a point by Right, then by Left */
    static void Multiply(const float (&Left)[16], const float (&Right)[16], float (&Out)[16]);

    /** A node's matrix from glTF's axes, in meters, to the engine's, in centimeters, as a place, a rotation and a scale */
    [[nodiscard]] static FTransform ToEngineTransform(const float (&Matrix)[16]);

    /** A point or direction from glTF's axes, in meters, to the engine's, in centimeters */
    [[nodiscard]] static FVector ToEngine(float X, float Y, float Z, float Scale);
};
