#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FImage.h"
#include "Math/FMatrix44.h"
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

    /** Reads the model at FilePath without its images, with its box and tree of boxes made, and what it left out or
     *  could not do well in its warnings */
    [[nodiscard]] static TResult<FMeshData> Load(FStringView FilePath);

    /** Decodes MeshImages, the image list Load gave for the model at FilePath, in that order and with all their sizes.
     *  Those that cannot be read stay empty, each with a sentence in OutWarnings */
    [[nodiscard]] static TResult<TArray<FImage>> LoadImages(
        FStringView FilePath, const TArray<FMeshImage>& MeshImages, TArray<FString>& OutWarnings);

private:
    /** The parsed file with its data files, which the caller frees with cgltf_free */
    [[nodiscard]] static TResult<struct cgltf_data*> Open(FStringView FilePath);

    /** Moves the levels of detail down to close the gaps between those the nodes hold, warning about each gap */
    static void CloseLodGaps(struct FGltfImport& Import);

    /** Reads every material, then a plain one for the primitives that name none */
    static void AddMaterials(struct FGltfImport& Import);

    /** The material Source, called Name in warnings, with its images added to the mesh's */
    [[nodiscard]] static FMeshMaterial ReadMaterial(
        struct FGltfImport& Import, const struct cgltf_material& Source, FStringView Name);

    /** Warns once about each feature of Source that the engine does not draw */
    static void WarnIgnoredFeatures(struct FGltfImport& Import, const struct cgltf_material& Source);

    /** The image View shows among the mesh's, added on first use with the color space bSrgb and the cut-out alpha
     *  Cutoff (0 for none), or -1 for none */
    [[nodiscard]] static int32 AddImage(
        struct FGltfImport& Import, const struct cgltf_texture_view& View, bool bSrgb, float Cutoff, FStringView Name);

    /** Reads the key "Cells": [Columns, Rows] of a material's JSON extras into Material; false when it is there but not
     *  two whole numbers from 1 to 256 */
    [[nodiscard]] static bool ReadCells(FStringView Extras, FMeshMaterial& Material);

    /** Where the value of the top-level key Key of the JSON object Json starts, or -1 when it has none */
    [[nodiscard]] static int32 FindTopKey(FStringView Json, FStringView Key);

    /** Text without its leading whitespace */
    [[nodiscard]] static FStringView SkipSpaces(FStringView Text);

    /** The image Image of the file, decoded; Directory holds the model, for an image in a file of its own */
    [[nodiscard]] static TResult<FImage> ReadImage(const struct cgltf_image& Image, FStringView Directory);

    /** Adds Node under the mesh's node Parent, then its children; the Parent arguments are the roles of the node
     *  above */
    static TResult<void> AddNode(struct FGltfImport& Import, const struct cgltf_node& Node, int32 Parent,
        int32 ParentLod, int32 ParentPart, TOptional<EMeshCollisionShape> ParentCollision);

    /** The part a node called Name at World starts or joins, as the mesh's node NodeIndex, or ParentPart when it is
     *  none */
    [[nodiscard]] static int32 GetPart(
        struct FGltfImport& Import, FStringView Name, int32 NodeIndex, int32 ParentPart, const FMatrix44& World);

    /** Warns when World shears, which a place, a rotation and a scale cannot hold */
    static void WarnIfSheared(struct FGltfImport& Import, const FMatrix44& World, FStringView Name);

    /** Warns when World mirrors, which turns the triangles around */
    static void WarnIfMirrored(struct FGltfImport& Import, const FMatrix44& World, FStringView Name);

    /** The determinant of the turn and scale of Matrix: below 0 when it mirrors */
    [[nodiscard]] static float GetDeterminant(const FMatrix44& Matrix);

    /** Adds a point or spot Light held by a node at World; a directional light, or one under a level of detail Lod
     *  above 0, is left out with a warning */
    static void AddLight(struct FGltfImport& Import, const struct cgltf_light& Light, const FMatrix44& World, int32 Lod,
        FStringView Name);

    /** Adds one primitive of a mesh, moved by World, at the level of detail Lod, in the part Part or -1 for the body */
    static TResult<void> AddPrimitive(struct FGltfImport& Import, const struct cgltf_primitive& Primitive,
        const FMatrix44& World, int32 Lod, int32 Part, FStringView Name);

    /** The corner lists of Primitive */
    [[nodiscard]] static struct FGltfAttributes FindAttributes(const struct cgltf_primitive& Primitive);

    /** Adds the corners of Attributes, moved by World, to the mesh, with their tangents when the mesh needs them */
    static void AddVertices(
        struct FGltfImport& Import, const struct FGltfAttributes& Attributes, const FMatrix44& World);

    /** Adds the triangles of Primitive to Run, turned around when World mirrors them; an error when one names a missing
     *  corner */
    [[nodiscard]] static TResult<void> AddTriangles(
        const struct cgltf_primitive& Primitive, const FMatrix44& World, struct FGltfRun& Run, FStringView Name);

    /** Gives each corner of Run the average facing of its triangles */
    static void AverageNormals(FMeshData& Mesh, const struct FGltfRun& Run);

    /** Adds the corners of Node's triangles, in its own space, as the collision shape Shape of the mesh's node
     *  NodeIndex, moving with Part or the body for -1 */
    static void AddCollision(struct FGltfImport& Import, const struct cgltf_node& Node, EMeshCollisionShape Shape,
        int32 NodeIndex, int32 Part, FStringView Name);

    /** Puts the triangles and corners in order of level of detail, part, material, then node, with one section for each
     *  level, part and material */
    static void AddSections(struct FGltfImport& Import);

    /** Makes the tangents of the corners that the file gives none, from their places, normals and texture points */
    static void MakeTangents(struct FGltfImport& Import);

    /** The shape a node called Name stands for, when it is a collision node */
    [[nodiscard]] static TOptional<EMeshCollisionShape> GetCollisionShape(FStringView Name);

    /** A node's matrix from glTF's axes, in meters, to the engine's, in centimeters, as a place, a rotation and a
     *  scale */
    [[nodiscard]] static FTransform ToEngineTransform(const FMatrix44& Matrix);

    /** A point or direction from glTF's axes to the engine's, multiplied by Scale */
    [[nodiscard]] static FVector ToEngine(const FVector& Vector, float Scale);

private: // Variables
    /** Centimeters in one of glTF's meters */
    static constexpr float CentimetersPerMeter = 100.0f;
};
