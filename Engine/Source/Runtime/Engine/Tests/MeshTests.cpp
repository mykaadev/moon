#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Math/FLinearColor.h"
#include "Misc/FGuid.h"
#include "Rendering/Library/FGltfFile.h"

#include <doctest/doctest.h>

// One triangle with the corners (0, 0, 1), (1, 0, 0) and (0, 1, 0) in glTF's meters, and a
// material: orange, half metal, rough, glowing faintly
static constexpr FStringView TriangleModel = R"({
  "asset": {"version": "2.0"},
  "scene": 0,
  "scenes": [{"nodes": [0]}],
  "nodes": [{"mesh": 0, "translation": [0, 2, 0]}],
  "meshes": [{"primitives": [{"attributes": {"POSITION": 0}, "indices": 1, "material": 0}]}],
  "materials": [{"pbrMetallicRoughness": {"baseColorFactor": [1, 0.5, 0, 1], "metallicFactor": 0.5, "roughnessFactor": 0.75}, "emissiveFactor": [0.01, 0, 0]}],
  "buffers": [{"byteLength": 44, "uri": "data:application/octet-stream;base64,AAAAAAAAAAAAAIA/AACAPwAAAAAAAAAAAAAAAAAAgD8AAAAAAAABAAIAAAA="}],
  "bufferViews": [{"buffer": 0, "byteOffset": 0, "byteLength": 36}, {"buffer": 0, "byteOffset": 36, "byteLength": 6}],
  "accessors": [
    {"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3", "min": [0, 0, 0], "max": [1, 1, 1]},
    {"bufferView": 1, "componentType": 5123, "count": 3, "type": "SCALAR"}
  ]
})";

TEST_CASE("A glTF model loads in the engine's axes and centimeters, with its material")
{
    const FString Path = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}.gltf", FGuid::NewGuid()));
    REQUIRE(FFileSystem::WriteTextFile(Path, TriangleModel).IsOk());
    const TResult<FMeshData> Loaded = FGltfFile::Load(Path);
    (void)FFileSystem::DeleteFile(Path);
    REQUIRE(Loaded.IsOk());
    const FMeshData& Mesh = Loaded.GetValue();
    REQUIRE(Mesh.Vertices.Num() == 3);
    REQUIRE(Mesh.Indices.Num() == 3);
    REQUIRE(Mesh.Sections.Num() == 1);

    // glTF's +Z is forward (+X), its +X is left (-Y), its +Y is up (+Z); the node lifts it 2 m
    CHECK(Mesh.Vertices[0].Position.Equals({100.0f, 0.0f, 200.0f}));
    CHECK(Mesh.Vertices[1].Position.Equals({0.0f, -100.0f, 200.0f}));
    CHECK(Mesh.Vertices[2].Position.Equals({0.0f, 0.0f, 300.0f}));
    CHECK(Mesh.BoundsMin.Equals({0.0f, -100.0f, 200.0f}));
    CHECK(Mesh.BoundsMax.Equals({100.0f, 0.0f, 300.0f}));

    // Without normals, the corners take the triangle's facing, the same for each
    CHECK(Mesh.Vertices[0].Normal.Equals(Mesh.Vertices[1].Normal));
    CHECK(Mesh.Vertices[0].Normal.Length() == doctest::Approx(1.0f));

    const FMeshMaterial& Material = Mesh.Materials[Mesh.Sections[0].Material];
    CHECK(Material.BaseColor.G == doctest::Approx(0.5f));
    CHECK(Material.Metallic == doctest::Approx(0.5f));
    CHECK(Material.Roughness == doctest::Approx(0.75f));
    CHECK(Material.Emissive.R == doctest::Approx(6.83f));
    CHECK(Material.BaseColorImage == -1);
}

TEST_CASE("A model that is not glTF is an error")
{
    const FString Path = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}.gltf", FGuid::NewGuid()));
    REQUIRE(FFileSystem::WriteTextFile(Path, "not a model").IsOk());
    CHECK(FGltfFile::Load(Path).IsError());
    (void)FFileSystem::DeleteFile(Path);
    CHECK(FGltfFile::Load(FPath::Combine(FFileSystem::GetTempDirectory(), "EngineTests-missing.gltf")).IsError());
}

TEST_CASE("Display colors become linear light")
{
    CHECK(FLinearColor::FromColor(FColor::White()).R == doctest::Approx(1.0f));
    CHECK(FLinearColor::FromColor(FColor::Black()).G == doctest::Approx(0.0f));
    CHECK(FLinearColor::FromColor(FColor{128, 128, 128, 255}).B == doctest::Approx(0.2158f).epsilon(0.001));
    CHECK((FLinearColor::FromColor(FColor::White()) * 1000.0f).R == doctest::Approx(1000.0f));
}
