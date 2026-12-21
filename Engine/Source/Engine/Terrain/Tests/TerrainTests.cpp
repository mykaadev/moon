#include "Assets/Library/FAssetFile.h"
#include "MTerrainTest.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Terrain/Library/FTerrainChunks.h"

/** The children of Terrain that draw a chunk */
static int32 CountChunks(MEntity Terrain)
{
    int32 Count = 0;
    for (const MEntity Child : FGeneratedChildren::Gather(Terrain))
    {
        Count += Child.HasComponent<FStaticMeshComponent>() ? 1 : 0;
    }
    return Count;
}

TEST_CASE("A chunk leaves out its finest levels, but its collision keeps the full surface")
{
    FTerrainGround Ground = MTerrainTest::MakeGround();
    FTerrainBrush Brush;
    MTerrainTest::Sculpt(Ground, Brush, FVector(-3000.0f, 3000.0f, 0.0f), 1.0f);
    const FMeshData Full = FTerrainChunks::Build(Ground, 0, 0, 16);
    CHECK(Full.Sections.Num() == 3);
    CHECK(Full.LodErrors.Num() == 3);
    CHECK(Full.Vertices.Num() == 17 * 17 + 4 * 17);
    CHECK(Full.LodErrors[0] == 0.0f);
    CHECK(Full.LodErrors[1] > 0.0f);

    const FMeshData Far = FTerrainChunks::Build(Ground, 0, 0, 16, 1);
    CHECK(Far.Sections.Num() == 2);
    CHECK(Far.Vertices.Num() == 9 * 9 + 4 * 9);
    CHECK(Far.LodErrors[0] == doctest::Approx(Full.LodErrors[1]));

    const FMeshData Solid = FTerrainChunks::BuildCollision(Ground, 0, 0, 16);
    CHECK(Solid.Vertices.Num() == 17 * 17);
    CHECK(Solid.Indices.Num() == 16 * 16 * 6);
}

TEST_CASE("The skirt around a chunk shows its front to the chunks beside it, in every level")
{
    const FTerrainGround Ground = MTerrainTest::MakeGround();
    const FMeshData Mesh = FTerrainChunks::Build(Ground, 1, 1, 16);
    const FVector Middle = (Mesh.BoundsMin + Mesh.BoundsMax) * 0.5f;
    int32 Skirts = 0;
    int32 Inward = 0;
    for (int32 At = 0; At < Mesh.Indices.Num(); At += 3)
    {
        const FVector A = Mesh.Vertices[static_cast<int32>(Mesh.Indices[At])].Position;
        const FVector B = Mesh.Vertices[static_cast<int32>(Mesh.Indices[At + 1])].Position;
        const FVector C = Mesh.Vertices[static_cast<int32>(Mesh.Indices[At + 2])].Position;

        // The ground's own triangles face up, so this is the front of the others too
        const FVector Front = FVector::CrossProduct(C - A, B - A).GetSafeNormal();
        if (FMath::Abs(Front.Z) < 0.5f)
        {
            ++Skirts;
            Inward += FVector::DotProduct(Front, A - Middle) > 0.0f ? 0 : 1;
        }
        else
        {
            CHECK(Front.Z > 0.5f);
        }
    }
    CHECK(Inward == 0);

    // One in a corner of the terrain has none toward the outside: half as many
    CHECK(Skirts > 0);
    CHECK(FTerrainChunks::Build(Ground, 0, 0, 16).Indices.Num() == Mesh.Indices.Num() - Skirts / 2 * 3);
}

TEST_CASE("A stroke builds only the chunks under the brush")
{
    MTerrainTest Test(EWorldType::Edit);
    const MEntity Terrain = Test.MakeTerrain();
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
    const MEntity Terrain = Test.MakeTerrain();
    Test.World->EditUpdate(0.016f);
    CHECK(CountChunks(Terrain) == 16);
    Terrain.EditComponent<FTerrainComponent>().ChunkQuads = 64;
    Test.World->EditUpdate(0.016f);
    CHECK(CountChunks(Terrain) == 4);
    Terrain.RemoveComponent<FTerrainComponent>();
    Test.World->EditUpdate(0.016f);
    CHECK(CountChunks(Terrain) == 0);
}

TEST_CASE("A body rests on sculpted ground, falls through a hole, and notices ground that code raises")
{
    MTerrainTest Test;
    const MEntity Settings = Test.World->CreateEntity("World Settings");
    Settings.AddComponent<FSceneSettingsComponent>();
    Settings.AddComponent<FPhysics3DSettings>().Gravity = FVector(0.0f, 0.0f, -980.0f);
    const MEntity Terrain = Test.MakeTerrain();
    FTerrainGround Ground = MTerrainTest::MakeGround();
    FTerrainBrush Brush;
    Brush.Radius = 2000.0f;
    Brush.Strength = 0.2f;
    Brush.Falloff = 0.2f;
    MTerrainTest::Sculpt(Ground, Brush, FVector::Zero());
    Test.Sculpts->Show(Terrain, Ground);

    const MEntity Hole = Test.World->CreateEntity("Hole");
    Hole.AddComponent<FTransformComponent>().Local.Location = FVector(-2400.0f, -2400.0f, 0.0f);
    FAreaComponent Area;
    Area.Radius = 400.0f;
    Hole.AddComponent(Area);
    REQUIRE(Hole.SetParent(Terrain));
    const auto MakeBall = [&Test](const FVector& Location)
    {
        const MEntity Ball = Test.World->CreateEntity("Ball");
        Ball.AddComponent<FTransformComponent>().Local.Location = Location;
        Ball.AddComponent<FBody3DComponent>();
        Ball.AddComponent<FCollider3DComponent>().Radius = 50.0f;
        return Ball;
    };
    const MEntity OnHill = MakeBall(FVector(0.0f, 0.0f, 700.0f));
    const MEntity InHole = MakeBall(FVector(-2400.0f, -2400.0f, 100.0f));
    Test.Step(180);
    CHECK(OnHill.ComputeWorldTransform().Location.Z == doctest::Approx(450.0f).epsilon(0.02));
    CHECK(InHole.ComputeWorldTransform().Location.Z < -500.0f);

    // Code makes the hill higher, under a body that falls onto it from above
    MTerrainTest::Sculpt(Ground, Brush, FVector(0.0f, 0.0f, 400.0f));
    Test.Sculpts->Show(Terrain, Ground);
    OnHill.EditComponent<FTransformComponent>().Local.Location.Z = 1500.0f;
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
    const MTerrain& Terrains = World->AddSubsystem<MTerrain>(ETickGroup::PrePhysics);
    const MEntity Terrain = World->CreateEntity("Ground");
    Terrain.AddComponent<FTransformComponent>();
    Terrain.AddComponent<FTerrainComponent>();
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Terrains.FindGround(Terrain).IsValid());
    CHECK(CountChunks(Terrain) > 0);
    World.Reset();
    Session.Stop();
}

TEST_CASE("Far chunks give up the detail that the camera cannot show while a game plays")
{
    MTerrainTest Test;
    const MEntity Camera = Test.World->CreateEntity("Camera");
    Camera.AddComponent<FTransformComponent>().Local.Location = FVector(-3000.0f, 3000.0f, 200.0f);
    Camera.AddComponent<FCameraComponent>().Projection = ECameraProjection::Perspective;
    const MEntity Terrain = Test.MakeTerrain();
    Terrain.EditComponent<FTerrainComponent>().DetailError = 20.0f;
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
    for (const MEntity Child : FGeneratedChildren::Gather(Terrain))
    {
        const TSharedPtr<const FMeshData> Mesh = Test.Loader->FindMeshData(Child.GetComponent<FStaticMeshComponent>().Mesh);
        REQUIRE(Mesh.IsValid());
        Coarse += Mesh->Sections.Num() < 4 ? 1 : 0;
    }
    CHECK(Coarse > 0);
    CHECK(Coarse < 16);
}

TEST_CASE("A sculpt asset opens empty, is saved, and comes back in another session")
{
    MTerrainTest Test(EWorldType::Edit);
    const FString File = FPath::Combine(Test.Path, "Ground.asset");
    const TResult<FAssetMeta> Meta = FAssetFile::Create(File, "TerrainSculpt", FStringView());
    REQUIRE(Meta.IsOk());
    REQUIRE(Test.Registry->Rescan().IsOk());
    const MEntity Terrain = Test.MakeTerrain();
    Terrain.EditComponent<FTerrainComponent>().Sculpt = Meta->Id;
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
    MTerrainSculpts& Sculpts = Other.AddSubsystem<MTerrainSculpts>(EFramePhase::BeginFrame);
    Other.Start();
    const TResult<FTerrainGround> Read = Sculpts.GetGround(Terrain.GetComponent<FTerrainComponent>());
    REQUIRE(Read.IsOk());
    CHECK(FTerrainSurface::SampleHeight(*Read, FVector2::Zero()) == doctest::Approx(400.0f));
    Other.Stop();
}
