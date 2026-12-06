#include "AssetViewerPanel/Library/FAssetViewer.h"
#include "Components/Data/Components.h"
#include "ContentBrowserPanel/Library/FContentBrowser.h"
#include "Debug/MDebugDraw.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Meshes/Library/FGltfFile.h"
#include "Meshes/Library/FMeshes.h"
#include "Physics3D/Debug/FPhysics3DDebug.h"
#include "Rendering/Library/FRenderViews.h"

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
#embed "../../../Runtime/Assets/Tests/Data/Pebble.glb"
        };
        const FString Path = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("AssetViewerTests-{}.glb", FGuid::NewGuid()));
        REQUIRE(FFileSystem::WriteBinaryFile(Path, Bytes).IsOk());
        TResult<FMeshData> Loaded = FGltfFile::Load(Path);
        (void)FFileSystem::DeleteFile(Path);
        REQUIRE(Loaded.IsOk());
        return Loaded.StealValue();
    }

    /** One triangle at the corners (0, 0, 0), (100, 0, 0) and (0, 100, 0), drawn twice as simple at a second level, under a node moved 50 cm up with a socket below it */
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

    /** A debug drawing with the physics' categories and the views, the static colliders and the mesh sockets switched to bShown */
    static void ShowAll(MDebugDraw& Debug, bool bShown)
    {
        FPhysics3DDebug::AddCategories(Debug);
        FRenderViews::AddViews(Debug);
        Debug.SetShown(FPhysics3DDebug::Colliders, bShown);
        Debug.SetShown(FRenderViews::SocketsCategory, bShown);
    }
};

TEST_CASE("The Asset Viewer's report on a mesh is the Content Browser's line, then how a body collides on it")
{
    const FMeshData Pebble = FAssetViewerTest::LoadPebble();

    // The Content Browser's line as it always read; nothing more for a mesh without collision, levels or warnings
    const TArray<FString> Lines = FContentBrowser::DescribeMesh(Pebble).Split("\n");
    REQUIRE(Lines.Num() == 1);
    CHECK(Lines[0] == "100 triangles \xC2\xB7 1 draw \xC2\xB7 1 image \xC2\xB7 1 node \xC2\xB7 0 sockets");

    // The viewer adds how a body would collide: its triangles, or a hull for a dynamic body
    const TArray<FString> Report = FAssetViewer::Describe(Pebble).Split("\n");
    REQUIRE(Report.Num() == 2);
    CHECK(Report[1].Contains("hull built when a dynamic body uses it"));
}

TEST_CASE("The Content Browser's second mesh line counts collision shapes, each level's triangles and the warnings")
{
    FMeshData Mesh = FAssetViewerTest::MakeTriangle();
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Box, .Points = {{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}}});
    Mesh.Warnings = {"One.", "Two."};
    const TArray<FString> Lines = FContentBrowser::DescribeMesh(Mesh).Split("\n");
    REQUIRE(Lines.Num() == 2);
    CHECK(Lines[0] == "2 triangles \xC2\xB7 1 draw \xC2\xB7 0 images \xC2\xB7 2 nodes \xC2\xB7 1 socket");
    CHECK(Lines[1] == "1 collision shape \xC2\xB7 2 LODs: 2 / 1 triangles \xC2\xB7 2 warnings");
}

TEST_CASE("The Asset Viewer's preview world holds only the mesh, at the origin")
{
    const FAssetId Rock = FAssetId::New();
    const TUniquePtr<MWorld> Preview = FAssetViewer::MakePreview(Rock, "Rock");
    CHECK(Preview->GetEntityCount() == 1);
    int32 Meshes = 0;
    Preview->Each<FStaticMeshComponent, FTransformComponent>([&Meshes, Rock](MEntity Entity, const FStaticMeshComponent& Mesh, const FTransformComponent& Transform)
        {
        Meshes += 1;
        CHECK(Entity.GetName() == "Rock");
        CHECK(Mesh.Mesh == Rock);
        CHECK(Transform.World.Location == FVector{}); });
    CHECK(Meshes == 1);
}

TEST_CASE("The Asset Viewer draws the art's collision pieces at their nodes, else the mesh's triangles dimmer, and the sockets and the box when asked")
{
    MDebugDraw Debug;
    FAssetViewerTest::ShowAll(Debug, true);
    const FColor Colliders = Debug.FindCategory(FPhysics3DDebug::Colliders)->Color;

    // A piece of one triangle under the node 50 cm up: its three edges, raised with the node, in the category's color
    FMeshData Mesh = FAssetViewerTest::MakeTriangle();
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Hull, .Node = 0, .Points = {{0.0f, 0.0f, 0.0f}, {10.0f, 0.0f, 0.0f}, {0.0f, 10.0f, 0.0f}}});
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

    // The viewer's shapes: the collision, then the socket as a point on top with three axes, then the box's twelve edges
    const TArray<FDebugShape> Shapes = FAssetViewer::GetShapes(Mesh, &Debug, true);
    CHECK(Shapes.Num() == 6 + 4 + 12);
    int32 Points = 0;
    for (const FDebugShape& Shape : Shapes)
    {
        if (Shape.Kind == EDebugShape::Point3D)
        {
            Points += 1;
            CHECK(Shape.bOnTop);
            CHECK(Shape.From == FMeshes::GetNodeTransform(Mesh, 1).Location);
        }
    }
    CHECK(Points == 1);

    // Nothing with the categories off and no box
    MDebugDraw Hidden;
    FAssetViewerTest::ShowAll(Hidden, false);
    CHECK(FAssetViewer::GetShapes(Mesh, &Hidden, false).IsEmpty());
}
