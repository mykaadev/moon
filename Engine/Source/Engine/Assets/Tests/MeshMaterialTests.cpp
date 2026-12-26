#include "Assets/Images/Libraries/LImageFileLibrary.h"
#include "Assets/Meshes/Libraries/LGltfFileLibrary.h"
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
    CHECK(Crate.bDoubleSided);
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

TEST_CASE("Tangents come from the file, or are made along +U when a material has a normal map")
{
    // glTF's +X and +Y map to the engine's -Y and +Z, so the tangent sign is -1
    for (const bool bTangent : {true, false})
    {
        const MTemporaryDirectory Directory;
        const FString Path = LMeshImportTestLibrary::SaveSquare(Directory, R"({"name": "Square", "mesh": 0})", bTangent);
        const FMeshData Mesh = LMeshImportTestLibrary::Load(Path);
        const TArray<FString>& Warnings = Mesh.Warnings;
        CHECK(Warnings.IsEmpty());
        REQUIRE(Mesh.Tangents.Num() == Mesh.Vertices.Num());
        CHECK(Mesh.Materials[0].NormalImage == 0);
        for (const FMeshTangent& Tangent : Mesh.Tangents)
        {
            CHECK(Tangent.Direction.Equals(FVector(0.0f, -1.0f, 0.0f), 0.001f));
            CHECK(Tangent.Sign == -1.0f);
        }
        CHECK(LMeshImportTestLibrary::FacesItsNormals(Mesh));
    }

    // A mirrored node mirrors the tangent and turns its sign around
    for (const bool bTangent : {true, false})
    {
        const MTemporaryDirectory Directory;
        const FString Path =
            LMeshImportTestLibrary::SaveSquare(Directory, R"({"name": "Square", "mesh": 0, "scale": [-1, 1, 1]})", bTangent);
        const FMeshData Mesh = LMeshImportTestLibrary::Load(Path);
        REQUIRE(Mesh.Tangents.Num() == Mesh.Vertices.Num());
        for (const FMeshTangent& Tangent : Mesh.Tangents)
        {
            CHECK(Tangent.Direction.Equals(FVector(0.0f, 1.0f, 0.0f), 0.001f));
            CHECK(Tangent.Sign == 1.0f);
        }
    }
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

TEST_CASE("Images in a model are PNG or JPEG, decoded with all their sizes once for each color space they are used in")
{
    // A model with a JPEG base color and a missing normal map
    static constexpr uint8 Orange[] = {
#embed "Data/Orange.jpg"
    };
    const MTemporaryDirectory Directory;
    REQUIRE(LFileSystemLibrary::WriteBinaryFile(LPathLibrary::Combine(Directory.GetPath(), "Orange.jpg"), Orange).IsOk());
    MGltfTestModel Model;
    const int32 Positions = Model.AddFloats({1, 0, 0, 0, 1, 0, 0, 0, 1}, 3);
    const int32 Coordinates = Model.AddFloats({0, 0, 1, 0, 0, 1}, 2);
    const FString Path = Model.Save(Directory.GetPath(), "Painted",
        FString::Format(R"("scene": 0, "scenes": [{{"nodes": [0]}}], "nodes": [{{"mesh": 0}}],
        "images": [{{"uri": "Orange.jpg"}}, {{"uri": "Bumps.png"}}], "textures": [{{"source": 0}}, {{"source": 1}}],
        "materials": [{{"pbrMetallicRoughness": {{"baseColorTexture": {{"index": 0}}}},
        "occlusionTexture": {{"index": 0}}, "normalTexture": {{"index": 1}}}}],
        "meshes": [{{"primitives": [{{"attributes": {{"POSITION": {}, "TEXCOORD_0": {}}}, "material": 0}}]}}])",
            Positions, Coordinates));
    const FMeshData Mesh = LMeshImportTestLibrary::Load(Path);
    const TArray<FString>& Warnings = Mesh.Warnings;
    CHECK(Warnings.IsEmpty());
    CHECK(Mesh.Materials[0].BaseColorImage == 0);
    CHECK(Mesh.Materials[0].NormalImage == 1);
    CHECK(Mesh.Materials[0].OcclusionImage == 2);
    REQUIRE(Mesh.Images.Num() == 3);
    CHECK(Mesh.Images[0].bSrgb);
    CHECK_FALSE(Mesh.Images[2].bSrgb);
    CHECK(Mesh.Images[2].FileImage == Mesh.Images[0].FileImage);
    TArray<FString> ImageWarnings;
    const TResult<TArray<FImage>> Images = LGltfFileLibrary::LoadImages(Path, Mesh.Images, ImageWarnings);
    REQUIRE(Images.IsOk());
    REQUIRE(ImageWarnings.Num() == 1);
    CHECK(ImageWarnings[0].Contains("Bumps.png"));
    REQUIRE(Images->Num() == 3);
    const FImage& Color = Images.GetValue()[0];
    CHECK(Color.Width == 8);
    CHECK(Color.Height == 8);
    CHECK(Color.bSrgb);
    CHECK(Color.MipCount == 4);
    CHECK(LMathLibrary::Abs(static_cast<int32>(Color.Pixels[0]) - 240) <= 3);
    CHECK(LMathLibrary::Abs(static_cast<int32>(Color.Pixels[1]) - 120) <= 3);
    CHECK(LMathLibrary::Abs(static_cast<int32>(Color.Pixels[2]) - 16) <= 3);
    CHECK(Images.GetValue()[1].Pixels.IsEmpty());

    // The occlusion is the same picture, kept linear: its sizes average the stored values
    const FImage& Occlusion = Images.GetValue()[2];
    CHECK_FALSE(Occlusion.bSrgb);
    CHECK(Occlusion.MipCount == 4);
    CHECK(Occlusion.Pixels[0] == Color.Pixels[0]);

    // The same bytes decode on their own
    const TResult<FImage> Decoded = LImageFileLibrary::Decode(Orange, "Orange.jpg");
    REQUIRE(Decoded.IsOk());
    CHECK(Decoded->Width == 8);
    CHECK(Decoded->Pixels.Num() == 8 * 8 * 4);
}

TEST_CASE("A see-through material whose alpha is even is glass")
{
    const MTemporaryDirectory Directory;
    MGltfTestModel Model;
    const int32 Positions = Model.AddFloats({1, 0, 0, 0, 1, 0, 0, 0, 1}, 3);
    const FString Path = Model.Save(Directory.GetPath(), "Window",
        FString::Format(R"("scene": 0, "scenes": [{{"nodes": [0]}}], "nodes": [{{"mesh": 0}}],
        "materials": [{{"alphaMode": "BLEND", "pbrMetallicRoughness": {{"baseColorFactor": [1, 1, 1, 0.2]}}}}],
        "meshes": [{{"primitives": [{{"attributes": {{"POSITION": {}}}, "material": 0}}]}}])", Positions));
    const FMeshData Mesh = LMeshImportTestLibrary::Load(Path);
    CHECK(Mesh.Materials[0].Kind == EMaterialKind::Glass);
    CHECK(Mesh.Materials[0].BaseColor.A == doctest::Approx(0.2f));
    CHECK(Mesh.Materials[0].AlphaCutoff == 0.0f);
}

TEST_CASE(
    "A cut-out's base color image keeps the cutoff its alpha is cut at, so one picture used both ways is two images")
{
    // A half see-through cut-out cut at a quarter and glowing, plus a see-through material
    const MTemporaryDirectory Directory;
    MGltfTestModel Model;
    const int32 Positions = Model.AddFloats({1, 0, 0, 0, 1, 0, 0, 0, 1}, 3);
    const int32 Coordinates = Model.AddFloats({0, 0, 1, 0, 0, 1}, 2);
    const FString Path = Model.Save(Directory.GetPath(), "Leaves",
        FString::Format(R"("scene": 0, "scenes": [{{"nodes": [0]}}], "nodes": [{{"mesh": 0}}],
        "images": [{{"uri": "Leaf.png"}}], "textures": [{{"source": 0}}],
        "materials": [{{"alphaMode": "MASK", "alphaCutoff": 0.25,
        "pbrMetallicRoughness": {{"baseColorFactor": [1, 1, 1, 0.5], "baseColorTexture": {{"index": 0}}}},
        "emissiveTexture": {{"index": 0}}}},
            {{"alphaMode": "BLEND", "pbrMetallicRoughness": {{"baseColorTexture": {{"index": 0}}}}}}],
        "meshes": [{{"primitives": [{{"attributes": {{"POSITION": {}, "TEXCOORD_0": {}}}, "material": 0}},
        {{"attributes": {{"POSITION": {}, "TEXCOORD_0": {}}}, "material": 1}}]}}])",
            Positions, Coordinates, Positions, Coordinates));
    const FMeshData Mesh = LMeshImportTestLibrary::Load(Path);
    REQUIRE(Mesh.Materials.Num() >= 2);

    // The image is cut at the cutoff; the glow is a second, uncut image
    const FMeshMaterial& Leaf = Mesh.Materials[0];
    REQUIRE(Mesh.Images.IsValidIndex(Leaf.BaseColorImage));
    REQUIRE(Mesh.Images.IsValidIndex(Leaf.EmissiveImage));
    CHECK(Mesh.Images[Leaf.BaseColorImage].Cutoff == doctest::Approx(0.5f));
    CHECK(Mesh.Images[Leaf.EmissiveImage].Cutoff == 0.0f);
    CHECK(Leaf.EmissiveImage != Leaf.BaseColorImage);
    CHECK(Mesh.Images[Leaf.EmissiveImage].FileImage == Mesh.Images[Leaf.BaseColorImage].FileImage);

    // Alpha from an image is cut at half, with the same image as the cut-out
    const FMeshMaterial& Glass = Mesh.Materials[1];
    CHECK(Glass.AlphaCutoff == doctest::Approx(0.5f));
    CHECK(Glass.BaseColorImage == Leaf.BaseColorImage);
    CHECK(Mesh.Images.Num() == 2);
}
