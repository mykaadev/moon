#include "Assets/MAssetKinds.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Components/Data/Components.h"
#include "Components/Library/FGeneratedChildren.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"
#include "Terrain/Components/TerrainComponents.h"
#include "Terrain/Library/FAreas.h"
#include "Terrain/Library/FScatterRules.h"
#include "Terrain/Library/FTerrainChunks.h"
#include "Terrain/MScatter.h"
#include "Terrain/MTerrain.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// Terrains and scatters for the tests: 64 by 64 cells of one meter, flat or rising at 45 degrees
class FScatterTest final
{
public: // Functions
    /** A height image of 65 by 65 samples, flat, or rising one cell's width per cell along its rows */
    [[nodiscard]] static FGrayImage MakeHeights(bool bSlope)
    {
        FGrayImage Image{.Width = 65, .Height = 65};
        Image.Pixels.SetNum(65 * 65);
        for (int32 Index = 0; Index < Image.Pixels.Num(); ++Index)
        {
            Image.Pixels[Index] = bSlope ? static_cast<uint16>((Index % 65) * 1023) : 0;
        }
        return Image;
    }

    /** A scatter over the whole terrain with one mesh kind, Density per square meter */
    [[nodiscard]] static FScatterComponent MakeScatter(float Density)
    {
        return {.Size = {Size, Size}, .Density = Density, .Seed = 5, .Meshes = {{.Mesh = Rock}}};
    }

    /** The meshes Settings places over Heights, with the scatter at the terrain's center */
    [[nodiscard]] static TArray<FScatterPoint> Place(
        const FScatterComponent& Settings, const FGrayImage& Heights, TArrayView<const FAreaCapsule> Clear = {})
    {
        return FScatterRules::Place(
            Settings, FTransform::Identity(), Heights, {Size, Size}, {0.0f, 65535.0f / 1023.0f * 100.0f}, Clear, 1.0f)
            .Points;
    }

    /** The key and local transform of each mesh Scatter placed, in key order */
    [[nodiscard]] static TArray<FScatterPoint> GetMeshes(MEntity Scatter)
    {
        TArray<FScatterPoint> Meshes;
        for (const MEntity Child : Scatter.GetChildren())
        {
            if (const FGeneratedComponent* const Generated = Child.Find<FGeneratedComponent>())
            {
                Meshes.Add({.Key = Generated->Key, .Transform = Child.Get<FTransformComponent>().Local});
            }
        }
        Meshes.Sort([](const FScatterPoint& Left, const FScatterPoint& Right)
        {
            return Left.Key < Right.Key;
        });
        return Meshes;
    }

public: // Variables
    /** The terrain's width, in centimeters */
    static constexpr float Size = 6400.0f;

    /** The mesh every scatter places */
    static inline const FAssetId Rock = FAssetId::New();
};

// An Edit world with the terrain and scatter subsystems, a flat terrain and a scatter at Origin
class FScatterWorld final
{
public: // Functions
    /** Constructor */
    explicit FScatterWorld(const FVector& Origin)
        : Registry(MAssetRegistry::Create("ScatterTests-NoContent", FTestRegistries::GetLinked().Get<MAssetKinds>()).StealValue()),
          Loader(MakeUnique<MAssetLoader>(*Registry, nullptr)),
          World(MWorld::Create(nullptr, EWorldKind::Edit, &Session))
    {
        Session.Seed(*Loader);
        World->AddSubsystem<MTerrain>(ETickGroup::PrePhysics);
        World->AddSubsystem<MScatter>(ETickGroup::PrePhysics);
        Loader->AddHeightMap(Heights, FScatterTest::MakeHeights(false));
        Terrain = World->CreateEntity("Ground");
        Terrain.Add<FTransformComponent>().Local.Location = Origin;
        Terrain.Add<FTerrainComponent>({.Heights = Heights, .Size = {FScatterTest::Size, FScatterTest::Size}});
        Scatter = World->CreateEntity("Rocks");
        Scatter.Add<FTransformComponent>().Local.Location = Origin;
        Scatter.Add<FScatterComponent>(FScatterTest::MakeScatter(0.5f));
        Area = World->CreateEntity("Base");
        Area.Add<FTransformComponent>().Local.Location = Origin + FVector{1000.0f, 1000.0f, 0.0f};
        Area.Add<FAreaComponent>({.Radius = 500.0f, .Falloff = 200.0f});
    }

public: // Variables
    /** An empty index of assets, for the loader */
    TUniquePtr<MAssetRegistry> Registry;

    /** Holds the heights and the ground made from them */
    TUniquePtr<MAssetLoader> Loader;

    /** The session the subsystems find the loader in */
    MSession Session;

    /** The world */
    TUniquePtr<MWorld> World;

    /** The height map's id */
    FAssetId Heights = FAssetId::New();

    /** The terrain, the scatter and a Clear area */
    MEntity Terrain;
    MEntity Scatter;
    MEntity Area;
};

TEST_CASE(
    "MScatter places the same meshes for the same seed anywhere, and moving an area only touches the cells near it")
{
    FScatterWorld Here(FVector::Zero());
    FScatterWorld Far({1000000.0f, -1000000.0f, 0.0f});
    Here.World->EditUpdate(0.0f);
    Far.World->EditUpdate(0.0f);
    const TArray<FScatterPoint> Placed = FScatterTest::GetMeshes(Here.Scatter);
    CHECK(Placed.Num() > 1500);
    CHECK(FScatterTest::GetMeshes(Far.Scatter) == Placed);

    // Nothing changed, nothing placed again
    Here.World->EditUpdate(0.0f);
    CHECK(FScatterTest::GetMeshes(Here.Scatter) == Placed);

    // The area moves 2 meters: only cells near where it was or is change, and the others keep their entities
    const TArray<MEntity> Before = FGeneratedChildren::Gather(Here.Scatter);
    Here.Area.Edit<FTransformComponent>().Local.Location.X += 200.0f;
    Here.World->EditUpdate(0.0f);
    const TArray<FScatterPoint> Moved = FScatterTest::GetMeshes(Here.Scatter);
    TArray<uint64> Changed;
    for (const TArray<FScatterPoint>* List : {&Placed, &Moved})
    {
        for (const FScatterPoint& Mesh : *List)
        {
            if (!Placed.Contains(Mesh) || !Moved.Contains(Mesh))
            {
                Changed.AddUnique(Mesh.Key);
            }
        }
    }
    MESSAGE("Moving the area changed ", Changed.Num(), " of ", Placed.Num(), " meshes");
    CHECK(Changed.Num() > 0);
    CHECK(Changed.Num() < Placed.Num() / 10);
    int32 Kept = 0;
    for (const MEntity Mesh : Before)
    {
        Kept += Mesh.IsValid() ? 1 : 0;
    }
    CHECK(Kept >= Placed.Num() - Changed.Num());
    // 100 cm over the square root of the density 0.5, snapped down to a power of two
    const float Cell = 128.0f;
    for (const uint64 Key : Changed)
    {
        const FVector2 Center{(static_cast<float>(static_cast<int32>(Key >> 32)) + 0.5f) * Cell,
            (static_cast<float>(static_cast<int32>(Key & 0xFFFFFFFFu)) + 0.5f) * Cell};
        CHECK(FVector2::Distance(Center, {1100.0f, 1000.0f}) < 100.0f + 500.0f + 200.0f + Cell);
    }

    // A hole cut into the terrain is left empty, as the terrain's ground has it
    const MEntity Cave = Here.World->CreateEntity("Cave");
    Cave.Add<FTransformComponent>().Local.Location = {-1500.0f, 0.0f, 0.0f};
    Cave.Add<FAreaComponent>({.Radius = 800.0f, .Use = EAreaUse::Hole});
    Cave.SetParent(Here.Terrain);
    Here.World->EditUpdate(0.0f);
    const TSharedPtr<const FGrayImage> Ground = Here.World->Find<MTerrain>()->FindGround(Here.Terrain);
    REQUIRE(Ground.IsValid());
    REQUIRE(Ground->HasHoles());
    const TArray<FScatterPoint> AroundCave = FScatterTest::GetMeshes(Here.Scatter);
    CHECK(AroundCave.Num() < Moved.Num() - 100);
    for (const FScatterPoint& Mesh : AroundCave)
    {
        CHECK(!FTerrainChunks::IsHole(
            *Ground, {FScatterTest::Size, FScatterTest::Size}, {Mesh.Transform.Location.X, Mesh.Transform.Location.Y}));
    }

    // Switched off, the scatter takes its meshes away
    Here.Scatter.SetActive(false);
    Here.World->EditUpdate(0.0f);
    CHECK(FScatterTest::GetMeshes(Here.Scatter).IsEmpty());
}

TEST_CASE("FScatterRules places Density meshes per square meter, times its rules, away from Clear areas and holes")
{
    const FGrayImage Flat = FScatterTest::MakeHeights(false);
    const FGrayImage Slope = FScatterTest::MakeHeights(true);

    // The count follows the density over the 4096 square meters, and the same seed places the same meshes
    const TArray<FScatterPoint> Plain = FScatterTest::Place(FScatterTest::MakeScatter(1.0f), Flat);
    CHECK(static_cast<float>(Plain.Num()) == doctest::Approx(4096.0f).epsilon(0.1));
    const TArray<FScatterPoint> Again = FScatterTest::Place(FScatterTest::MakeScatter(1.0f), Flat);
    REQUIRE(Again.Num() == Plain.Num());
    CHECK(Again[100].Key == Plain[100].Key);
    CHECK(Again[100].Transform == Plain[100].Transform);

    // A little more density keeps the cells, so every mesh stays where it was and a few are added
    const TArray<FScatterPoint> Denser = FScatterTest::Place(FScatterTest::MakeScatter(1.1f), Flat);
    CHECK(Denser.Num() > Plain.Num());
    int32 Kept = 0;
    for (const FScatterPoint& Point : Plain)
    {
        const FScatterPoint* Same = Denser.FindByPredicate([&Point](const FScatterPoint& Other)
        {
            return Other.Key == Point.Key;
        });
        Kept += Same != nullptr && Same->Transform == Point.Transform ? 1 : 0;
    }
    CHECK(Kept == Plain.Num());

    // A factor of 4 places 4 times as many
    FScatterComponent Boosted = FScatterTest::MakeScatter(1.0f);
    Boosted.Rules.Add({.Kind = EScatterRule::Slope, .Range = {0.0f, 90.0f}, .Factor = {4.0f, 4.0f}});
    CHECK(FScatterRules::GetMaxBoost(Boosted.Rules) == doctest::Approx(4.0f));
    CHECK(static_cast<float>(FScatterTest::Place(Boosted, Flat).Num())
        == doctest::Approx(4.0f * static_cast<float>(Plain.Num())).epsilon(0.1));

    // A slope rule leaves out ground steeper than its range, and blends its factor across it
    CHECK(FScatterRules::Evaluate(
              {.Kind = EScatterRule::Slope, .Range = {0.0f, 30.0f}, .Factor = {1.0f, 3.0f}}, 40.0f, {}, 1)
        == 0.0f);
    CHECK(FScatterRules::Evaluate(
              {.Kind = EScatterRule::Slope, .Range = {0.0f, 30.0f}, .Factor = {1.0f, 3.0f}}, 15.0f, {}, 1)
        == doctest::Approx(2.0f));
    FScatterComponent Gentle = FScatterTest::MakeScatter(1.0f);
    Gentle.Rules.Add({.Kind = EScatterRule::Slope, .Range = {0.0f, 30.0f}});
    CHECK(FScatterTest::Place(Gentle, Slope).IsEmpty());
    Gentle.Rules[0].Range = {0.0f, 60.0f};
    CHECK(FScatterTest::Place(Gentle, Slope).Num() > 3000);

    // Noise thins the meshes the same way each time
    FScatterComponent Clumped = FScatterTest::MakeScatter(1.0f);
    Clumped.Rules.Add(
        {.Kind = EScatterRule::Noise, .Range = {0.0f, 1.0f}, .Factor = {0.0f, 1.0f}, .NoiseSize = 1000.0f});
    const TArray<FScatterPoint> Clumps = FScatterTest::Place(Clumped, Flat);
    CHECK(Clumps.Num() < Plain.Num() * 3 / 4);
    CHECK(FScatterTest::Place(Clumped, Flat).Num() == Clumps.Num());

    // A Clear area is left empty, and thinner over its falloff
    const FAreaCapsule Base{.Radius = 1000.0f, .Falloff = 500.0f};
    const TArray<FScatterPoint> Cleared =
        FScatterTest::Place(FScatterTest::MakeScatter(1.0f), Flat, TArrayView<const FAreaCapsule>(&Base, 1));
    int32 InFalloff = 0;
    for (const FScatterPoint& Point : Cleared)
    {
        const float Distance = FAreas::SignedDistance(Base, {Point.Transform.Location.X, Point.Transform.Location.Y});
        CHECK(Distance > 0.0f);
        InFalloff += Distance < 500.0f ? 1 : 0;
    }
    CHECK(InFalloff > 0);
    CHECK(static_cast<float>(InFalloff) < 0.75f * 1.0e-4f * FMath::Pi * (1500.0f * 1500.0f - 1000.0f * 1000.0f));

    // Hole cells get none
    const FAreaCapsule Cave{.Start = {-1500.0f, 0.0f}, .End = {-1500.0f, 0.0f}, .Radius = 800.0f};
    FGrayImage HoledFlat = Flat;
    HoledFlat.Holes = FTerrainChunks::MakeHoles(
        Flat, {FScatterTest::Size, FScatterTest::Size}, TArrayView<const FAreaCapsule>(&Cave, 1));
    REQUIRE(HoledFlat.HasHoles());
    const TArray<FScatterPoint> Holed = FScatterTest::Place(FScatterTest::MakeScatter(1.0f), HoledFlat);
    CHECK(Holed.Num() < Plain.Num() - 100);
    for (const FScatterPoint& Point : Holed)
    {
        CHECK(!FTerrainChunks::IsHole(HoledFlat, {FScatterTest::Size, FScatterTest::Size},
            {Point.Transform.Location.X, Point.Transform.Location.Y}));
    }
}

TEST_CASE("FAreas::Reaches counts the radius and falloff, and FTerrainChunks::IsOnTerrain includes the edges")
{
    const FVector2 Size{1000.0f, 1000.0f};
    CHECK(FAreas::Reaches({.Start = {600.0f, 0.0f}, .End = {700.0f, 0.0f}, .Radius = 50.0f, .Falloff = 50.0f}, Size));
    CHECK_FALSE(
        FAreas::Reaches({.Start = {700.0f, 0.0f}, .End = {800.0f, 0.0f}, .Radius = 50.0f, .Falloff = 50.0f}, Size));
    CHECK(FAreas::Reaches({.Start = {-900.0f, 0.0f}, .End = {900.0f, 0.0f}, .Radius = 10.0f}, Size));
    CHECK(FTerrainChunks::IsOnTerrain(Size, {500.0f, -500.0f}));
    CHECK_FALSE(FTerrainChunks::IsOnTerrain(Size, {500.1f, 0.0f}));
}
