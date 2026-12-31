#include "Physics2D/Components/CBody2DComponent.h"
#include "Physics2D/Components/CCollider2DComponent.h"
#include "Physics2D/Components/COutlines2DComponent.h"
#include "Physics2D/Subsystems/SPhysics2DSubsystem.h"
#include "Tiles/Components/CTileLayerComponent.h"
#include "Tiles/Libraries/LTileLayersLibrary.h"
#include "Tiles/Libraries/LTileOutlinesLibrary.h"
#include "Tiles/Libraries/LTileTextLibrary.h"
#include "Tiles/Types/FTileSet.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"

#include <doctest/doctest.h>

// The outline of the chunk X, Y of Layer
static TSharedPtr<const FOutline2D> MakeOutline(const CTileLayerComponent& Layer, const FTileShapes& Shapes, int32 X, int32 Y)
{
    TArray<TArray<FTile>> Tiles;
    Tiles.SetNum(9);
    FTilesAround Around;
    for (const FTileChunk& Chunk : Layer.Chunks)
    {
        if (LMathLibrary::Abs(Chunk.X - X) <= 1 && LMathLibrary::Abs(Chunk.Y - Y) <= 1)
        {
            const int32 Place = (Chunk.Y - Y + 1) * 3 + Chunk.X - X + 1;
            Tiles[Place].SetNum(FTileChunk::Count);
            LTileTextLibrary::Read(Chunk.Tiles, Tiles[Place]);
            Around.Chunks[Place] = Tiles[Place].GetData();
        }
    }
    return LTileOutlinesLibrary::Make(Around, Shapes, FTileCell(X, Y), Layer.GetCellSize());
}

TEST_CASE("A tile layer is saved as text that says the same again, and one chunk of it is written for a change")
{
    // Every way that a tile can lie, on both sides of the middle of the layer
    CTileLayerComponent Layer;
    TArray<FTileChange> Changes;
    for (int32 Way = 0; Way < 8; ++Way)
    {
        Changes.Add(FTileChange(FTileCell(Way - 4, -1), FTile(7 + Way / 4, (Way & 1) != 0, (Way & 2) != 0, (Way & 4) != 0)));
    }
    CHECK(LTileLayersLibrary::SetTiles(Layer, Changes));
    CHECK(LTileLayersLibrary::FillBox(Layer, FTileCell(-40, 10), FTileCell(40, 11), FTile(3)));
    CHECK(Layer.Chunks.Num() == 6);
    for (const FTileChange& Change : Changes)
    {
        CHECK(LTileLayersLibrary::GetTile(Layer, Change.Cell) == Change.Tile);
    }
    CHECK(LTileLayersLibrary::GetTile(Layer, FTileCell(-41, 10)).IsEmpty());
    CHECK(LTileLayersLibrary::GetTile(Layer, FTileCell(40, 11)) == FTile(3));

    // The format of the files, which people read too
    const FTile Cells[] = {FTile(), FTile(), FTile(12), FTile(12), FTile(12), FTile(5, true, false, true), FTile(1, false, true), FTile()};
    const FString Text = LTileTextLibrary::Write(Cells);
    CHECK(Text == "2*0 3*12 5xt 1y");
    FTile Read[8];
    LTileTextLibrary::Read(Text, Read);
    CHECK(TArrayView<const FTile>(Read).Slice(0, 8).Num() == 8);
    for (int32 Index = 0; Index < 8; ++Index)
    {
        CHECK(Read[Index] == Cells[Index]);
    }

    // An area ends at other tiles, and an empty one at the box that it is looked for in
    CHECK(LTileLayersLibrary::FindArea(Layer, FTileCell(0, 10), FTileCell(), FTileCell(), 1000).Num() == 162);
    CHECK(LTileLayersLibrary::FindArea(Layer, FTileCell(0, 5), FTileCell(-10, -20), FTileCell(9, 9), 1000).Num() == 20 * 30 - 8);

    // What is emptied is not kept
    CHECK(LTileLayersLibrary::FillBox(Layer, FTileCell(-64, -32), FTileCell(63, 31), FTile()));
    CHECK(Layer.Chunks.IsEmpty());
}

TEST_CASE("Neighboring tiles are solid as one: a long floor is a few sides, which bodies slide over and fall through when it goes")
{
    // Tile 1 is whole, 2 a slope up to the right, and 3 the top of a platform
    FTileSet Set;
    FTileInfo& Whole = Set.Tiles.Emplace();
    Whole.Tile = 1;
    FTileInfo& Slope = Set.Tiles.Emplace();
    Slope.Tile = 2;
    Slope.Solid = ETileSolid::Outline;
    Slope.Points = {FVector2(0.0f, 0.0f), FVector2(1.0f, 1.0f), FVector2(1.0f, 0.0f)};
    FTileInfo& Platform = Set.Tiles.Emplace();
    Platform.Tile = 3;
    Platform.bOneWay = true;
    const FTileShapes Shapes = FTileShapes(Set);

    CTileLayerComponent Layer;
    LTileLayersLibrary::FillBox(Layer, FTileCell(0, 0), FTileCell(999, 2), FTile(1));
    int32 Sides = 0;
    for (const FTileChunk& Chunk : Layer.Chunks)
    {
        const TSharedPtr<const FOutline2D> Outline = MakeOutline(Layer, Shapes, Chunk.X, Chunk.Y);
        Sides += Outline.IsValid() ? Outline->Sides.Num() : 0;
    }
    CHECK(Sides == Layer.Chunks.Num() * 2 + 2);

    // A hill in a small layer: its slopes, one of them the other mirrored, meet the ground without a side in between
    CTileLayerComponent Hill;
    LTileLayersLibrary::FillBox(Hill, FTileCell(0, 0), FTileCell(63, 0), FTile(1));
    const FTileChange Changes[] = {FTileChange(FTileCell(20, 1), FTile(2)), FTileChange(FTileCell(21, 1), FTile(2).Mirrored()),
        FTileChange(FTileCell(25, 3), FTile(3)), FTileChange(FTileCell(26, 3), FTile(3))};
    LTileLayersLibrary::SetTiles(Hill, Changes);
    const TSharedPtr<const FOutline2D> Left = MakeOutline(Hill, Shapes, 0, 0);
    REQUIRE(Left.IsValid());

    // The floor below, its left end, the ground before and after the hill, its two slopes, and the platform's top
    CHECK(Left->Sides.Num() == 7);

    // A body that falls onto the floor and slides over the border of two chunks without a bump
    MSession Session;
    const TUniquePtr<MWorld> World = MWorld::Create(nullptr, EWorldType::Game, &Session);
    SPhysics2DSubsystem& Physics = World->AddSubsystem<SPhysics2DSubsystem>(ETickGroup::Physics);
    CSceneSettingsComponent& Scene = World->CreateEntity("World Settings").AddComponent<CSceneSettingsComponent>();
    Scene.Plane = EScenePlane::Side;
    Scene.Gravity = FVector(0.0f, 0.0f, -980.0f);
    const FEntity Ground = World->CreateEntity("Ground");
    Ground.AddComponent<CTransformComponent>();
    COutlines2DComponent& Outlines = Ground.AddComponent<COutlines2DComponent>();
    Outlines.Friction = 0.0f;
    Outlines.Pieces = {Left, MakeOutline(Hill, Shapes, 1, 0)};
    const FEntity Box = World->CreateEntity("Box");
    Box.AddComponent<CTransformComponent>().Local.Location = FVector(0.0f, 3000.0f, 130.0f);
    CBody2DComponent& Body = Box.AddComponent<CBody2DComponent>();
    Body.Velocity = FVector2(400.0f, 0.0f);
    CCollider2DComponent& Collider = Box.AddComponent<CCollider2DComponent>();
    Collider.Shape = ECollider2DShape::Box;
    Collider.Size = FVector2(40.0f, 40.0f);
    const auto Step = [&World](int32 Steps)
    {
        for (int32 Index = 0; Index < Steps; ++Index)
        {
            World->FixedUpdate(1.0f / 60.0f);
        }
    };
    const auto GetPlace = [&Box]() { return Box.GetComponent<CTransformComponent>().Local.Location; };
    Step(90);
    CHECK(GetPlace().Y > 3500.0f);
    CHECK(GetPlace().Z == doctest::Approx(120.0f).epsilon(0.01));
    CHECK(Box.GetComponent<CBody2DComponent>().Velocity.X == doctest::Approx(400.0f).epsilon(0.01));
    CHECK(Physics.IsTouching(Ground, Box));

    // Another piece under it takes over its touch. Without one it falls
    const auto SetPiece = [&Ground](const TSharedPtr<const FOutline2D>& Piece) { Ground.EditComponent<COutlines2DComponent>().Pieces[1] = Piece; };
    SetPiece(MakeOutline(Hill, Shapes, 1, 0));
    Step(1);
    CHECK(Physics.IsTouching(Ground, Box));
    SetPiece(nullptr);
    Step(30);
    CHECK_FALSE(Physics.IsTouching(Ground, Box));
    CHECK(GetPlace().Z < 50.0f);
}
