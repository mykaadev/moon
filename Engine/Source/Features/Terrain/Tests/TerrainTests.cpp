#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Meshes/Libraries/LMeshClustersLibrary.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Types/FPhysics3DSettings.h"
#include "Terrain/Components/CAreaComponent.h"
#include "Terrain/Components/CTerrainComponent.h"
#include "World/Components/CCameraComponent.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "MTerrainTest.h"
#include "Terrain/Libraries/LTerrainChunksLibrary.h"

/** The children of Terrain that draw a chunk */
static int32 CountChunks(FEntity Terrain)
{
    int32 Count = 0;
    for (const FEntity Child : LGeneratedChildrenLibrary::Gather(Terrain))
    {
        Count += Child.HasComponent<CStaticMeshComponent>() ? 1 : 0;
    }
    return Count;
}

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

TEST_CASE("A stroke builds only the chunks under the brush")
{
    MTerrainTest Test(EWorldType::Edit);
    const FEntity Terrain = Test.MakeTerrain();
    Test.World->EditUpdate(0.016f);
    CHECK(CountChunks(Terrain) == 16);
    CHECK(Test.Terrains->GetBuildCount(Terrain) == 16);
    CHECK_FALSE(Test.Terrains->IsLoading());

    // Within the first chunk, away from its neighbors
    FTerrainGround Ground = *Test.Terrains->FindGround(Terrain);
    FTerrainBrush Brush;
    Brush.Radius = 300.0f;
    MTerrainTest::Sculpt(Ground, Brush, FVector(-2800.0f, 2800.0f, 0.0f));
    Test.Sculpts->Show(Terrain, Ground);
    Test.World->EditUpdate(0.016f);
    CHECK(Test.Terrains->GetBuildCount(Terrain) == 17);
    CHECK(CountChunks(Terrain) == 16);

    // The same again costs nothing
    Test.World->EditUpdate(0.016f);
    CHECK(Test.Terrains->GetBuildCount(Terrain) == 17);

    // Where four chunks meet, all four change
    MTerrainTest::Sculpt(Ground, Brush, FVector(0.0f, 0.0f, 0.0f));
    Test.Sculpts->Show(Terrain, Ground);
    Test.World->EditUpdate(0.016f);
    CHECK(Test.Terrains->GetBuildCount(Terrain) == 21);
}

TEST_CASE("Another chunk size replaces all chunks, and a terrain that goes away takes them along")
{
    MTerrainTest Test(EWorldType::Edit);
    const FEntity Terrain = Test.MakeTerrain();
    Test.World->EditUpdate(0.016f);
    CHECK(CountChunks(Terrain) == 16);
    Terrain.EditComponent<CTerrainComponent>().ChunkQuads = 64;
    Test.World->EditUpdate(0.016f);
    CHECK(CountChunks(Terrain) == 4);
    Terrain.RemoveComponent<CTerrainComponent>();
    Test.World->EditUpdate(0.016f);
    CHECK(CountChunks(Terrain) == 0);
}

TEST_CASE("A body rests on sculpted ground, falls through a hole, and notices ground that code raises")
{
    MTerrainTest Test;
    const FEntity Settings = Test.World->CreateEntity("World Settings");
    Settings.AddComponent<CSceneSettingsComponent>();
    Settings.AddComponent<FPhysics3DSettings>().Gravity = FVector(0.0f, 0.0f, -980.0f);
    const FEntity Terrain = Test.MakeTerrain();
    FTerrainGround Ground = MTerrainTest::MakeGround();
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
    CHECK(OnHill.ComputeWorldTransform().Location.Z == doctest::Approx(450.0f).epsilon(0.02));
    CHECK(InHole.ComputeWorldTransform().Location.Z < -500.0f);

    // Code makes the hill higher, under a body that falls onto it from above
    MTerrainTest::Sculpt(Ground, Brush, FVector(0.0f, 0.0f, 400.0f));
    Test.Sculpts->Show(Terrain, Ground);
    OnHill.EditComponent<CTransformComponent>().Local.Location.Z = 1500.0f;
    Test.Step(180);
    CHECK(OnHill.ComputeWorldTransform().Location.Z == doctest::Approx(850.0f).epsilon(0.03));
}

TEST_CASE("A session without the subsystem for sculpts still has ground")
{
    const MTerrainTest Test;
    MSession Session;
    Session.Seed(*Test.Registry);
    Session.Seed(*Test.Loader);
    Session.Start();
    TUniquePtr<MWorld> World = MWorld::Create(nullptr, EWorldType::Game, &Session);
    const STerrainSubsystem& Terrains = World->AddSubsystem<STerrainSubsystem>(ETickGroup::PrePhysics);
    const FEntity Terrain = World->CreateEntity("Ground");
    Terrain.AddComponent<CTransformComponent>();
    Terrain.AddComponent<CTerrainComponent>();
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Terrains.FindGround(Terrain).IsValid());
    CHECK(CountChunks(Terrain) > 0);
    World.Reset();
    Session.Stop();
}

TEST_CASE("Far chunks give up the detail that the camera cannot show while a game plays")
{
    MTerrainTest Test;
    const FEntity Camera = Test.World->CreateEntity("Camera");
    Camera.AddComponent<CTransformComponent>().Local.Location = FVector(-3000.0f, 3000.0f, 200.0f);
    Camera.AddComponent<CCameraComponent>().Projection = ECameraProjection::Perspective;
    const FEntity Terrain = Test.MakeTerrain();
    Terrain.EditComponent<CTerrainComponent>().DetailError = 20.0f;
    Test.Step();

    // Flat ground needs no detail anywhere, so low bumps go all over it
    FTerrainGround Ground = *Test.Terrains->FindGround(Terrain);
    FTerrainBrush Brush;
    Brush.Kind = ETerrainBrush::Noise;
    Brush.Radius = 9000.0f;
    MTerrainTest::Sculpt(Ground, Brush, FVector::Zero(), 0.1f);
    Test.Sculpts->Show(Terrain, Ground);
    Test.Step(3);
    int32 Coarse = 0;
    for (const FEntity Child : LGeneratedChildrenLibrary::Gather(Terrain))
    {
        const TSharedPtr<const FMeshData> Mesh = Test.Loader->FindMeshData(Child.GetComponent<CStaticMeshComponent>().Mesh);
        REQUIRE(Mesh.IsValid());
        Coarse += Mesh->Sections[0].IndexCount < 32 * 32 * 6 ? 1 : 0;
    }
    CHECK(Coarse > 0);
    CHECK(Coarse < 16);
}

TEST_CASE("A sculpt asset opens empty, is saved, and comes back in another session")
{
    MTerrainTest Test(EWorldType::Edit);
    const FString File = LPathLibrary::Combine(Test.Path, "Ground.asset");
    const TResult<FAssetMeta> Meta = LAssetFileLibrary::Create(File, "TerrainSculpt", FStringView());
    REQUIRE(Meta.IsOk());
    REQUIRE(Test.Registry->Rescan().IsOk());
    const FEntity Terrain = Test.MakeTerrain();
    Terrain.EditComponent<CTerrainComponent>().Sculpt = Meta->Id;
    Test.World->EditUpdate(0.016f);
    REQUIRE(Test.Terrains->FindGround(Terrain).IsValid());
    FTerrainGround Ground = *Test.Terrains->FindGround(Terrain);
    CHECK(Ground.Columns == 129);
    MTerrainTest::Sculpt(Ground, FTerrainBrush(), FVector::Zero());
    Test.Sculpts->Change(Meta->Id, *Ground.Sculpt);
    REQUIRE(Test.Sculpts->Save(Meta->Id).IsOk());

    MSession Other;
    Other.Seed(*Test.Registry);
    Other.Seed(*Test.Loader);
    STerrainSculptsSubsystem& Sculpts = Other.AddSubsystem<STerrainSculptsSubsystem>(EFramePhase::BeginFrame);
    Other.Start();
    const TResult<FTerrainGround> Read = Sculpts.GetGround(Terrain.GetComponent<CTerrainComponent>());
    REQUIRE(Read.IsOk());
    CHECK(LTerrainSurfaceLibrary::SampleHeight(*Read, FVector2::Zero()) == doctest::Approx(400.0f));
    Other.Stop();
}
