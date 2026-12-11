#include "AssetViewerPanel/Library/FAssetViewer.h"
#include "Common/Library/FEditorText.h"
#include "Components/Data/Components.h"
#include "Debug/MDebugCategories.h"
#include "Debug/MDebugDraw.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Meshes/Library/FGltfFile.h"
#include "Meshes/Library/FMeshes.h"
#include "Physics3D/Debug/FPhysics3DDebug.h"

#include <doctest/doctest.h>

// Meshes the Asset Viewer's tests share
class FAssetViewerTest final
{
public: // Functions
    FAssetViewerTest() = delete;

    /** A smooth sphere with a normal map, read from its file as the editor reads it */
    [[nodiscard]] static FMeshData LoadPebble()
    {
        static constexpr uint8 Bytes[] = {
#embed "../../../Engine/Assets/Tests/Data/Pebble.glb"
        };
        const FString Path = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("AssetViewerTests-{}.glb", FGuid::NewGuid()));
        REQUIRE(FFileSystem::WriteBinaryFile(Path, Bytes).IsOk());
        TResult<FMeshData> Loaded = FGltfFile::Load(Path);
        (void)FFileSystem::DeleteFile(Path);
        REQUIRE(Loaded.IsOk());
        return Loaded.StealValue();
    }

    /**
     * One triangle at the corners (0, 0, 0), (100, 0, 0) and (0, 100, 0), drawn twice as simple at a second level,
     * under a node moved 50 cm up with a socket below it
     */
    [[nodiscard]] static FMeshData MakeTriangle()
    {
        FMeshData Mesh;
        Mesh.Vertices = {{.Position = {0.0f, 0.0f, 0.0f}}, {.Position = {100.0f, 0.0f, 0.0f}}, {.Position = {0.0f, 100.0f, 0.0f}}};
        Mesh.Indices = {0, 1, 2, 0, 1, 2, 0, 1, 2};
        Mesh.Sections = {{.FirstIndex = 0, .IndexCount = 6, .Lod = 0}, {.FirstIndex = 6, .IndexCount = 3, .Lod = 1}};
        FMeshNode Node{.Name = "Body"};
        Node.Transform.Location = {0.0f, 0.0f, 50.0f};
        Mesh.Nodes.Add(Node);
        FMeshNode Socket{.Name = "Hook", .Parent = 0, .bSocket = true};
        Socket.Transform.Location = {10.0f, 0.0f, 0.0f};
        Mesh.Nodes.Add(Socket);
        Mesh.BoundsMax = {100.0f, 100.0f, 0.0f};
        return Mesh;
    }

    /** A debug drawing with the physics' categories, the static colliders switched to bShown */
    static void ShowColliders(MDebugDraw& Debug, bool bShown)
    {
        MDebugCategories Categories;
        FPhysics3DDebug::RegisterCategories(Categories);
        Debug.AddCategories(Categories);
        Debug.SetShown(FPhysics3DDebug::Colliders, bShown);
    }
};

TEST_CASE("A mesh's two lines say what its file holds, then how a body collides on it without collision shapes")
{
    const FMeshData Pebble = FAssetViewerTest::LoadPebble();
    const TArray<FString> Lines = FEditorText::DescribeMesh(Pebble);
    REQUIRE(Lines.Num() == 2);
    CHECK(Lines[0] == "100 triangles \xC2\xB7 1 draw \xC2\xB7 1 image \xC2\xB7 1 node \xC2\xB7 0 sockets");
    CHECK(Lines[1] == "collides on its triangles, or a hull when moving");
}

TEST_CASE("The Content Browser's second mesh line counts collision shapes, each level's triangles and the warnings")
{
    FMeshData Mesh = FAssetViewerTest::MakeTriangle();
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Box, .Points = {{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}}});
    Mesh.Warnings = {"One.", "Two."};
    const TArray<FString> Lines = FEditorText::DescribeMesh(Mesh);
    REQUIRE(Lines.Num() == 2);
    CHECK(Lines[0] == "2 triangles \xC2\xB7 1 draw \xC2\xB7 0 images \xC2\xB7 2 nodes \xC2\xB7 1 socket");
    CHECK(Lines[1] == "1 collision shape \xC2\xB7 2 LODs: 2 / 1 triangles \xC2\xB7 2 warnings");
}

TEST_CASE("The Asset Viewer's facts column lists a mesh's geometry, levels, materials, collision and warnings")
{
    FMeshData Mesh = FAssetViewerTest::MakeTriangle();
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Box, .Points = {{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}}});
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Hull, .Points = {{0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}}});
    Mesh.Warnings = {"One."};
    FAssetViewerData Data;
    Data.FileBytes = 2048;
    TArray<FAssetFactSectionView> Sections;
    FAssetViewer::AddMeshFacts(Sections, Mesh, Data);
    REQUIRE(Sections.Num() == 5);
    CHECK(Sections[0].Name == "Geometry");
    CHECK(Sections[0].Facts[0].Label == "Triangles");
    CHECK(Sections[0].Facts[0].Value == "2");
    CHECK(Sections[0].Facts.Last().Value == "2 KB");
    CHECK(Sections[1].Name == "LODs");
    CHECK(Sections[1].Facts[1].Value == "1 triangle");
    CHECK(Sections[2].Name == "Materials");
    CHECK(Sections[3].Facts[0].Value == "1 box, 1 hull");
    CHECK(Sections[4].Facts[0].Label.IsEmpty());
    CHECK(Sections[4].Facts[0].Value == "One.");
}

TEST_CASE("The Asset Viewer folds neighboring material slots that show as many images into one row")
{
    FMeshData Mesh = FAssetViewerTest::MakeTriangle();
    Mesh.Materials.SetNum(0);
    for (int32 Slot = 0; Slot < 3; ++Slot)
    {
        Mesh.Materials.Add({.BaseColorImage = 0});
    }
    Mesh.Materials.Add({});
    TArray<FAssetFactSectionView> Sections;
    FAssetViewer::AddMeshFacts(Sections, Mesh, FAssetViewerData());
    const FAssetFactSectionView* const Materials = Sections.FindByPredicate([](const FAssetFactSectionView& Section)
    {
        return Section.Name == "Materials";
    });
    REQUIRE(Materials != nullptr);
    REQUIRE(Materials->Facts.Num() == 2);
    CHECK(Materials->Facts[0].Label == "Slots 0 to 2");
    CHECK(Materials->Facts[0].Value == "1 image each");
    CHECK(Materials->Facts[1].Label == "Slot 3");
    CHECK(Materials->Facts[1].Value == "Color only");
}

TEST_CASE("File sizes read as bytes, kilobytes or megabytes")
{
    CHECK(FEditorText::FormatBytes(740) == "740 B");
    CHECK(FEditorText::FormatBytes(84 * 1024) == "84 KB");
    CHECK(FEditorText::FormatBytes(2 * 1024 * 1024 - 100 * 1024) == "1.9 MB");
    CHECK(FEditorText::FormatBytes(1024 * 1024 - 1) == "1.0 MB");
}

TEST_CASE("The Asset Viewer's preview world holds only the mesh, at the origin")
{
    const FAssetId Rock = FAssetId::New();
    const TUniquePtr<MWorld> Preview = FAssetViewer::MakePreview(Rock, "Rock");
    CHECK(Preview->GetEntityCount() == 1);
    int32 Meshes = 0;
    Preview->Each<FStaticMeshComponent, FTransformComponent>(
        [&Meshes, Rock](MEntity Entity, const FStaticMeshComponent& Mesh, const FTransformComponent& Transform)
    {
        Meshes += 1;
        CHECK(Entity.GetName() == "Rock");
        CHECK(Mesh.Mesh == Rock);
        CHECK(Transform.World.Location == FVector{});
    });
    CHECK(Meshes == 1);
}

TEST_CASE("The Asset Viewer draws the art's collision pieces at their nodes, else the mesh's triangles dimmer, and the "
          "sockets and the box when asked")
{
    MDebugDraw Debug;
    FAssetViewerTest::ShowColliders(Debug, true);
    const FColor Colliders = Debug.FindCategory(FPhysics3DDebug::Colliders)->Color;

    // A piece of one triangle under the node 50 cm up: its three edges, raised with the node, in the category's color
    FMeshData Mesh = FAssetViewerTest::MakeTriangle();
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Hull,
        .Node = 0,
        .Points = {{0.0f, 0.0f, 0.0f}, {10.0f, 0.0f, 0.0f}, {0.0f, 10.0f, 0.0f}}});
    TArray<FDebugShape> Lines;
    FPhysics3DDebug::AddMeshDataCollision(Mesh, FTransform(), Colliders, Lines);
    REQUIRE(Lines.Num() == 3);
    CHECK(Lines[0].From == FVector{0.0f, 0.0f, 50.0f});
    CHECK(Lines[0].To == FVector{10.0f, 0.0f, 50.0f});
    CHECK(Lines[0].Color == Colliders);

    // Without pieces, the full mesh's two triangles, dimmer; the simpler level is left out
    Mesh.Collision.SetNum(0);
    Lines.SetNum(0);
    FPhysics3DDebug::AddMeshDataCollision(Mesh, FTransform(), Colliders, Lines);
    CHECK(Lines.Num() == 6);
    CHECK(Lines[0].Color != Colliders);

    // The viewer's shapes: the collision, then the socket as a point on top with three axes and its name, then the box's twelve edges
    const TArray<FDebugShape> Shapes = FAssetViewer::GetShapes(Mesh, &Debug, true, true, FColor::FromHex(0xA0A7B4));
    CHECK(Shapes.Num() == 6 + 5 + 12);
    int32 Points = 0;
    int32 Names = 0;
    for (const FDebugShape& Shape : Shapes)
    {
        if (Shape.Kind == EDebugShape::Point3D)
        {
            Points += 1;
            CHECK(Shape.bOnTop);
            CHECK(Shape.From == FMeshes::GetNodeTransform(Mesh, 1).Location);
        }
        if (Shape.Kind == EDebugShape::Text)
        {
            Names += 1;
            CHECK(Shape.Text == "Hook");
        }
    }
    CHECK(Points == 1);
    CHECK(Names == 1);

    // Nothing with the colliders off, and no sockets or box
    MDebugDraw Hidden;
    FAssetViewerTest::ShowColliders(Hidden, false);
    CHECK(FAssetViewer::GetShapes(Mesh, &Hidden, false, false, FColor::FromHex(0xA0A7B4)).IsEmpty());
}

TEST_CASE("The Asset Viewer decides pieces for the body and each part on its own, and draws a part's triangles at its node")
{
    MDebugDraw Debug;
    FAssetViewerTest::ShowColliders(Debug, true);
    const FColor Colliders = Debug.FindCategory(FPhysics3DDebug::Colliders)->Color;

    // A part on the node 50 cm up with one triangle of its own, and the only piece under the part
    FMeshData Mesh = FAssetViewerTest::MakeTriangle();
    Mesh.Parts.Add({.Node = 0});
    Mesh.Indices.Append({0, 1, 2});
    Mesh.Sections.Add({.FirstIndex = 9, .IndexCount = 3, .Lod = 0, .Part = 0});
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Hull,
        .Node = 0,
        .Part = 0,
        .Points = {{0.0f, 0.0f, 0.0f}, {10.0f, 0.0f, 0.0f}, {0.0f, 10.0f, 0.0f}}});

    // The part's piece, then the body's two triangles, dimmer, as the body has no piece of its own
    TArray<FDebugShape> Lines;
    FPhysics3DDebug::AddMeshDataCollision(Mesh, FTransform(), Colliders, Lines);
    REQUIRE(Lines.Num() == 3 + 6);
    CHECK(Lines[0].Color == Colliders);
    CHECK(Lines[3].Color != Colliders);
    CHECK(Lines[3].From.Z == 0.0f);

    // Without the piece, the part's own triangle too, raised with its node
    Mesh.Collision.SetNum(0);
    Lines.SetNum(0);
    FPhysics3DDebug::AddMeshDataCollision(Mesh, FTransform(), Colliders, Lines);
    REQUIRE(Lines.Num() == 6 + 3);
    CHECK(Lines[6].From == FVector{0.0f, 0.0f, 50.0f});
    CHECK(Lines[6].To == FVector{100.0f, 0.0f, 50.0f});
}
