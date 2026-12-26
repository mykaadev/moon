#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "AssetsTestHelpers.h"

TEST_CASE("A glTF model loads in the engine's axes and centimeters, with its material")
{
    // One lifted triangle, orange, half metal, rough and faintly glowing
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
    const FMeshData Mesh = LMeshImportTestLibrary::Load(Path);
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
    CHECK(LMeshImportTestLibrary::FacesItsNormals(Mesh));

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
    CHECK(Material.Sides == EMaterialSides::Front);
    CHECK(Material.CellColumns == 1);
    CHECK(Material.CellRows == 1);
}

TEST_CASE("The tree of nodes is kept, with sockets, and places nodes as their parents do")
{
    // A body, a wheel and a mesh-less hitch, each placed by its own glTF offset
    const MTemporaryDirectory Directory;
    const FString Path = LMeshImportTestLibrary::SaveTriangle(Directory,
        R"({"name": "Body", "translation": [0, 1, 0], "rotation": [0, 0.7071068, 0, 0.7071068], "children": [1, 2]},
        {"name": "Wheel_FL", "mesh": 0, "translation": [0, 0, 0.5]},
        {"name": "Hitch", "translation": [-1, 0, 0]})");
    const FMeshData Mesh = LMeshImportTestLibrary::Load(Path);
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
    CHECK(LMeshesLibrary::FindNode(Mesh, "Hitch") == 2);
    CHECK(LMeshesLibrary::FindNode(Mesh, "Nothing") == -1);

    // The turn takes glTF's +Z to its +X, the engine's -Y; and its -X to its +Z, the engine's +X
    const FTransform Wheel = LMeshesLibrary::GetNodeTransform(Mesh, 1);
    CHECK(Wheel.Location.Equals(FVector(0.0f, -50.0f, 100.0f), 0.01f));
    const FTransform Hitch = LMeshesLibrary::GetNodeTransform(Mesh, 2);
    CHECK(Hitch.Location.Equals(FVector(100.0f, 0.0f, 100.0f), 0.01f));
    CHECK(Hitch.Rotation.RotateVector(FVector::Forward()).Equals(FVector(0.0f, -1.0f, 0.0f), 0.001f));

    // The wheel's triangle is placed by both nodes: its glTF (0, 0, 1) goes to glTF's (1.5, 1, 0)
    CHECK(Mesh.Vertices[2].Position.Equals(FVector(0.0f, -150.0f, 100.0f), 0.01f));
}

TEST_CASE("Triangles with the same material share one section; collision comes from node names, and nodes for far "
          "away are left out")
{
    // Two nodes of material 0, one of material 1, one for far away, and a box for collision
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
    const FMeshData Mesh = LMeshImportTestLibrary::Load(Path);
    const TArray<FString>& Warnings = Mesh.Warnings;
    REQUIRE(Warnings.Num() == 1);
    CHECK(Warnings[0].Contains("_LOD1"));

    // By material; the collision box is not drawn
    REQUIRE(Mesh.Sections.Num() == 2);
    CHECK(Mesh.Sections[0].Material == 0);
    CHECK(Mesh.Sections[0].IndexCount == 6);
    CHECK(Mesh.Sections[1].Material == 1);
    CHECK(Mesh.Sections[1].IndexCount == 3);
    CHECK(Mesh.Vertices.Num() == 9);
    CHECK(Mesh.BvhTriangles.Num() == 3);

    // The box's corners, in the node's own space, as engine centimeters
    REQUIRE(Mesh.Collision.Num() == 1);
    CHECK(Mesh.Collision[0].Shape == EMeshCollisionShape::Box);
    CHECK(Mesh.Nodes[Mesh.Collision[0].Node].Name == "COL_Box_Rock");
    CHECK_FALSE(Mesh.Nodes[Mesh.Collision[0].Node].bSocket);
    REQUIRE(Mesh.Collision[0].Points.Num() == 4);
    CHECK(Mesh.Collision[0].Points.Contains(FVector(-100.0f, 100.0f, -100.0f)));
    CHECK(LMeshesLibrary::GetNodeTransform(Mesh, Mesh.Collision[0].Node).Location.Equals(FVector(0.0f, 0.0f, 500.0f)));
}

TEST_CASE("PART_ nodes become parts with sections of their own in their own space, and collision under a part "
          "moves with it")
{
    // A body, a mount holding a bolt and a dish, a dish for far away, and two boxes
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
    const FMeshData Mesh = LMeshImportTestLibrary::Load(Path);

    // The parts, each after the part it hangs from
    REQUIRE(Mesh.Parts.Num() == 2);
    CHECK(Mesh.Nodes[Mesh.Parts[0].Node].Name == "PART_Mount");
    CHECK(Mesh.Nodes[Mesh.Parts[1].Node].Name == "PART_Dish");
    CHECK(Mesh.Parts[0].Parent == -1);
    CHECK(Mesh.Parts[1].Parent == 0);

    // Each part's corners lie in its own space, so the dish box matches the body's triangle
    CHECK((Mesh.Parts[1].BoundsMin - Mesh.BoundsMin).Length() < 0.01f);
    CHECK((Mesh.Parts[1].BoundsMax - Mesh.BoundsMax).Length() < 0.01f);
    CHECK((Mesh.Parts[0].BoundsMax - Mesh.BoundsMax).Length() < 0.01f);

    // One section for the body and one for each part
    REQUIRE(Mesh.Sections.Num() == 3);
    CHECK(Mesh.Sections[0].Part == -1);
    CHECK(Mesh.Sections[0].IndexCount == 3);
    CHECK(Mesh.Sections[1].Part == 0);
    CHECK(Mesh.Sections[1].IndexCount == 6);
    CHECK(Mesh.Sections[2].Part == 1);

    // Names match without regard to case
    CHECK(LMeshesLibrary::FindPart(Mesh, "part_dish") == 1);
    CHECK(LMeshesLibrary::FindPart(Mesh, "PART_Mount") == 0);
    CHECK(LMeshesLibrary::FindPart(Mesh, "Base") == -1);
    CHECK(LMeshesLibrary::GetPartKey("PART_Dish") == LMeshesLibrary::GetPartKey("part_dish"));
    CHECK(LMeshesLibrary::GetPartKey("PART_Dish") != LMeshesLibrary::GetPartKey("PART_Mount"));
    CHECK(LMeshesLibrary::GetPartKey("PART_Dish") != 0);

    // The box under the dish moves with the dish; the other is the body's
    REQUIRE(Mesh.Collision.Num() == 2);
    CHECK(Mesh.Nodes[Mesh.Collision[0].Node].Name == "COL_Box_Dish");
    CHECK(Mesh.Collision[0].Part == 1);
    CHECK(Mesh.Nodes[Mesh.Collision[1].Node].Name == "COL_Box_Base");
    CHECK(Mesh.Collision[1].Part == -1);
    CHECK(Mesh.Warnings.Num() == 1);
}
