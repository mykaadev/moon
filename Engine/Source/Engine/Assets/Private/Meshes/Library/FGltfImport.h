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
    TArray<uint32> Indices;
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
    /** The parsed file */
    const struct cgltf_data* Data = nullptr;

    /** The mesh it becomes */
    FMeshData Mesh;

    /** The triangles of each primitive, in the order of the nodes */
    TArray<FGltfRun> Runs;

    /** For each part, its node's world matrix inverted, in the file's axes and meters */
    TArray<FMatrix44> PartInverses;

    /** For each corner, 1 when the file gives its tangent */
    TArray<uint8> FileTangents;

    /** True when a material has a normal map, so every corner needs a tangent */
    bool bTangents = false;

    /** The levels of detail beside the full mesh that nodes hold, one bit each: bit 1 for _LOD1 up to bit 7 */
    uint8 LodMask = 0;

    /** Centimeters in one of glTF's meters */
    static constexpr float CentimetersPerMeter = 100.0f;

    /** How many centimeters one of the file's meters becomes; more or less than 100 when the mesh is imported at
     *  another scale */
    float UnitsPerMeter = CentimetersPerMeter;
};

// The triangles MikkTSpace makes tangents for, and the functions it calls to read and write them
struct FGltfTangents final
{
    /** The mesh, which takes the tangents */
    FMeshData& Mesh;

    /** For each corner, 1 when the file gives its tangent, which stays */
    const TArray<uint8>& FileTangents;

    /** Three corners per triangle that has a corner without a tangent from the file, wound for MikkTSpace */
    TArray<uint32> Faces;

    /** Constructor */
    FGltfTangents(FMeshData& InMesh, const TArray<uint8>& InFileTangents, TArray<uint32> InFaces)
        : Mesh(InMesh), FileTangents(InFileTangents), Faces(MoveTemp(InFaces))
    {
    }

    /** The corner Vertex of the triangle Face */
    [[nodiscard]] FMeshVertex& GetCorner(int Face, int Vertex) const;

    /** The triangles of Import that have a corner without a tangent from the file */
    [[nodiscard]] static TArray<uint32> FindFaces(const FGltfImport& Import);

    /** The tangents of Mikk's context */
    [[nodiscard]] static FGltfTangents& From(const struct SMikkTSpaceContext* Mikk);

    /** The number of triangles */
    [[nodiscard]] static int GetFaceCount(const struct SMikkTSpaceContext* Mikk);

    /** The number of corners of a triangle, always 3 */
    [[nodiscard]] static int GetCornerCount(const struct SMikkTSpaceContext* Mikk, int Face);

    /** Writes the position of a corner to Out */
    static void GetPosition(const struct SMikkTSpaceContext* Mikk, float Out[], int Face, int Vertex);

    /** Writes the normal of a corner to Out */
    static void GetNormal(const struct SMikkTSpaceContext* Mikk, float Out[], int Face, int Vertex);

    /** Writes the texture coordinate of a corner to Out, with V running up */
    static void GetTextureCoordinate(const struct SMikkTSpaceContext* Mikk, float Out[], int Face, int Vertex);

    /** Keeps the tangent made for a corner whose file gives none */
    static void SetTangent(
        const struct SMikkTSpaceContext* Mikk, const float Tangent[], float Sign, int Face, int Vertex);
};

// Owns a parsed glTF file with its data files, and frees it when it goes
class MGltfData final
{
public: // Functions
    /** Constructor */
    MGltfData() = default;

    /** Destructor. Frees the parsed file */
    ~MGltfData();

    MGltfData(const MGltfData&) = delete;
    MGltfData& operator=(const MGltfData&) = delete;

    /** Parses the model at FilePath and reads its data files; an error when either cannot be read */
    [[nodiscard]] TResult<void> Open(FStringView FilePath);

    /** The parsed file, once Open has succeeded */
    [[nodiscard]] const struct cgltf_data& Get() const { return *Data; }

private: // Variables
    /** The parsed file, or null before Open */
    struct cgltf_data* Data = nullptr;
};

// The steps that read a parsed glTF file into a mesh
class FGltfReader final
{
public: // Functions
    FGltfReader() = delete;

    /** Moves the levels of detail down to close the gaps between those the nodes hold, warning about each gap */
    static void CloseLodGaps(FGltfImport& Import);

    /** Reads every material, then a plain one for the primitives that name none */
    static void AddMaterials(FGltfImport& Import);

    /** The material Source, called Name in warnings, with its images added to the mesh's */
    [[nodiscard]] static FMeshMaterial ReadMaterial(
        FGltfImport& Import, const struct cgltf_material& Source, FStringView Name);

    /** Warns once about each feature of Source that the engine does not draw */
    static void WarnIgnoredFeatures(FGltfImport& Import, const struct cgltf_material& Source);

    /** The image View shows among the mesh's, added on first use with the color space bSrgb and the cut-out alpha
     *  Cutoff (0 for none), or -1 for none */
    [[nodiscard]] static int32 AddImage(
        FGltfImport& Import, const struct cgltf_texture_view& View, bool bSrgb, float Cutoff, FStringView Name);

    /** Reads the key "Cells": [Columns, Rows] of a material's JSON extras into Material; false when it is there but not
     *  two whole numbers from 1 to 256 */
    [[nodiscard]] static bool ReadCells(FStringView Extras, FMeshMaterial& Material);

    /** Where the value of the top-level key Key of the JSON object Json starts, or -1 when it has none */
    [[nodiscard]] static int32 FindTopKey(FStringView Json, FStringView Key);

    /** The image Image of the file, decoded; Directory holds the model, for an image in a file of its own */
    [[nodiscard]] static TResult<FImage> ReadImage(const struct cgltf_image& Image, FStringView Directory);

    /** Adds Node under the mesh's node Parent, then its children; the Parent arguments are the roles of the node
     *  above */
    static TResult<void> AddNode(FGltfImport& Import, const struct cgltf_node& Node, int32 Parent,
        int32 ParentLod, int32 ParentPart, TOptional<EMeshCollisionShape> ParentCollision);

    /** The part a node called Name at World starts or joins, as the mesh's node NodeIndex, or ParentPart when it is
     *  none */
    [[nodiscard]] static int32 GetPart(
        FGltfImport& Import, FStringView Name, int32 NodeIndex, int32 ParentPart, const FMatrix44& World);

    /** Warns when World shears, which a place, a rotation and a scale cannot hold */
    static void WarnIfSheared(FGltfImport& Import, const FMatrix44& World, FStringView Name);

    /** Warns when World mirrors, which turns the triangles around */
    static void WarnIfMirrored(FGltfImport& Import, const FMatrix44& World, FStringView Name);

    /** Adds a point or spot Light held by a node at World; a directional light, or one under a level of detail Lod
     *  above 0, is left out with a warning */
    static void AddLight(FGltfImport& Import, const struct cgltf_light& Light, const FMatrix44& World, int32 Lod,
        FStringView Name);

    /** Adds one primitive of a mesh, moved by World, at the level of detail Lod, in the part Part or -1 for the body */
    static TResult<void> AddPrimitive(FGltfImport& Import, const struct cgltf_primitive& Primitive,
        const FMatrix44& World, int32 Lod, int32 Part, FStringView Name);

    /** The corner lists of Primitive */
    [[nodiscard]] static FGltfAttributes FindAttributes(const struct cgltf_primitive& Primitive);

    /** Adds the corners of Attributes, moved by World, to the mesh, with their tangents when the mesh needs them */
    static void AddVertices(
        FGltfImport& Import, const FGltfAttributes& Attributes, const FMatrix44& World);

    /** Adds the triangles of Primitive to Run, turned around when World mirrors them; an error when one names a missing
     *  corner */
    [[nodiscard]] static TResult<void> AddTriangles(
        const struct cgltf_primitive& Primitive, const FMatrix44& World, FGltfRun& Run, FStringView Name);

    /** Gives each corner of Run the average facing of its triangles */
    static void AverageNormals(FMeshData& Mesh, const FGltfRun& Run);

    /** Adds the corners of Node's triangles, in its own space, as the collision shape Shape of the mesh's node
     *  NodeIndex, moving with Part or the body for -1 */
    static void AddCollision(FGltfImport& Import, const struct cgltf_node& Node, EMeshCollisionShape Shape,
        int32 NodeIndex, int32 Part, FStringView Name);

    /** Puts the triangles and corners in order of level of detail, part, material, then node, with one section for each
     *  level, part and material */
    static void AddSections(FGltfImport& Import);

    /** Makes the tangents of the corners that the file gives none, from their places, normals and texture points */
    static void MakeTangents(FGltfImport& Import);

    /** The shape a node called Name stands for, when it is a collision node */
    [[nodiscard]] static TOptional<EMeshCollisionShape> GetCollisionShape(FStringView Name);

    /** A node's matrix from glTF's axes, in meters, to the engine's, in centimeters, as a place, a rotation and a
     *  scale */
    [[nodiscard]] static FTransform ToEngineTransform(const FGltfImport& Import, const FMatrix44& Matrix);

    /** A point or direction from glTF's axes to the engine's, multiplied by Scale */
    [[nodiscard]] static FVector ToEngine(const FVector& Vector, float Scale);
};
