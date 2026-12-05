#pragma once

#include "CoreMinimal.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"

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
    ~MTemporaryDirectory()
    {
        (void)FFileSystem::DeleteDirectoryRecursively(Path);
    }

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
        return Add(TArrayView<const uint8>(reinterpret_cast<const uint8*>(Values.begin()), static_cast<int32>(Values.size() * sizeof(float))), 5126, Count, Types[Components - 1]);
    }

    /** Adds Indices, three to a triangle, and returns their accessor */
    int32 AddIndices(std::initializer_list<uint16> Indices)
    {
        return Add(TArrayView<const uint8>(reinterpret_cast<const uint8*>(Indices.begin()), static_cast<int32>(Indices.size() * sizeof(uint16))), 5123, static_cast<int32>(Indices.size()), "SCALAR");
    }

    /** Writes Name.gltf and Name.bin into Directory, with Json between the asset's version and the data, and returns the .gltf's path */
    FString Save(FStringView Directory, FStringView Name, FStringView Json) const
    {
        const FString Binary = FString::Format("{}.bin", Name);
        REQUIRE(FFileSystem::WriteBinaryFile(FPath::Combine(Directory, Binary), Bytes).IsOk());
        const FString Text = FString::Format(R"({{"asset": {{"version": "2.0"}}, {}, "buffers": [{{"byteLength": {}, "uri": "{}"}}], "bufferViews": [{}], "accessors": [{}]}})",
            Json, Bytes.Num(), Binary, FString::Join(Views, ", "), FString::Join(Accessors, ", "));
        const FString Path = FPath::Combine(Directory, FString::Format("{}.gltf", Name));
        REQUIRE(FFileSystem::WriteTextFile(Path, Text).IsOk());
        return Path;
    }

private:
    /** Adds Data as a view and an accessor of Count elements of Type, made of components of the kind Component */
    int32 Add(TArrayView<const uint8> Data, int32 Component, int32 Count, FStringView Type)
    {
        while (Bytes.Num() % 4 != 0)
        {
            Bytes.Add(0);
        }
        Views.Add(FString::Format(R"({{"buffer": 0, "byteOffset": {}, "byteLength": {}}})", Bytes.Num(), Data.Num()));
        Accessors.Add(FString::Format(R"({{"bufferView": {}, "componentType": {}, "count": {}, "type": "{}"}})", Views.Num() - 1, Component, Count, Type));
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
