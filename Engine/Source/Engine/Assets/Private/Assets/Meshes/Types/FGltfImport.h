#pragma once

#include "Assets/Meshes/Types/FMeshData.h"
#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FMatrix44.h"

// The triangles of one glTF primitive, before they are put in order
struct FGltfRun final
{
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

// The bones of one glTF skin, and where its corners lie in the mesh
struct FGltfSkin final
{
    /** Its first bone among the mesh's, the others in a row after it */
    int32 FirstBone = 0;

    /** How many bones it has */
    int32 BoneCount = 0;

    /** Takes its corners from the file into the space of the mesh, in the file's axes and meters */
    FMatrix44 Shape = FMatrix44::Identity();
};

// Where the primitives of a node go
struct FGltfPlace final
{
    /** Takes their corners into the space of the mesh, or of their part, in the file's axes and meters */
    FMatrix44 World;

    /** Their part among the mesh's, or -1 for the body */
    int32 Part = -1;

    /** The node among the mesh's */
    int32 Node = 0;

    /** The skin that moves their corners; null when they follow the node */
    const FGltfSkin* Skin = nullptr;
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

    /** The skins of the file */
    TArray<FGltfSkin> Skins;

    /** How many of the mesh's bones come from skins: the first ones, which name nodes of the file until all nodes are read */
    int32 SkinBones = 0;

    /** For each node of the file, its place among the mesh's, or -1 when it is not in the scene */
    TArray<int32> NodePlaces;

    /** For each node of the file, 1 when it is a bone */
    TArray<uint8> Joints;

    /** For each node of the file, 1 when an animation moves it */
    TArray<uint8> Animated;

    /** True when the file has skins or animations, so each corner says what it follows */
    bool bBones = false;

    /** True when a material has a normal map, so every corner needs a tangent */
    bool bTangents = false;

    /** Centimeters in one of glTF's meters */
    static constexpr float CentimetersPerMeter = 100.0f;

    /** How many centimeters one of the file's meters becomes; not 100 at another import scale */
    float UnitsPerMeter = CentimetersPerMeter;
};

// The triangles MikkTSpace makes tangents for, and the functions it calls to read and write them
struct FGltfTangents final
{
    /** The mesh, which takes the tangents */
    FMeshData& Mesh;

    /** For each corner, 1 when the file gives its tangent, which stays */
    const TArray<uint8>& FileTangents;

    /** Three corners per triangle that has a corner without a file tangent */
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

    /** The file's bytes, which the parsed file points into */
    TArray<uint8> Bytes;
};

// The steps that read a parsed glTF file into a mesh
class LGltfReaderLibrary final
{
public: // Functions
    LGltfReaderLibrary() = delete;

    /** Reads every material, then a plain one for the primitives that name none */
    static void AddMaterials(FGltfImport& Import);

    /** The material Source, called Name in warnings, with its images added to the mesh's */
    [[nodiscard]] static FMeshMaterial ReadMaterial(
        FGltfImport& Import, const struct cgltf_material& Source, FStringView Name);

    /** Warns once about each feature of Source that the engine does not draw */
    static void WarnIgnoredFeatures(FGltfImport& Import, const struct cgltf_material& Source);

    /** Gets the index of the image View shows, adding it on first use; -1 for none */
    [[nodiscard]] static int32 AddImage(
        FGltfImport& Import, const struct cgltf_texture_view& View, bool bSrgb, float Cutoff, FStringView Name);

    /** Reads the "Cells": [Columns, Rows] extras key */
    [[nodiscard]] static bool ReadCells(FStringView Extras, FMeshMaterial& Material);

    /** Reads the extras keys "WindBend", "WindSwings", "WindFlutter" and "WindHeldAt", named as the values of FWindSway */
    [[nodiscard]] static bool ReadWind(FStringView Extras, struct FWindSway& Wind);

    /** The text of the top-level key Key of the JSON object Json, whose value is one number or word; empty without it */
    [[nodiscard]] static FStringView GetTopText(FStringView Json, FStringView Key);

    /** Where the value of the top-level key Key of the JSON object Json starts, or -1 when it has none */
    [[nodiscard]] static int32 FindTopKey(FStringView Json, FStringView Key);

    /** The decoded image Image of the file */
    [[nodiscard]] static TResult<FImage> ReadImage(const struct cgltf_image& Image, FStringView Directory);

    /** Adds Node under the mesh's node Parent, then its children */
    static TResult<void> AddNode(FGltfImport& Import, const struct cgltf_node& Node, int32 Parent,
        int32 ParentPart, TOptional<EMeshCollisionShape> ParentCollision);

    /** Gets the part that the node called Name starts or joins */
    [[nodiscard]] static int32 GetPart(
        FGltfImport& Import, FStringView Name, int32 NodeIndex, int32 ParentPart, const FMatrix44& World);

    /** Warns when World shears, which a place, a rotation and a scale cannot hold */
    static void WarnIfSheared(FGltfImport& Import, const FMatrix44& World, FStringView Name);

    /** Warns when World mirrors, which turns the triangles around */
    static void WarnIfMirrored(FGltfImport& Import, const FMatrix44& World, FStringView Name);

    /** Adds a point or spot Light at World */
    static void AddLight(FGltfImport& Import, const struct cgltf_light& Light, const FMatrix44& World,
        FStringView Name);

    /** Adds one primitive of a mesh at Place */
    static TResult<void> AddPrimitive(FGltfImport& Import, const struct cgltf_primitive& Primitive,
        const FGltfPlace& Place, FStringView Name);

    /** The corner lists of Primitive */
    [[nodiscard]] static FGltfAttributes FindAttributes(const struct cgltf_primitive& Primitive);

    /** Adds the corners of Attributes, moved by World, to the mesh */
    static void AddVertices(
        FGltfImport& Import, const FGltfAttributes& Attributes, const FMatrix44& World);

    /** Adds the triangles of Primitive to Run, flipped when World mirrors them */
    [[nodiscard]] static TResult<void> AddTriangles(
        const struct cgltf_primitive& Primitive, const FMatrix44& World, FGltfRun& Run, FStringView Name);

    /** Gives each corner of Run the average facing of its triangles */
    static void AverageNormals(FMeshData& Mesh, const FGltfRun& Run);

    /** Adds the corners of Node's triangles as collision shape Shape of node NodeIndex */
    static void AddCollision(FGltfImport& Import, const struct cgltf_node& Node, EMeshCollisionShape Shape,
        int32 NodeIndex, int32 Part, FStringView Name);

    /** Reads the bones of every skin, and which nodes animations move */
    [[nodiscard]] static TResult<void> AddSkins(FGltfImport& Import);

    /** Adds what the VertexCount corners of Primitive follow: bones of Skin */
    static void AddWeights(FGltfImport& Import, const struct cgltf_primitive& Primitive, const FGltfSkin& Skin, int32 VertexCount, FStringView Name);

    /** Lets VertexCount corners follow the node NodeIndex of the mesh, which is at World at rest */
    static void AddRigidWeights(FGltfImport& Import, int32 NodeIndex, const FMatrix44& World, int32 VertexCount);

    /** Leaves each bone once and drops those without corners, when all nodes and corners are in place */
    static void FinishBones(FGltfImport& Import);

    /** True when A and B move things to the same places */
    [[nodiscard]] static bool AreClose(const FMatrix44& A, const FMatrix44& B);

    /** Reads every animation */
    static void AddClips(FGltfImport& Import);

    /** Adds the keys of Channel to Clip, which starts at Start in the file */
    static void AddChannel(FGltfImport& Import, const struct cgltf_animation_channel& Channel, float Start, FMeshClip& Clip);

    /** Reads the keys of Sampler with Parts numbers each, a curve as short straight parts and a jump as two keys at one time */
    static void ReadKeys(const struct cgltf_animation_sampler& Sampler, int32 Parts, float Start, bool bTurn, TArray<float>& OutTimes,
        TArray<TStaticArray<float, 4>>& OutValues);

    /** Drops the keys that Fits(Before, After, Key, Alpha) finds on the way between their neighbors */
    template <typename KeyType, typename FitsType>
    static void DropKeys(TArray<float>& Times, TArray<KeyType>& Keys, const FitsType& Fits);

    /** Orders triangles by part, material, then node, with a section for each */
    static void AddSections(FGltfImport& Import);

    /** Makes the tangents of the corners that the file gives none */
    static void MakeTangents(FGltfImport& Import);

    /** True when a node called Name holds a simpler copy for far away, as its ending _LOD1 to _LOD9 says */
    [[nodiscard]] static bool IsSimplerCopy(FStringView Name);

    /** The shape a node called Name stands for, when it is a collision node */
    [[nodiscard]] static TOptional<EMeshCollisionShape> GetCollisionShape(FStringView Name);

    /** A node's matrix from glTF's axes and meters to the engine's */
    [[nodiscard]] static FTransform ToEngineTransform(const FGltfImport& Import, const FMatrix44& Matrix);

    /** The same for a node whose place, turn and scale are given apart, which stay as they are */
    [[nodiscard]] static FTransform ToEngineParts(const FGltfImport& Import, const struct cgltf_node& Node);

    /** The same for any matrix, also one that shears */
    [[nodiscard]] static FMatrix44 ToEngineMatrix(const FGltfImport& Import, const FMatrix44& Matrix);

    /** A turn from glTF's axes to the engine's */
    [[nodiscard]] static FQuat ToEngineRotation(float X, float Y, float Z, float W);

    /** A point or direction from glTF's axes to the engine's, multiplied by Scale */
    [[nodiscard]] static FVector ToEngine(const FVector& Vector, float Scale);
};

template <typename KeyType, typename FitsType>
void LGltfReaderLibrary::DropKeys(TArray<float>& Times, TArray<KeyType>& Keys, const FitsType& Fits)
{
    // From each key that stays, as far as one straight line holds all between. A line is not longer than this
    static constexpr int32 LongestLine = 128;
    TArray<float> KeptTimes = {Times[0]};
    TArray<KeyType> Kept = {Keys[0]};
    int32 Last = 0;
    for (int32 Next = 2; Next < Times.Num(); ++Next)
    {
        bool bStraight = Next - Last < LongestLine;
        for (int32 Index = Last + 1; bStraight && Index < Next; ++Index)
        {
            const float Room = Times[Next] - Times[Last];
            bStraight = Fits(Keys[Last], Keys[Next], Keys[Index], Room > 0.0f ? (Times[Index] - Times[Last]) / Room : 0.0f);
        }
        if (!bStraight)
        {
            Last = Next - 1;
            KeptTimes.Add(Times[Last]);
            Kept.Add(Keys[Last]);
        }
    }
    if (Times.Num() > 1 && (Kept.Num() > 1 || !Fits(Keys[0], Keys[0], Keys.Last(), 0.0f)))
    {
        KeptTimes.Add(Times.Last());
        Kept.Add(Keys.Last());
    }
    Times = MoveTemp(KeptTimes);
    Keys = MoveTemp(Kept);
}
