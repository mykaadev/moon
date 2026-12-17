#include "AssetsTestHelpers.h"
#include "Meshes/Library/FGltfFile.h"
#include "Meshes/Library/FMeshes.h"

TEST_CASE("A glTF model loads in the engine's axes and centimeters, with its material")
{
    // One triangle with the corners (0, 0, 1), (1, 0, 0) and (0, 1, 0), lifted 2 m;
    // orange, half metal, rough, glowing faintly
    const MTemporaryDirectory Directory;
    MGltfTestModel Model;
    const int32 Positions = Model.AddFloats({0, 0, 1, 1, 0, 0, 0, 1, 0}, 3);
    const int32 Indices = Model.AddIndices({0, 1, 2});
    const FString Path = Model.Save(Directory.GetPath(), "Orange",
        FString::Format(R"("scene": 0, "scenes": [{{"nodes": [0]}}],
        "nodes": [{{"mesh": 0, "translation": [0, 2, 0]}}],
        "meshes": [{{"primitives": [{{"attributes": {{"POSITION": {}}}, "indices": {}, "material": 0}}]}}],
        "materials": [{{"pbrMetallicRoughness": {{"baseColorFactor": [1, 0.5, 0, 1], "metallicFactor": 0.5,
        "roughnessFactor": 0.75}}, "emissiveFactor": [0.01, 0, 0]}}])",
            Positions, Indices));
    const FMeshData Mesh = FMeshImportTest::Load(Path);
    const TArray<FString>& Warnings = Mesh.Warnings;
    CHECK(Warnings.IsEmpty());
    REQUIRE(Mesh.Vertices.Num() == 3);
    REQUIRE(Mesh.Indices.Num() == 3);
    REQUIRE(Mesh.Sections.Num() == 1);

    // glTF's +Z is forward (+X), its +X is left (-Y), its +Y is up (+Z)
    CHECK(Mesh.Vertices[0].Position.Equals(FVector(100.0f, 0.0f, 200.0f)));
    CHECK(Mesh.Vertices[1].Position.Equals(FVector(0.0f, -100.0f, 200.0f)));
    CHECK(Mesh.Vertices[2].Position.Equals(FVector(0.0f, 0.0f, 300.0f)));
    CHECK(Mesh.BoundsMin.Equals(FVector(0.0f, -100.0f, 200.0f)));
    CHECK(Mesh.BoundsMax.Equals(FVector(100.0f, 0.0f, 300.0f)));

    // Without normals, the corners take the triangle's facing, the same for each
    CHECK(Mesh.Vertices[0].Normal.Equals(Mesh.Vertices[1].Normal));
    CHECK(Mesh.Vertices[0].Normal.Length() == doctest::Approx(1.0f));
    CHECK(FMeshImportTest::FacesItsNormals(Mesh));

    // No normal map, so no tangents
    CHECK(Mesh.Tangents.IsEmpty());
    const FMeshMaterial& Material = Mesh.Materials[Mesh.Sections[0].Material];
    CHECK(Material.BaseColor.G == doctest::Approx(0.5f));
    CHECK(Material.Metallic == doctest::Approx(0.5f));
    CHECK(Material.Roughness == doctest::Approx(0.75f));
    CHECK(Material.Emissive.R == doctest::Approx(6.83f));
    CHECK(Material.BaseColorImage == -1);
    CHECK(Material.NormalImage == -1);

    // glTF's defaults: drawn whole, the back hidden, one cell
    CHECK(Material.AlphaCutoff == 0.0f);
    CHECK_FALSE(Material.bDoubleSided);
    CHECK(Material.CellColumns == 1);
    CHECK(Material.CellRows == 1);
}

TEST_CASE("A model made in centimeters comes in at the right size with a scale, its nodes too")
{
    const MTemporaryDirectory Directory;
    const FString Path = FMeshImportTest::SaveTriangle(Directory, R"({"name": "Hook", "translation": [0, 200, 0], "mesh": 0})");
    const TResult<FMeshData> Plain = FGltfFile::Load(Path);
    const TResult<FMeshData> Scaled = FGltfFile::Load(Path, 0.01f);
    REQUIRE(Plain.IsOk());
    REQUIRE(Scaled.IsOk());
    CHECK(Scaled->BoundsMin.Equals(Plain->BoundsMin * 0.01f, 0.01f));
    CHECK(Scaled->BoundsMax.Equals(Plain->BoundsMax * 0.01f, 0.01f));
    CHECK(FMeshes::GetNodeTransform(*Scaled, 0).Location.Equals(FVector(0.0f, 0.0f, 200.0f), 0.01f));
    CHECK(FMeshes::GetNodeTransform(*Scaled, 0).Scale.Equals(FVector(1.0f, 1.0f, 1.0f), 0.001f));
    CHECK(Scaled->Vertices[0].Normal.Equals(Plain->Vertices[0].Normal));
}

TEST_CASE("A model that is not glTF is an error")
{
    const MTemporaryDirectory Directory;
    Directory.WriteFile("Broken.gltf", "not a model");
    TArray<FString> Warnings;
    CHECK(FGltfFile::Load(FPath::Combine(Directory.GetPath(), "Broken.gltf")).IsError());
    CHECK(FGltfFile::Load(FPath::Combine(Directory.GetPath(), "Missing.gltf")).IsError());
    CHECK(FGltfFile::LoadImages(FPath::Combine(Directory.GetPath(), "Missing.gltf"), {}, Warnings).IsError());
}

TEST_CASE("The tree of nodes is kept, with sockets, and places nodes as their parents do")
{
    // A body 1 m up, turned a quarter about glTF's up; a wheel 0.5 m along its glTF +Z; a hitch with no mesh 1 m along
    // its glTF -X
    const MTemporaryDirectory Directory;
    const FString Path = FMeshImportTest::SaveTriangle(Directory,
        R"({"name": "Body", "translation": [0, 1, 0], "rotation": [0, 0.7071068, 0, 0.7071068], "children": [1, 2]},
        {"name": "Wheel_FL", "mesh": 0, "translation": [0, 0, 0.5]},
        {"name": "Hitch", "translation": [-1, 0, 0]})");
    const FMeshData Mesh = FMeshImportTest::Load(Path);
    const TArray<FString>& Warnings = Mesh.Warnings;
    CHECK(Warnings.IsEmpty());
    REQUIRE(Mesh.Nodes.Num() == 3);
    CHECK(Mesh.Nodes[0].Name == "Body");
    CHECK(Mesh.Nodes[0].Parent == -1);
    CHECK(Mesh.Nodes[1].Parent == 0);
    CHECK(Mesh.Nodes[2].Parent == 0);
    CHECK_FALSE(Mesh.Nodes[0].bSocket);
    CHECK_FALSE(Mesh.Nodes[1].bSocket);
    CHECK(Mesh.Nodes[2].bSocket);
    CHECK(FMeshes::FindNode(Mesh, "Hitch") == 2);
    CHECK(FMeshes::FindNode(Mesh, "Nothing") == -1);

    // The turn takes glTF's +Z to its +X, the engine's -Y; and its -X to its +Z, the engine's +X
    const FTransform Wheel = FMeshes::GetNodeTransform(Mesh, 1);
    CHECK(Wheel.Location.Equals(FVector(0.0f, -50.0f, 100.0f), 0.01f));
    const FTransform Hitch = FMeshes::GetNodeTransform(Mesh, 2);
    CHECK(Hitch.Location.Equals(FVector(100.0f, 0.0f, 100.0f), 0.01f));
    CHECK(Hitch.Rotation.RotateVector(FVector::Forward()).Equals(FVector(0.0f, -1.0f, 0.0f), 0.001f));

    // The wheel's triangle is placed by both nodes: its glTF (0, 0, 1) goes to glTF's (1.5, 1, 0)
    CHECK(Mesh.Vertices[2].Position.Equals(FVector(0.0f, -150.0f, 100.0f), 0.01f));
}

TEST_CASE("Point and spot lights in a model are kept in centimeters and degrees at their nodes; a directional light, "
          "and one under a level of detail, are warned about")
{
    // A body 1 m up; a spot 0.5 m along its glTF +Z, turned to shine down; a lamp 1 m along glTF +X; a sun; a lamp
    // under a level of detail
    const MTemporaryDirectory Directory;
    MGltfTestModel Model;
    const int32 Positions = Model.AddFloats({1, 0, 0, 0, 1, 0, 0, 0, 1}, 3);
    const FString Path = Model.Save(Directory.GetPath(), "Lamps",
        FString::Format(R"("scene": 0, "scenes": [{{"nodes": [0]}}],
        "nodes": [{{"name": "Body", "mesh": 0, "translation": [0, 1, 0], "children": [1, 2, 3, 4]}},
            {{"name": "Spot", "translation": [0, 0, 0.5], "rotation": [-0.7071068, 0, 0, 0.7071068],
            "extensions": {{"KHR_lights_punctual": {{"light": 0}}}}}},
            {{"name": "Lamp", "translation": [1, 0, 0], "extensions": {{"KHR_lights_punctual": {{"light": 1}}}}}},
            {{"name": "Sun", "extensions": {{"KHR_lights_punctual": {{"light": 2}}}}}},
            {{"name": "Far_LOD1", "extensions": {{"KHR_lights_punctual": {{"light": 1}}}}}}],
        "extensionsUsed": ["KHR_lights_punctual"],
        "extensions": {{"KHR_lights_punctual": {{"lights": [
            {{"type": "spot", "color": [1, 0.5, 0.25], "intensity": 2000, "range": 5,
            "spot": {{"innerConeAngle": 0.17453293, "outerConeAngle": 0.52359878}}}},
            {{"type": "point", "intensity": 100}},
            {{"type": "directional", "intensity": 3}}]}}}},
        "meshes": [{{"primitives": [{{"attributes": {{"POSITION": {}}}}}]}}])",
            Positions));
    const FMeshData Mesh = FMeshImportTest::Load(Path);
    REQUIRE(Mesh.Lights.Num() == 2);

    // glTF's down is the engine's down; its +Z the engine's +X, and its +X the engine's -Y
    const FMeshLight& Spot = Mesh.Lights[0];
    CHECK(Mesh.Nodes[1].bSocket);
    CHECK(Spot.Position.Equals(FVector(50.0f, 0.0f, 100.0f), 0.01f));
    CHECK(Spot.Direction.Equals(FVector(0.0f, 0.0f, -1.0f), 0.001f));
    CHECK(Spot.Color.G == doctest::Approx(0.5f));
    CHECK(Spot.Intensity == doctest::Approx(2000.0f));
    CHECK(Spot.Range == doctest::Approx(500.0f));
    CHECK(Spot.InnerConeAngle == doctest::Approx(10.0f));
    CHECK(Spot.OuterConeAngle == doctest::Approx(30.0f));

    // A light with no range is given none, to end where it falls to 1 lux; a point light shines all around
    const FMeshLight& Lamp = Mesh.Lights[1];
    CHECK(Lamp.Position.Equals(FVector(0.0f, -100.0f, 100.0f), 0.01f));
    CHECK(Lamp.Range == doctest::Approx(0.0f));
    CHECK(Lamp.Intensity == doctest::Approx(100.0f));
    CHECK(Lamp.OuterConeAngle == doctest::Approx(180.0f));

    REQUIRE(Mesh.Warnings.Num() == 2);
    CHECK(Mesh.Warnings[0].Contains("'Sun'"));
    CHECK(Mesh.Warnings[0].Contains("directional light"));
    CHECK(Mesh.Warnings[1].Contains("'Far_LOD1'"));
}

TEST_CASE("Normals turn with the inverse transpose of a node's matrix, and a mirrored node turns its triangles around")
{
    // Stretched twice along glTF's X, the plane x + y + z = 1 becomes x / 2 + y + z = 1, facing (0.5, 1, 1)
    {
        const MTemporaryDirectory Directory;
        const FString Path =
            FMeshImportTest::SaveTriangle(Directory, R"({"name": "Stretched", "mesh": 0, "scale": [2, 1, 1]})");
        const FMeshData Mesh = FMeshImportTest::Load(Path);
        const TArray<FString>& Warnings = Mesh.Warnings;
        CHECK(Warnings.IsEmpty());
        const FVector Expected = FVector(1.0f, -0.5f, 1.0f).GetSafeNormal();
        for (const FMeshVertex& Vertex : Mesh.Vertices)
        {
            CHECK(Vertex.Normal.Equals(Expected, 0.001f));
        }
        CHECK(FMeshImportTest::FacesItsNormals(Mesh));
    }

    // Mirrored along glTF's X: the normal mirrors too, and the triangle still faces it
    {
        const MTemporaryDirectory Directory;
        const FString Path =
            FMeshImportTest::SaveTriangle(Directory, R"({"name": "Mirrored", "mesh": 0, "scale": [-1, 1, 1]})");
        const FMeshData Mesh = FMeshImportTest::Load(Path);
        const TArray<FString>& Warnings = Mesh.Warnings;
        REQUIRE(Warnings.Num() == 1);
        CHECK(Warnings[0].Contains("mirrored"));
        const FVector Expected = FVector(1.0f, 1.0f, 1.0f).GetSafeNormal();
        CHECK(Mesh.Vertices[0].Normal.Equals(Expected, 0.001f));
        CHECK(FMeshImportTest::FacesItsNormals(Mesh));
    }

    // Turned under a node of uneven scale, a node is sheared, which is warned about
    {
        const MTemporaryDirectory Directory;
        const FString Path =
            FMeshImportTest::SaveTriangle(Directory, R"({"name": "Squashed", "scale": [2, 1, 1], "children": [1]},
            {"name": "Turned", "mesh": 0, "rotation": [0, 0, 0.3826834, 0.9238795]})");
        const FMeshData Mesh = FMeshImportTest::Load(Path);
        const TArray<FString>& Warnings = Mesh.Warnings;
        REQUIRE(Warnings.Num() == 1);
        CHECK(Warnings[0].Contains("uneven scale"));
        CHECK(FMeshImportTest::FacesItsNormals(Mesh));
    }
}

TEST_CASE("Triangles with the same level of detail and material share one section; collision and levels of detail come "
          "from node names")
{
    // Two nodes of material 0, one of material 1, a simpler level, and a box for collision
    const MTemporaryDirectory Directory;
    MGltfTestModel Model;
    const int32 Positions = Model.AddFloats({1, 0, 0, 0, 1, 0, 0, 0, 1}, 3);
    const int32 Box = Model.AddFloats({-1, -1, -1, 1, -1, -1, 1, 1, -1, -1, 1, 1}, 3);
    const FString Path = Model.Save(Directory.GetPath(), "Rock",
        FString::Format(R"("scene": 0, "scenes": [{{"nodes": [0, 1, 2, 3, 4]}}],
        "nodes": [{{"name": "Rock_LOD1", "mesh": 0}}, {{"name": "A", "mesh": 0}}, {{"name": "B", "mesh": 1}},
        {{"name": "C", "mesh": 0, "translation": [0, 1, 0]}}, {{"name": "COL_Box_Rock", "mesh": 2,
        "translation": [0, 5, 0]}}],
        "materials": [{{"name": "Stone"}}, {{"name": "Moss"}}],
        "meshes": [{{"primitives": [{{"attributes": {{"POSITION": {}}}, "material": 0}}]}},
        {{"primitives": [{{"attributes": {{"POSITION": {}}}, "material": 1}}]}},
            {{"primitives": [{{"attributes": {{"POSITION": {}}}}}]}}])",
            Positions, Positions, Box));
    const FMeshData Mesh = FMeshImportTest::Load(Path);
    const TArray<FString>& Warnings = Mesh.Warnings;
    CHECK(Warnings.IsEmpty());

    // The full mesh first, by material, then the simpler level; the collision box is not drawn
    REQUIRE(Mesh.Sections.Num() == 3);
    CHECK(Mesh.Sections[0].Lod == 0);
    CHECK(Mesh.Sections[0].Material == 0);
    CHECK(Mesh.Sections[0].IndexCount == 6);
    CHECK(Mesh.Sections[1].Lod == 0);
    CHECK(Mesh.Sections[1].Material == 1);
    CHECK(Mesh.Sections[1].IndexCount == 3);
    CHECK(Mesh.Sections[2].Lod == 1);
    CHECK(Mesh.Sections[2].IndexCount == 3);
    CHECK(Mesh.Vertices.Num() == 12);
    CHECK(Mesh.BvhTriangles.Num() == 3);

    // The full mesh's corners come first, though the simpler level's node comes first in the file
    for (int32 Index = 0; Index < 9; ++Index)
    {
        CHECK(Mesh.Indices[Index] < 9);
    }
    CHECK(Mesh.Indices[9] >= 9);

    // The box's corners, in the node's own space, as engine centimeters
    REQUIRE(Mesh.Collision.Num() == 1);
    CHECK(Mesh.Collision[0].Shape == EMeshCollisionShape::Box);
    CHECK(Mesh.Nodes[Mesh.Collision[0].Node].Name == "COL_Box_Rock");
    CHECK_FALSE(Mesh.Nodes[Mesh.Collision[0].Node].bSocket);
    REQUIRE(Mesh.Collision[0].Points.Num() == 4);
    CHECK(Mesh.Collision[0].Points.Contains(FVector(-100.0f, 100.0f, -100.0f)));
    CHECK(FMeshes::GetNodeTransform(Mesh, Mesh.Collision[0].Node).Location.Equals(FVector(0.0f, 0.0f, 500.0f)));
}

TEST_CASE(
    "Nodes under a node keep its role, names match without regard to case, and a hull's shared corners appear once")
{
    const MTemporaryDirectory Directory;
    MGltfTestModel Model;
    const int32 Positions = Model.AddFloats({1, 0, 0, 0, 1, 0, 0, 0, 1}, 3);
    const int32 Shared = Model.AddFloats({0, 0, 0, 1, 0, 0, 0, 0, 0}, 3);
    const FString Path = Model.Save(Directory.GetPath(), "Rock",
        FString::Format(R"("scene": 0, "scenes": [{{"nodes": [0, 1, 3, 5]}}],
        "nodes": [{{"name": "Rock", "mesh": 0}}, {{"name": "rock_lod1", "children": [2]}}, {{"name": "Piece",
        "mesh": 0}},
            {{"name": "col_box_Rock", "children": [4]}}, {{"name": "Part", "mesh": 1}}, {{"name": "Hand"}}],
        "meshes": [{{"primitives": [{{"attributes": {{"POSITION": {}}}}}]}},
        {{"primitives": [{{"attributes": {{"POSITION": {}}}}}]}}])",
            Positions, Shared));
    const FMeshData Mesh = FMeshImportTest::Load(Path);
    CHECK(Mesh.Warnings.IsEmpty());

    // The piece under the empty level-1 node is level 1, and the part under the collision node is not drawn
    REQUIRE(Mesh.Sections.Num() == 2);
    CHECK(Mesh.Sections[0].Lod == 0);
    CHECK(Mesh.Sections[1].Lod == 1);
    REQUIRE(Mesh.Collision.Num() == 1);
    CHECK(Mesh.Collision[0].Shape == EMeshCollisionShape::Box);
    CHECK(Mesh.Nodes[Mesh.Collision[0].Node].Name == "Part");
    CHECK(Mesh.Collision[0].Points.Num() == 2);

    // Only the empty node without children is a socket
    REQUIRE(Mesh.Nodes.Num() == 6);
    for (int32 Node = 0; Node < 5; ++Node)
    {
        CHECK_FALSE(Mesh.Nodes[Node].bSocket);
    }
    CHECK(Mesh.Nodes[5].bSocket);
}

TEST_CASE("What a model leaves out is warned about, each once")
{
    const MTemporaryDirectory Directory;
    MGltfTestModel Model;
    const int32 Positions = Model.AddFloats({1, 0, 0, 0, 1, 0, 0, 0, 1}, 3);
    const FString Path = Model.Save(Directory.GetPath(), "Odd",
        FString::Format(R"("scene": 0, "scenes": [{{"nodes": [0, 1, 2, 3, 4]}}],
        "nodes": [{{"name": "Body", "mesh": 0}}, {{"name": "Body_LOD2", "mesh": 0}}, {{"name": "COL_Hull_Empty"}},
        {{"name": "Dots", "mesh": 1}}, {{"name": "Again", "mesh": 0}}],
        "images": [{{"name": "Paint", "uri": "data:image/png;base64,AAAA"}}], "textures": [{{"source": 0}}],
        "materials": [{{"pbrMetallicRoughness": {{"baseColorTexture": {{"index": 0}}}}}}],
        "meshes": [{{"primitives": [{{"attributes": {{"POSITION": {}}}, "material": 0}}]}},
        {{"primitives": [{{"attributes": {{"POSITION": {}}}, "mode": 0}}]}}])",
            Positions, Positions));
    const FMeshData Mesh = FMeshImportTest::Load(Path);
    const TArray<FString>& Warnings = Mesh.Warnings;
    CHECK(Warnings.ContainsByPredicate([](const FString& Warning)
    { return Warning.Contains("'Body'") && Warning.Contains("no texture coordinates"); }));
    CHECK(Warnings.ContainsByPredicate([](const FString& Warning)
    { return Warning.Contains("'Again'") && Warning.Contains("no texture coordinates"); }));
    CHECK(Warnings.ContainsByPredicate([](const FString& Warning)
    { return Warning.Contains("'Body_LOD2'") && Warning.Contains("no texture coordinates"); }));
    CHECK(Warnings.ContainsByPredicate([](const FString& Warning)
    { return Warning.Contains("COL_Hull_Empty"); }));
    CHECK(Warnings.ContainsByPredicate(
        [](const FString& Warning)
    { return Warning.Contains("'Dots'") && Warning.Contains("points or lines"); }));
    CHECK(Warnings.ContainsByPredicate([](const FString& Warning)
    { return Warning.Contains("_LOD1"); }));
    CHECK(Warnings.Num() == 6);
    REQUIRE(Mesh.Sections.Num() == 2);

    // _LOD2 moves down to close the gap of the missing _LOD1
    CHECK(Mesh.Sections[1].Lod == 1);

    // The image is left out: it stays empty, and decoding says why
    TArray<FString> ImageWarnings;
    const TResult<TArray<FImage>> Images = FGltfFile::LoadImages(Path, Mesh.Images, ImageWarnings);
    REQUIRE(Images.IsOk());
    REQUIRE(Images->Num() == 1);
    CHECK(Images.GetValue()[0].Pixels.IsEmpty());
    REQUIRE(ImageWarnings.Num() == 1);
    CHECK(ImageWarnings[0].Contains("Paint"));
    CHECK(ImageWarnings[0].Contains("text inside the model"));
}

TEST_CASE("PART_ nodes become parts with sections of their own in their own space; a part's simpler level joins it, "
          "and collision under a part moves with it")
{
    // A body, a mount part holding a bolt and a dish part, the dish's simpler level elsewhere in the tree,
    // and two boxes
    const MTemporaryDirectory Directory;
    MGltfTestModel Model;
    const int32 Positions = Model.AddFloats({1, 0, 0, 0, 1, 0, 0, 0, 1}, 3);
    const int32 Box = Model.AddFloats({-1, -1, -1, 1, -1, -1, 1, 1, -1, -1, 1, 1}, 3);
    const FString Path = Model.Save(Directory.GetPath(), "Antenna",
        FString::Format(R"("scene": 0, "scenes": [{{"nodes": [0, 1, 5, 6]}}],
        "nodes": [{{"name": "Base", "mesh": 0}}, {{"name": "PART_Mount", "mesh": 0, "translation": [0, 1, 0],
        "children": [2, 4]}},
            {{"name": "PART_Dish", "mesh": 0, "translation": [0, 0, 1], "children": [3]}}, {{"name": "COL_Box_Dish",
            "mesh": 1}},
            {{"name": "Bolt", "mesh": 0}}, {{"name": "part_dish_LOD1", "mesh": 0}}, {{"name": "COL_Box_Base",
            "mesh": 1}}],
        "meshes": [{{"primitives": [{{"attributes": {{"POSITION": {}}}}}]}},
        {{"primitives": [{{"attributes": {{"POSITION": {}}}}}]}}])",
            Positions, Box));
    const FMeshData Mesh = FMeshImportTest::Load(Path);

    // The parts, each after the part it hangs from
    REQUIRE(Mesh.Parts.Num() == 2);
    CHECK(Mesh.Nodes[Mesh.Parts[0].Node].Name == "PART_Mount");
    CHECK(Mesh.Nodes[Mesh.Parts[1].Node].Name == "PART_Dish");
    CHECK(Mesh.Parts[0].Parent == -1);
    CHECK(Mesh.Parts[1].Parent == 0);

    // Each part's corners lie in its own space: the dish, a meter up under the mount, has the same box as the body's
    // triangle where it is
    CHECK((Mesh.Parts[1].BoundsMin - Mesh.BoundsMin).Length() < 0.01f);
    CHECK((Mesh.Parts[1].BoundsMax - Mesh.BoundsMax).Length() < 0.01f);
    CHECK((Mesh.Parts[0].BoundsMax - Mesh.BoundsMax).Length() < 0.01f);

    // The full detail first: the body, the mount with its bolt, the dish; then the dish's simpler level, which shares
    // its part
    REQUIRE(Mesh.Sections.Num() == 4);
    CHECK(Mesh.Sections[0].Lod == 0);
    CHECK(Mesh.Sections[0].Part == -1);
    CHECK(Mesh.Sections[0].IndexCount == 3);
    CHECK(Mesh.Sections[1].Lod == 0);
    CHECK(Mesh.Sections[1].Part == 0);
    CHECK(Mesh.Sections[1].IndexCount == 6);
    CHECK(Mesh.Sections[2].Lod == 0);
    CHECK(Mesh.Sections[2].Part == 1);
    CHECK(Mesh.Sections[3].Lod == 1);
    CHECK(Mesh.Sections[3].Part == 1);

    // Names match without regard to case or a level of detail's ending
    CHECK(FMeshes::FindPart(Mesh, "part_dish") == 1);
    CHECK(FMeshes::FindPart(Mesh, "PART_DISH_LOD1") == 1);
    CHECK(FMeshes::FindPart(Mesh, "PART_Mount") == 0);
    CHECK(FMeshes::FindPart(Mesh, "Base") == -1);
    CHECK(FMeshes::GetPartKey("PART_Dish") == FMeshes::GetPartKey("part_dish_lod1"));
    CHECK(FMeshes::GetPartKey("PART_Dish") != FMeshes::GetPartKey("PART_Mount"));
    CHECK(FMeshes::GetPartKey("PART_Dish") != 0);

    // The box under the dish moves with the dish; the other is the body's
    REQUIRE(Mesh.Collision.Num() == 2);
    CHECK(Mesh.Nodes[Mesh.Collision[0].Node].Name == "COL_Box_Dish");
    CHECK(Mesh.Collision[0].Part == 1);
    CHECK(Mesh.Nodes[Mesh.Collision[1].Node].Name == "COL_Box_Base");
    CHECK(Mesh.Collision[1].Part == -1);
    CHECK(Mesh.Warnings.IsEmpty());
}
