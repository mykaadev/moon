#pragma once

#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetTypes.h"
#include "CoreMinimal.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Meshes/Library/FGltfFile.h"

#include <doctest/doctest.h>

// Prints an FString in a failed check, in place of "{?}"
template <>
struct doctest::StringMaker<FString>
{
    /** The text of Value */
    static doctest::String convert(const FString& Value) { return doctest::String(Value.GetCStr()); }
};

// A new, empty directory in the temporary directory of the system, deleted when this
// object is destroyed
class MTemporaryDirectory final
{
public: // Functions
    /** Constructor */
    MTemporaryDirectory()
        : Path(FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid())))
    {
        REQUIRE(FFileSystem::CreateDirectories(Path).IsOk());
    }

    /** Deletes the directory and its contents */
    ~MTemporaryDirectory() { (void)FFileSystem::DeleteDirectoryRecursively(Path); }

    MTemporaryDirectory(const MTemporaryDirectory&) = delete;
    MTemporaryDirectory& operator=(const MTemporaryDirectory&) = delete;

    /** The directory */
    [[nodiscard]] const FString& GetPath() const { return Path; }

    /** Writes Text to the file at RelativePath, and creates its directories */
    void WriteFile(FStringView RelativePath, FStringView Text) const
    {
        const FString File = FPath::Combine(Path, RelativePath);
        REQUIRE(FFileSystem::CreateDirectories(FPath::GetDirectory(File)).IsOk());
        REQUIRE(FFileSystem::WriteTextFile(File, Text).IsOk());
    }

private: // Variables
    /** The directory */
    FString Path;
};

// A glTF model that a test writes: its corner data goes into a .bin file beside it, and the
// test writes the nodes, meshes and materials as JSON
//
//     MGltfTestModel Model;
//     const int32 Corners = Model.AddFloats({0, 0, 1, 1, 0, 0, 0, 1, 0}, 3);
//     const FString Path = Model.Save(Directory, "Rock", R"("nodes": [...], "meshes": [...])");
class MGltfTestModel final
{
public: // Functions
    /** Adds Values, Components to an element (1 to 4), and returns their accessor */
    int32 AddFloats(std::initializer_list<float> Values, int32 Components)
    {
        static constexpr FStringView Types[] = {"SCALAR", "VEC2", "VEC3", "VEC4"};
        const int32 Count = static_cast<int32>(Values.size()) / Components;
        return Add(TArrayView<const uint8>(reinterpret_cast<const uint8*>(Values.begin()),
                       static_cast<int32>(Values.size() * sizeof(float))),
            5126, Count, Types[Components - 1]);
    }

    /** Adds Indices, three to a triangle, and returns their accessor */
    int32 AddIndices(std::initializer_list<uint16> Indices)
    {
        return Add(TArrayView<const uint8>(reinterpret_cast<const uint8*>(Indices.begin()),
                       static_cast<int32>(Indices.size() * sizeof(uint16))),
            5123, static_cast<int32>(Indices.size()), "SCALAR");
    }

    /** Writes Name.gltf and Name.bin into Directory, with Json between the asset's version and the data, and returns
     *  the .gltf's path */
    FString Save(FStringView Directory, FStringView Name, FStringView Json) const
    {
        const FString Binary = FString::Format("{}.bin", Name);
        REQUIRE(FFileSystem::WriteBinaryFile(FPath::Combine(Directory, Binary), Bytes).IsOk());
        const FString Text = FString::Format(
            R"({{"asset": {{"version": "2.0"}}, {}, "buffers": [{{"byteLength": {}, "uri": "{}"}}],
              "bufferViews": [{}], "accessors": [{}]}})",
            Json, Bytes.Num(), Binary, FString::Join(Views, ", "), FString::Join(Accessors, ", "));
        const FString Path = FPath::Combine(Directory, FString::Format("{}.gltf", Name));
        REQUIRE(FFileSystem::WriteTextFile(Path, Text).IsOk());
        return Path;
    }

private:
    /** Adds Data as a view and an accessor of Count elements of Type, made of components of the type Component */
    int32 Add(TArrayView<const uint8> Data, int32 Component, int32 Count, FStringView Type)
    {
        while (Bytes.Num() % 4 != 0)
        {
            Bytes.Add(0);
        }
        Views.Add(FString::Format(R"({{"buffer": 0, "byteOffset": {}, "byteLength": {}}})", Bytes.Num(), Data.Num()));
        Accessors.Add(FString::Format(R"({{"bufferView": {}, "componentType": {}, "count": {}, "type": "{}"}})",
            Views.Num() - 1, Component, Count, Type));
        for (const uint8 Byte : Data)
        {
            Bytes.Add(Byte);
        }
        return Accessors.Num() - 1;
    }

private: // Variables
    /** The .bin file's bytes */
    TArray<uint8> Bytes;

    /** The views of the bytes, as JSON */
    TArray<FString> Views;

    /** The accessors of the views, as JSON */
    TArray<FString> Accessors;
};

// Models the tests share, written into a temporary directory
class FMeshImportTest final
{
public: // Functions
    FMeshImportTest() = delete;

    /** A model of one triangle with the corners (1, 0, 0), (0, 1, 0) and (0, 0, 1) in glTF's meters, facing (1, 1, 1),
     *  under the nodes of Nodes; its mesh is 0 */
    [[nodiscard]] static FString SaveTriangle(const MTemporaryDirectory& Directory, FStringView Nodes)
    {
        MGltfTestModel Model;
        const int32 Positions = Model.AddFloats({1, 0, 0, 0, 1, 0, 0, 0, 1}, 3);
        const int32 Normals = Model.AddFloats(
            {0.57735f, 0.57735f, 0.57735f, 0.57735f, 0.57735f, 0.57735f, 0.57735f, 0.57735f, 0.57735f}, 3);
        return Model.Save(Directory.GetPath(), "Triangle",
            FString::Format(R"("scene": 0, "scenes": [{{"nodes": [0]}}], "nodes": [{}],
            "meshes": [{{"primitives": [{{"attributes": {{"POSITION": {}, "NORMAL": {}}}}}]}}])",
                Nodes, Positions, Normals));
    }

    /** A model of a square from (0, 0, 0) to (1, 1, 0) in glTF's meters, facing +Z, with U along +X and V down, and a
     *  material with a normal map; with bTangent, the file gives each corner the tangent (1, 0, 0, 1), as the image's
     *  top lies along the normal crossed with +X. Node is the JSON of its one node, which shows mesh 0 */
    [[nodiscard]] static FString SaveSquare(const MTemporaryDirectory& Directory, FStringView Node, bool bTangent)
    {
        MGltfTestModel Model;
        const int32 Positions = Model.AddFloats({0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0}, 3);
        const int32 Normals = Model.AddFloats({0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1}, 3);
        const int32 Coordinates = Model.AddFloats({0, 1, 1, 1, 1, 0, 0, 0}, 2);
        const int32 Tangents = Model.AddFloats({1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1}, 4);
        const int32 Indices = Model.AddIndices({0, 1, 2, 0, 2, 3});
        const FString Attributes = bTangent ? FString::Format(R"(, "TANGENT": {})", Tangents) : FString();
        return Model.Save(Directory.GetPath(), "Square",
            FString::Format(R"("scene": 0, "scenes": [{{"nodes": [0]}}], "nodes": [{}],
            "images": [{{"uri": "Bumps.png"}}], "textures": [{{"source": 0}}],
            "materials": [{{"normalTexture": {{"index": 0}}}}],
            "meshes": [{{"primitives": [{{"attributes": {{"POSITION": {}, "NORMAL": {}, "TEXCOORD_0": {}{}}},
            "indices": {}, "material": 0}}]}}])",
                Node, Positions, Normals, Coordinates, Attributes, Indices));
    }

    /** Reads the model at Path, and requires that it can be */
    [[nodiscard]] static FMeshData Load(FStringView Path)
    {
        TResult<FMeshData> Loaded = FGltfFile::Load(Path);
        REQUIRE(Loaded.IsOk());
        return Loaded.StealValue();
    }

    /** True when the front of each triangle of Mesh, its corners turning clockwise seen from the front, faces the way
     *  its first corner's normal does */
    [[nodiscard]] static bool FacesItsNormals(const FMeshData& Mesh)
    {
        for (int32 Index = 0; Index + 2 < Mesh.Indices.Num(); Index += 3)
        {
            const FMeshVertex& A = Mesh.Vertices[static_cast<int32>(Mesh.Indices[Index])];
            const FMeshVertex& B = Mesh.Vertices[static_cast<int32>(Mesh.Indices[Index + 1])];
            const FMeshVertex& C = Mesh.Vertices[static_cast<int32>(Mesh.Indices[Index + 2])];
            if (FVector::DotProduct(FVector::CrossProduct(C.Position - A.Position, B.Position - A.Position), A.Normal)
                <= 0.0f)
            {
                return false;
            }
        }
        return true;
    }
};

// The types the asset tests read: those of Assets, with copies of the scene and prefab types as folder
// assets, since Assets cannot link the module that owns them; for tests only
struct FAssetsTestTypes final
{
public: // Functions
    /** The types, made on the first call and kept until the tests end */
    [[nodiscard]] static const MAssetTypes& Get()
    {
        static const TUniquePtr<MAssetTypes> AssetTypes = Make();
        return *AssetTypes;
    }

public: // Variables
    /** A scene, a folder asset */
    static constexpr FName Scene = FName("Scene");

    /** A prefab, a folder asset */
    static constexpr FName Prefab = FName("Prefab");

private:
    /** Registers the types */
    [[nodiscard]] static TUniquePtr<MAssetTypes> Make()
    {
        TUniquePtr<MAssetTypes> AssetTypes = MakeUnique<MAssetTypes>();
        FAssetsAssetTypes::Register(*AssetTypes);
        FAssetTypeDesc SceneDesc;
        SceneDesc.Name = Scene;
        SceneDesc.Extensions = {"scene"};
        SceneDesc.bFolderAsset = true;
        AssetTypes->Register(SceneDesc);
        FAssetTypeDesc PrefabDesc;
        PrefabDesc.Name = Prefab;
        PrefabDesc.Extensions = {"prefab"};
        PrefabDesc.bFolderAsset = true;
        AssetTypes->Register(PrefabDesc);
        return AssetTypes;
    }
};
