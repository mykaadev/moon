#include "Assets/MAssetKinds.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Components/Data/Components.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Physics3D/MPhysics3D.h"
#include "Terrain/Components/TerrainComponents.h"
#include "Terrain/Library/FTerrainChunks.h"
#include "Terrain/MTerrain.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// An Edit world with a terrain subsystem that builds at once, and a 9 by 9 height map 800 cm across
class FTerrainTest final
{
public: // Functions
    /** Constructor */
    FTerrainTest()
        : Registry(MAssetRegistry::Create("TerrainTests-NoContent", FTestRegistries::GetLinked().Get<MAssetKinds>()).StealValue()),
          Loader(MakeUnique<MAssetLoader>(*Registry, nullptr)),
          World(MWorld::Create(nullptr, EWorldKind::Edit, &Session))
    {
        Session.Seed(*Loader);
        World->AddSubsystem<MTerrain>(ETickGroup::PrePhysics);
        FGrayImage Image{.Width = 9, .Height = 9};
        Image.Pixels.SetNum(81);
        for (int32 Index = 0; Index < 81; ++Index)
        {
            Image.Pixels[Index] = static_cast<uint16>(Index * 100);
        }
        Loader->AddHeightMap(Heights, Image);
        Terrain = World->CreateEntity("Ground");
        Terrain.Add<FTransformComponent>();
        Terrain.Add<FTerrainComponent>({.Heights = Heights, .Size = {800.0f, 800.0f}, .ChunkQuads = 4});
    }

    /** The generated children of the terrain, by Key */
    [[nodiscard]] TMap<uint64, MEntity> GetPieces() const
    {
        TMap<uint64, MEntity> Pieces;
        for (const MEntity Child : Terrain.GetChildren())
        {
            if (const FGeneratedComponent* const Generated = Child.Find<FGeneratedComponent>())
            {
                Pieces.Add(Generated->Key, Child);
            }
        }
        return Pieces;
    }

public: // Variables
    /** An empty index of assets, for the loader */
    TUniquePtr<MAssetRegistry> Registry;

    /** Holds the heights, and what the terrain makes */
    TUniquePtr<MAssetLoader> Loader;

    /** The session the subsystems find the loader in */
    MSession Session;

    /** The world */
    TUniquePtr<MWorld> World;

    /** The height map's id */
    FAssetId Heights = FAssetId::New();

    /** The terrain */
    MEntity Terrain;
};

TEST_CASE("MTerrain makes a chunk per 4 cells and a collider, remakes only the chunks a hole reaches or a material "
          "change, and lets go of the old meshes")
{
    FTerrainTest Test;
    Test.World->EditUpdate(0.0f);
    TMap<uint64, MEntity> Pieces = Test.GetPieces();
    REQUIRE(Pieces.Num() == 5);
    const FCollider3DComponent& Collider = Pieces.FindChecked(MTerrain::ColliderKey).Get<FCollider3DComponent>();
    CHECK(Collider.Shape == ECollider3DShape::HeightField);
    CHECK(Collider.HeightMap == Test.Heights);
    TArray<FAssetId> Meshes;
    for (uint64 Key = 0; Key < 4; ++Key)
    {
        Meshes.Add(Pieces.FindChecked(Key).Get<FStaticMeshComponent>().Mesh);
        CHECK(Test.Loader->FindMeshData(Meshes.Last()).IsValid());
    }
    CHECK(Pieces.FindChecked(0).Get<FTransformComponent>().Local.Location.X == doctest::Approx(-400.0f).epsilon(0.001));
    CHECK(Pieces.FindChecked(0).Get<FTransformComponent>().Local.Location.Y == doctest::Approx(400.0f).epsilon(0.001));

    // Nothing changed: nothing is made again
    Test.World->EditUpdate(0.0f);
    CHECK(Test.GetPieces().FindChecked(0) == Pieces.FindChecked(0));
    CHECK(Test.GetPieces().FindChecked(0).Get<FStaticMeshComponent>().Mesh == Meshes[0]);

    // A hole under the back right corner reaches only chunk 1, and the collider gets a holed copy
    const MEntity Hole = Test.World->CreateEntity("Hole");
    Hole.Add<FTransformComponent>().Local.Location = {-350.0f, -350.0f, 0.0f};
    Hole.Add<FAreaComponent>({.Radius = 20.0f, .Use = EAreaUse::Hole});
    Hole.SetParent(Test.Terrain);
    Test.World->EditUpdate(0.0f);
    Pieces = Test.GetPieces();
    REQUIRE(Pieces.Num() == 5);
    CHECK(Pieces.FindChecked(0).Get<FStaticMeshComponent>().Mesh == Meshes[0]);
    CHECK(Pieces.FindChecked(1).Get<FStaticMeshComponent>().Mesh != Meshes[1]);
    CHECK(Pieces.FindChecked(2).Get<FStaticMeshComponent>().Mesh == Meshes[2]);
    CHECK_FALSE(Test.Loader->FindMeshData(Meshes[1]).IsValid());
    const FAssetId Holed = Pieces.FindChecked(MTerrain::ColliderKey).Get<FCollider3DComponent>().HeightMap;
    CHECK(Holed != Test.Heights);
    REQUIRE(Test.Loader->LoadHeightMap(Holed).IsOk());
    CHECK(Test.Loader->LoadHeightMap(Holed).GetValue()->IsHole(7, 0));

    // The same terrain in another world uses the same meshes; the terrain switched off loses its pieces
    CHECK(Test.Loader->TakeRemoved() == TArray<FAssetId>{Meshes[1]});
    Hole.Destroy();
    Test.World->EditUpdate(0.0f);
    CHECK(Test.GetPieces().FindChecked(1).Get<FStaticMeshComponent>().Mesh == Meshes[1]);
    CHECK(Test.GetPieces().FindChecked(MTerrain::ColliderKey).Get<FCollider3DComponent>().HeightMap == Test.Heights);
    CHECK(Test.Loader->TakeRemoved().Num() == 2);

    // A layer gives every chunk a new mesh of the same shape with a layered material, fully rough by its images
    const FAssetId Sand = FAssetId::New();
    Test.Terrain.Edit<FTerrainComponent>().Layers.Add({.BaseColor = Sand, .Tiling = 8.0f});
    Test.World->EditUpdate(0.0f);
    const FAssetId Layered = Test.GetPieces().FindChecked(0).Get<FStaticMeshComponent>().Mesh;
    CHECK(Layered != Meshes[0]);
    const TSharedPtr<const FMeshData> Data = Test.Loader->FindMeshData(Layered);
    REQUIRE(Data.IsValid());
    CHECK(Data->Vertices.Num()
        == Test.Loader->FindMeshData(Test.GetPieces().FindChecked(3).Get<FStaticMeshComponent>().Mesh)->Vertices.Num());
    REQUIRE(Data->Materials.Num() == 1);
    CHECK(Data->Materials[0].Layers == TArray<FMaterialLayer>{{.BaseColor = Sand, .Tiling = 8.0f}});
    CHECK(Data->Materials[0].Roughness == 1.0f);
    CHECK(Data->Materials[0].Metallic == 1.0f);
    CHECK(Test.Loader->TakeRemoved().Num() == 4);
    Test.Terrain.SetActive(false);
    Test.World->EditUpdate(0.0f);
    CHECK(Test.GetPieces().IsEmpty());
}

TEST_CASE("MTerrain in two worlds shares their data, and a change or a world going away leaves the other's")
{
    FTerrainTest Test;
    Test.World->EditUpdate(0.0f);
    TUniquePtr<MWorld> Other = MWorld::Create(nullptr, EWorldKind::Edit, &Test.Session);
    Other->AddSubsystem<MTerrain>(ETickGroup::PrePhysics);
    const MEntity Copy = Other->CreateEntity("Ground");
    Copy.Add<FTransformComponent>();
    Copy.Add<FTerrainComponent>(Test.Terrain.Get<FTerrainComponent>());
    Other->EditUpdate(0.0f);
    TArray<FAssetId> Meshes;
    for (const MEntity Child : Copy.GetChildren())
    {
        if (const FStaticMeshComponent* const Mesh = Child.Find<FStaticMeshComponent>())
        {
            Meshes.Add(Mesh->Mesh);
        }
    }
    REQUIRE(Meshes.Num() == 4);
    CHECK(Meshes.Contains(Test.GetPieces().FindChecked(1).Get<FStaticMeshComponent>().Mesh));

    // A hole in the first world gives it new data; the second keeps all of its own
    const MEntity Hole = Test.World->CreateEntity("Hole");
    Hole.Add<FTransformComponent>().Local.Location = {-350.0f, -350.0f, 0.0f};
    Hole.Add<FAreaComponent>({.Radius = 20.0f, .Use = EAreaUse::Hole});
    Hole.SetParent(Test.Terrain);
    Test.World->EditUpdate(0.0f);
    CHECK(Test.Loader->TakeRemoved().IsEmpty());
    for (const FAssetId Id : Meshes)
    {
        CHECK(Test.Loader->FindMeshData(Id).IsValid());
    }

    // The first world goes with its holed chunk and collider; the second world's data stays until it goes too
    Test.World.Reset();
    CHECK(Test.Loader->TakeRemoved().Num() == 2);
    for (const FAssetId Id : Meshes)
    {
        CHECK(Test.Loader->FindMeshData(Id).IsValid());
    }
    Other.Reset();
    CHECK(Test.Loader->TakeRemoved().Num() == 4);
}

TEST_CASE("MTerrain's collider splits each cell along the same diagonal as the ground it samples and draws")
{
    // A checker of low and high pixels, so the two diagonals of every cell give far apart heights between them
    FTerrainTest Test;
    MPhysics3D& Physics = Test.World->AddSubsystem<MPhysics3D>(ETickGroup::Physics);
    FGrayImage Checker{.Width = 9, .Height = 9};
    for (int32 Index = 0; Index < 81; ++Index)
    {
        Checker.Pixels.Add((Index / 9 + Index % 9) % 2 == 0 ? 0 : 60000);
    }
    const FAssetId CheckerId = FAssetId::New();
    Test.Loader->AddHeightMap(CheckerId, Checker);
    Test.Terrain.Edit<FTerrainComponent>().Heights = CheckerId;
    Test.World->EditUpdate(1.0f / 60.0f);
    Test.World->EditUpdate(1.0f / 60.0f);
    const TSharedPtr<const FGrayImage> Ground = Test.World->Find<MTerrain>()->FindGround(Test.Terrain);
    REQUIRE(Ground.IsValid());
    const FTerrainComponent& Terrain = Test.Terrain.Get<FTerrainComponent>();

    // A ray at points off both diagonals of several cells meets the collider where the ground's samples are
    for (const FVector2 Point : {FVector2{-375.0f, -340.0f}, FVector2{-330.0f, -385.0f}, FVector2{25.0f, 60.0f},
             FVector2{70.0f, 15.0f}, FVector2{230.0f, -160.0f}, FVector2{280.0f, 340.0f}})
    {
        const TOptional<FHit3D> Hit = Physics.CastRay({Point.X, Point.Y, 5000.0f}, {Point.X, Point.Y, -5000.0f});
        REQUIRE(Hit.IsSet());
        CHECK(FMath::Abs(Hit->Point.Z - FTerrainChunks::SampleHeight(*Ground, Terrain.Size, Terrain.HeightRange, Point))
            < 1.0f);
    }
}
