#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "AssetsTestHelpers.h"

TEST_CASE("A material keeps each image with its scale and strength, its cutoff, both sides and its cells")
{
    const MTemporaryDirectory Directory;
    MGltfTestModel Model;
    const int32 Positions = Model.AddFloats({1, 0, 0, 0, 1, 0, 0, 0, 1}, 3);
    const int32 Coordinates = Model.AddFloats({0, 0, 1, 0, 0, 1}, 2);
    const FString Path = Model.Save(Directory.GetPath(), "Crate",
        FString::Format(R"("scene": 0, "scenes": [{{"nodes": [0, 1, 2]}}],
        "nodes": [{{"mesh": 0}}, {{"mesh": 1}}, {{"mesh": 2}}],
        "images": [{{"uri": "A.png"}}, {{"uri": "B.png"}}, {{"uri": "C.png"}}, {{"uri": "D.png"}}, {{"uri": "E.png"}}],
        "textures": [{{"source": 0}}, {{"source": 1}}, {{"source": 2}}, {{"source": 3}}, {{"source": 4}}],
        "materials": [
            {{"name": "Crate", "pbrMetallicRoughness": {{"baseColorTexture": {{"index": 0}},
              "metallicRoughnessTexture": {{"index": 1}}}},
              "normalTexture": {{"index": 2, "scale": 0.5}}, "occlusionTexture": {{"index": 1, "strength": 0.25}},
              "emissiveTexture": {{"index": 3}},
              "alphaMode": "MASK", "alphaCutoff": 0.3, "doubleSided": true, "extras": {{"Cells": [4, 2], "WindBend": 2.5 , "WindFlutter":1, "ClothHeld": true,
              "WindHeldAt": "Top"}}}},
            {{"name": "Glass", "alphaMode": "BLEND", "extras": {{"Cells": [0, 2], "WindBend": "much"}}}},
            {{"name": "Lacquer", "pbrMetallicRoughness": {{"baseColorTexture": {{"index": 4, "texCoord": 1,
              "extensions": {{"KHR_texture_transform": {{"scale": [2, 2]}}}}}}}},
              "extensions": {{"KHR_materials_clearcoat": {{"clearcoatFactor": 1}}}},
              "extras": {{"Note": "Cells", "Quote": "a \"Cells\": [5, 5]", "Parts": {{"Cells": [3, 3]}},
              "Cells" : [2, 1]}}}}],
        "meshes": [{{"primitives": [{{"attributes": {{"POSITION": {}, "TEXCOORD_0": {}}}, "material": 0}}]}},
                   {{"primitives": [{{"attributes": {{"POSITION": {}, "TEXCOORD_0": {}}}, "material": 1}}]}},
                   {{"primitives": [{{"attributes": {{"POSITION": {}, "TEXCOORD_0": {}}}, "material": 2}}]}}])",
            Positions, Coordinates, Positions, Coordinates, Positions, Coordinates));
    const FMeshData Mesh = LMeshImportTestLibrary::Load(Path);

    // Images are numbered as first used, once for each color space
    const FMeshMaterial& Crate = Mesh.Materials[0];
    CHECK(Crate.BaseColorImage == 0);
    CHECK(Crate.MetalRoughImage == 1);
    CHECK(Crate.NormalImage == 2);
    CHECK(Crate.NormalScale == doctest::Approx(0.5f));
    CHECK(Crate.OcclusionImage == 1);
    CHECK(Crate.OcclusionStrength == doctest::Approx(0.25f));
    CHECK(Crate.EmissiveImage == 3);
    CHECK(Crate.AlphaCutoff == doctest::Approx(0.3f));
    CHECK(Crate.Sides == EMaterialSides::Both);
    CHECK(Crate.CellColumns == 4);
    CHECK(Crate.CellRows == 2);
    CHECK(Crate.Wind.Bend == doctest::Approx(2.5f));
    CHECK(Crate.Wind.Swings == FWindSway().Swings);
    CHECK(Crate.Wind.Flutter == doctest::Approx(1.0f));
    CHECK(Crate.Wind.HeldAt == EWindHold::Top);
    CHECK(Crate.bClothHeld);

    // A normal map means every corner gets a tangent
    CHECK(Mesh.Tangents.Num() == Mesh.Vertices.Num());

    // An alpha that comes from an image draws cut out at half, and cells that make no sense are left out
    const FMeshMaterial& Glass = Mesh.Materials[1];
    CHECK(Glass.AlphaCutoff == doctest::Approx(0.5f));
    CHECK(Glass.CellColumns == 1);
    CHECK(Glass.CellRows == 1);
    CHECK_FALSE(Glass.Wind.Sways());
    CHECK_FALSE(Glass.bClothHeld);
    CHECK(Mesh.Materials[2].BaseColorImage == 4);

    // Only the extras' own key counts, not the same text in a string or a nested object
    CHECK(Mesh.Materials[2].CellColumns == 2);
    CHECK(Mesh.Materials[2].CellRows == 1);

    const TArray<FString>& Warnings = Mesh.Warnings;
    CHECK(Warnings.ContainsByPredicate(
        [](const FString& Warning)
    { return Warning.Contains("'Glass' takes its alpha from an image"); }));
    CHECK(Warnings.ContainsByPredicate([](const FString& Warning)
    { return Warning.Contains("'Glass' has Cells"); }));
    CHECK(Warnings.ContainsByPredicate([](const FString& Warning)
    { return Warning.Contains("'Glass' has a WindBend"); }));
    CHECK(Warnings.Contains(FString("Material feature ignored: second texture coordinates.")));
    CHECK(Warnings.Contains(FString("Material feature ignored: texture transforms.")));
    CHECK(Warnings.Contains(FString("Material feature ignored: clearcoat.")));
    CHECK(Warnings.Num() == 6);
}

TEST_CASE("Made tangents match the ones a modeling tool exports, within a thousandth")
{
    // A smooth sphere with a normal map, exported with its tangents, and again without them
    static constexpr uint8 WithTangents[] = {
#embed "Data/Pebble.glb"
    };
    static constexpr uint8 WithoutTangents[] = {
#embed "Data/PebbleNoTangents.glb"
    };
    const MTemporaryDirectory Directory;
    const FString Exported = LPathLibrary::Combine(Directory.GetPath(), "Pebble.glb");
    const FString Made = LPathLibrary::Combine(Directory.GetPath(), "PebbleNoTangents.glb");
    REQUIRE(LFileSystemLibrary::WriteBinaryFile(Exported, WithTangents).IsOk());
    REQUIRE(LFileSystemLibrary::WriteBinaryFile(Made, WithoutTangents).IsOk());
    const FMeshData FromFile = LMeshImportTestLibrary::Load(Exported);
    const FMeshData FromMikk = LMeshImportTestLibrary::Load(Made);
    CHECK(FromFile.Warnings.IsEmpty());
    CHECK(FromMikk.Warnings.IsEmpty());
    REQUIRE(FromFile.Tangents.Num() == FromFile.Vertices.Num());
    REQUIRE(FromMikk.Tangents.Num() == FromFile.Tangents.Num());
    int32 Different = 0;
    for (int32 Index = 0; Index < FromFile.Tangents.Num(); ++Index)
    {
        const bool bSame = FromFile.Tangents[Index].Direction.Equals(FromMikk.Tangents[Index].Direction, 1.0e-3f)
            && FromFile.Tangents[Index].Sign == FromMikk.Tangents[Index].Sign;
        Different += bSame ? 0 : 1;
    }
    CHECK(Different == 0);
}

TEST_CASE("Meshes.Softness")
{
    // A tree bends as one, and only its leaves flutter
    FMeshData Tree;
    Tree.Materials.SetNum(2);
    Tree.Materials[0].Sides = EMaterialSides::Front;
    Tree.Materials[1].Sides = EMaterialSides::Alike;
    Tree.Materials[1].Wind.Bend = 7.0f;
    LMeshesLibrary::SetSoftness(Tree, FWindSway());
    CHECK(Tree.Materials[1].Wind.Bend == 7.0f);
    FWindSway Soft;
    Soft.Bend = 2.0f;
    Soft.Flutter = 1.5f;
    LMeshesLibrary::SetSoftness(Tree, Soft);
    CHECK(Tree.Materials[0].Wind.Bend == 2.0f);
    CHECK(Tree.Materials[1].Wind.Bend == 2.0f);
    CHECK(Tree.Materials[0].Wind.Flutter == 0.0f);
    CHECK(Tree.Materials[1].Wind.Flutter == 1.5f);
}
