#include "Assets/Meshes/Libraries/LMeshClustersLibrary.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Terrain/Components/CAreaComponent.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CTransformComponent.h"
#include "MTerrainTest.h"
#include "Terrain/Libraries/LTerrainChunksLibrary.h"

TEST_CASE("Chunks beside each other share their border, however simple each of them is")
{
    // A hill over the border of two chunks
    FTerrainGround Ground = MTerrainTest::MakeGround();
    FTerrainBrush Brush;
    MTerrainTest::Sculpt(Ground, Brush, FVector(-3000.0f, 3000.0f, 0.0f), 1.0f);
    TArray<FVector> Border[2];
    for (int32 Chunk = 0; Chunk < 2; ++Chunk)
    {
        FMeshData Mesh = LTerrainChunksLibrary::Build(Ground, Chunk, 0, 16);
        CHECK(Mesh.Vertices.Num() == 17 * 17);
        CHECK(Mesh.Indices.Num() == 16 * 16 * 6);

        // One as it is, the other as simple as it gets
        LMeshClustersLibrary::Cut(Mesh, nullptr, true);
        LMeshClustersLibrary::Trim(Mesh, Chunk == 0 ? 0.0f : LMathLibrary::MaxFloat * 0.5f);
        const FVector Origin = LTerrainChunksLibrary::GetChunkOrigin(Ground, Chunk, 0, 16);
        const float Side = LTerrainChunksLibrary::GetChunkOrigin(Ground, 1, 0, 16).Y;
        for (const FMeshVertex& Vertex : Mesh.Vertices)
        {
            const FVector Place = Vertex.Position + Origin;
            if (LMathLibrary::Abs(Place.Y - Side) < 0.5f)
            {
                Border[Chunk].Add(Place);
            }
        }
        Border[Chunk].Sort([](const FVector& A, const FVector& B)
        {
            return A.X < B.X;
        });
    }
    REQUIRE(Border[0].Num() == 17);
    REQUIRE(Border[1].Num() == 17);
    for (int32 Index = 0; Index < 17; ++Index)
    {
        CHECK(Border[0][Index].Equals(Border[1][Index], 0.01f));
    }

    const FMeshData Solid = LTerrainChunksLibrary::BuildCollision(Ground, 0, 0, 16);
    CHECK(Solid.Vertices.Num() == 17 * 17);
    CHECK(Solid.Indices.Num() == 16 * 16 * 6);
}

TEST_CASE("A body rests on sculpted ground, falls through a hole, also one that moved, and notices ground that code raises")
{
    MTerrainTest Test;
    const FEntity Settings = Test.World->CreateEntity("World Settings");
    Settings.AddComponent<CSceneSettingsComponent>().Gravity = FVector(0.0f, 0.0f, -980.0f);
    const FEntity Terrain = Test.MakeTerrain();
    FTerrainGround Ground = MTerrainTest::MakeGround();

    // A height image alone is the ground at first. The first stroke makes the chunks take its place
    const FAssetId Flat = FAssetId::FromHash(7);
    TArray<uint16> Pixels;
    Pixels.SetNum(129 * 129);
    Test.Loader->AddHeightMap(Flat, FGrayImage(129, 129, MoveTemp(Pixels)));
    Terrain.EditComponent<CTerrainComponent>().Heights = Flat;
    Terrain.EditComponent<CTerrainComponent>().HeightRange = FVector2(0.0f, 100.0f);
    const auto HasField = [Terrain]()
    {
        return LGeneratedChildrenLibrary::Gather(Terrain).ContainsByPredicate([](FEntity Child)
        {
            return Child.GetComponent<CGeneratedComponent>().Key == STerrainSubsystem::ColliderKey;
        });
    };
    Test.Step(2);
    CHECK(HasField());
    FTerrainBrush Brush;
    Brush.Radius = 2000.0f;
    Brush.Strength = 0.2f;
    Brush.Falloff = 0.2f;
    MTerrainTest::Sculpt(Ground, Brush, FVector::Zero());
    Test.Sculpts->Show(Terrain, Ground);

    const FEntity Hole = Test.World->CreateEntity("Hole");
    Hole.AddComponent<CTransformComponent>().Local.Location = FVector(-2400.0f, -2400.0f, 0.0f);
    CAreaComponent Area;
    Area.Radius = 400.0f;
    Hole.AddComponent(Area);
    REQUIRE(Hole.SetParent(Terrain));
    const auto MakeBall = [&Test](const FVector& Location)
    {
        const FEntity Ball = Test.World->CreateEntity("Ball");
        Ball.AddComponent<CTransformComponent>().Local.Location = Location;
        Ball.AddComponent<CBody3DComponent>();
        Ball.AddComponent<CCollider3DComponent>().Radius = 50.0f;
        return Ball;
    };
    const FEntity OnHill = MakeBall(FVector(0.0f, 0.0f, 700.0f));
    const FEntity InHole = MakeBall(FVector(-2400.0f, -2400.0f, 100.0f));
    Test.Step(180);
    CHECK_FALSE(HasField());
    CHECK(OnHill.ComputeWorldTransform().Location.Z == doctest::Approx(450.0f).epsilon(0.02));
    CHECK(InHole.ComputeWorldTransform().Location.Z < -500.0f);

    // The hole moves under a body that rests beside it
    const FEntity Beside = MakeBall(FVector(2400.0f, 2400.0f, 100.0f));
    Test.Step(60);
    CHECK(Beside.ComputeWorldTransform().Location.Z > 0.0f);
    Hole.EditComponent<CTransformComponent>().Local.Location = FVector(2400.0f, 2400.0f, 0.0f);
    Test.Step(120);
    CHECK(Beside.ComputeWorldTransform().Location.Z < -500.0f);

    // Code makes the hill higher, under a body that falls onto it from above
    MTerrainTest::Sculpt(Ground, Brush, FVector(0.0f, 0.0f, 400.0f));
    Test.Sculpts->Show(Terrain, Ground);
    OnHill.EditComponent<CTransformComponent>().Local.Location.Z = 1500.0f;
    Test.Step(180);
    CHECK(OnHill.ComputeWorldTransform().Location.Z == doctest::Approx(850.0f).epsilon(0.03));
}
