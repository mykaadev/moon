#pragma once

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Meshes/Libraries/LGltfFileLibrary.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"

#include <doctest/doctest.h>

// Prints an FString in a failed check, in place of "{?}"
template <>
struct doctest::StringMaker<FString>
{
    /** The text of Value */
    static doctest::String convert(const FString& Value) { return doctest::String(Value.GetCStr()); }
};

// A new empty temporary directory, deleted when this object is destroyed
class MTemporaryDirectory final
{
public: // Functions
    /** Constructor */
    MTemporaryDirectory()
        : Path(LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid())))
    {
        REQUIRE(LFileSystemLibrary::CreateDirectories(Path).IsOk());
    }

    /** Deletes the directory and its contents */
    ~MTemporaryDirectory() { (void)LFileSystemLibrary::DeleteDirectoryRecursively(Path); }

    MTemporaryDirectory(const MTemporaryDirectory&) = delete;
    MTemporaryDirectory& operator=(const MTemporaryDirectory&) = delete;

    /** The directory */
    [[nodiscard]] const FString& GetPath() const { return Path; }

    /** Writes Text to the file at RelativePath, and creates its directories */
    void WriteFile(FStringView RelativePath, FStringView Text) const
    {
        const FString File = LPathLibrary::Combine(Path, RelativePath);
        REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(File)).IsOk());
        REQUIRE(LFileSystemLibrary::WriteTextFile(File, Text).IsOk());
    }

    /** Writes an asset file at RelativePath of Type with Id and Data */
    void WriteAsset(FStringView RelativePath, FStringView Type, const FAssetId& Id, FStringView Data = "bytes") const
    {
        FAssetMeta Meta;
        Meta.Id = Id;
        Meta.Type = FString(Type);
        WriteFile(RelativePath, LAssetFileLibrary::MakeText(Meta, Data));
    }

private: // Variables
    /** The directory */
    FString Path;
};

// A glTF model a test writes: corner data in a .bin file, the rest as JSON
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

    /** Adds Numbers, four bones to a corner, and returns their accessor */
    int32 AddJoints(std::initializer_list<uint16> Numbers)
    {
        return Add(TArrayView<const uint8>(reinterpret_cast<const uint8*>(Numbers.begin()),
                       static_cast<int32>(Numbers.size() * sizeof(uint16))),
            5123, static_cast<int32>(Numbers.size()) / 4, "VEC4");
    }

    /** Adds Values, 16 to a matrix, column by column, and returns their accessor */
    int32 AddMatrices(std::initializer_list<float> Values)
    {
        return Add(TArrayView<const uint8>(reinterpret_cast<const uint8*>(Values.begin()),
                       static_cast<int32>(Values.size() * sizeof(float))),
            5126, static_cast<int32>(Values.size()) / 16, "MAT4");
    }

    /** Writes Name.gltf and Name.bin into Directory and returns the .gltf path */
    FString Save(FStringView Directory, FStringView Name, FStringView Json) const
    {
        const FString Binary = FString::Format("{}.bin", Name);
        REQUIRE(LFileSystemLibrary::WriteBinaryFile(LPathLibrary::Combine(Directory, Binary), Bytes).IsOk());
        const FString Text = FString::Format(
            R"({{"asset": {{"version": "2.0"}}, {}, "buffers": [{{"byteLength": {}, "uri": "{}"}}],
              "bufferViews": [{}], "accessors": [{}]}})",
            Json, Bytes.Num(), Binary, FString::Join(Views, ", "), FString::Join(Accessors, ", "));
        const FString Path = LPathLibrary::Combine(Directory, FString::Format("{}.gltf", Name));
        REQUIRE(LFileSystemLibrary::WriteTextFile(Path, Text).IsOk());
        return Path;
    }

private:
    /** Adds Data as a view and an accessor of Count elements of Type */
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
class LMeshImportTestLibrary final
{
public: // Functions
    LMeshImportTestLibrary() = delete;

    /** A one-triangle model with the given corners in glTF meters */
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

    /** A unit square model facing +Z with a normal map */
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
        TResult<FMeshData> Loaded = LGltfFileLibrary::Load(Path);
        REQUIRE(Loaded.IsOk());
        return Loaded.StealValue();
    }

    /** True when each triangle's front faces the way its first corner's normal does */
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

// The types the asset tests read, with copies of scene and prefab types; for tests only
struct FAssetsTestTypes final
{
public: // Functions
    /** The types, made on the first call and kept until the tests end */
    [[nodiscard]] static const MAssetTypeRegistry& Get()
    {
        static const TUniquePtr<MAssetTypeRegistry> AssetTypes = Make();
        return *AssetTypes;
    }

public: // Variables
    /** A scene */
    static constexpr FName Scene = FName("Scene");

    /** A prefab */
    static constexpr FName Prefab = FName("Prefab");

private:
    /** Registers the types */
    [[nodiscard]] static TUniquePtr<MAssetTypeRegistry> Make()
    {
        TUniquePtr<MAssetTypeRegistry> AssetTypes = MakeUnique<MAssetTypeRegistry>();
        FAssetsAssetTypes::Register(*AssetTypes);
        FAssetTypeDesc SceneDesc;
        SceneDesc.Name = Scene;
        AssetTypes->Register(SceneDesc);
        FAssetTypeDesc PrefabDesc;
        PrefabDesc.Name = Prefab;
        AssetTypes->Register(PrefabDesc);
        return AssetTypes;
    }
};
