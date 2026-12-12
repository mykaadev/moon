#include "Components/Data/Components.h"
#include "Rendering/Library/FRenderFrames.h"
#include "Rendering/Library/FSpriteBatches.h"
#include "World/FScenePlane.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// A sprite entity at Place on the plane, with Texture and DrawOrder
static MEntity AddSprite(MWorld& World, FAssetId Texture, FVector2 Place, int32 DrawOrder)
{
    const MEntity Entity = World.CreateEntity("Sprite");
    FTransformComponent& Transform = Entity.Add<FTransformComponent>();
    Transform.Local.Location = FScenePlane{}.FromPlane(Place);
    Entity.Add<FSpriteComponent>({.Texture = Texture, .DrawOrder = DrawOrder});
    return Entity;
}

TEST_CASE("Sprites of one draw order gather by texture, so a frame draws in as few batches as it can")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FAssetId Rock = FAssetId::Parse("8cf913e2-72b4-4c3a-9218-093f128ead01").GetValue();
    const FAssetId Ore = FAssetId::Parse("1cf913e2-72b4-4c3a-9218-093f128ead02").GetValue();
    for (int32 Index = 0; Index < 6; ++Index)
    {
        AddSprite(*World, Index % 2 == 0 ? Rock : Ore, {static_cast<float>(Index) * 100.0f, 0.0f}, 10);
    }
    AddSprite(*World, Rock, {0.0f, 0.0f}, 20);
    World->RefreshTransforms();
    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr, nullptr);
    REQUIRE(Frame.Sprites.Num() == 7);
    const TArray<FSpriteBatch> Batches = FSpriteBatches::MakeBatches(Frame.Sprites);
    REQUIRE(Batches.Num() == 3);
    CHECK(Batches[0].Count == 3);
    CHECK(Batches[1].Count == 3);
    CHECK(Batches[2].First == 6);
}

TEST_CASE("A scene that sorts by height draws sprites lower on the screen on top")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FAssetId Tree = FAssetId::Parse("8cf913e2-72b4-4c3a-9218-093f128ead01").GetValue();
    const MEntity Settings = World->CreateEntity("World Settings");
    Settings.Add<FSceneSettingsComponent>({.SpriteSort = ESpriteSort::DrawOrderThenHeight});
    AddSprite(*World, Tree, {0.0f, -300.0f}, 0);
    AddSprite(*World, Tree, {0.0f, 500.0f}, 0);
    AddSprite(*World, Tree, {0.0f, 100.0f}, 0);
    World->RefreshTransforms();
    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr, nullptr);
    REQUIRE(Frame.Sprites.Num() == 3);
    CHECK(Frame.Sprites[0].Center.Y == 500.0f);
    CHECK(Frame.Sprites[1].Center.Y == 100.0f);
    CHECK(Frame.Sprites[2].Center.Y == -300.0f);
}

TEST_CASE("A sprite's quad has its corners turned with it, its tint, and its region's texture coordinates")
{
    const FCameraView Camera = FCameraView::FacingPlane(FScenePlane{}, {0.0f, 0.0f}, 1.0f);
    const FRenderSprite Sprite{.Center = {0.0f, 0.0f},
        .Size = {100.0f, 50.0f},
        .Angle = 0.0f,
        .Tint = FColor::FromHex(0x102030),
        .RegionPosition = {64.0f, 0.0f},
        .RegionSize = {64.0f, 64.0f}};
    TArray<FRenderVertex> Vertices;
    TArray<int32> Indices;
    FSpriteBatches::AddQuad(Vertices, Indices, Sprite, Camera, {800.0f, 600.0f}, {256.0f, 64.0f});
    REQUIRE(Vertices.Num() == 4);
    CHECK(Indices.Num() == 6);
    CHECK(Vertices[0].Position.X == doctest::Approx(350.0f));
    CHECK(Vertices[0].Position.Y == doctest::Approx(275.0f));
    CHECK(Vertices[0].TextureCoordinate.X == doctest::Approx(0.25f));
    CHECK(Vertices[2].TextureCoordinate.X == doctest::Approx(0.5f));
    CHECK(Vertices[2].TextureCoordinate.Y == doctest::Approx(1.0f));
    CHECK(Vertices[1].Color == FColor::FromHex(0x102030));

    // A quarter turn counterclockwise puts the sprite's right side at the top of the screen
    Vertices.SetNum(0);
    FSpriteBatches::AddQuad(Vertices, Indices,
        {.Center = {0.0f, 0.0f}, .Size = {100.0f, 50.0f}, .Angle = FMath::Pi * 0.5f}, Camera, {800.0f, 600.0f},
        {1.0f, 1.0f});
    CHECK(Vertices[1].Position.Y == doctest::Approx(250.0f));
    CHECK(Vertices[1].Position.X == doctest::Approx(375.0f));
}
