#include "MTerrainTest.h"
#include "ProceduralContent/Carving/Types/CarvingTypes.h"
#include "Terrain/Libraries/LTerrainSculptsLibrary.h"

TEST_CASE("A sculpt keeps its moved samples through a file, shares unchanged tiles, and drops empty ones")
{
    FTerrainSculpt Sculpt(65, 65);
    FTerrainRect Rect;
    Rect.Column = 14;
    Rect.Row = 3;
    Rect.Columns = 4;
    Rect.Rows = 2;
    TArray<FVector> Offsets;
    Offsets.SetNum(8, FVector(0.0f, 0.0f, 5.0f));
    LTerrainSculptsLibrary::Write(Sculpt, Rect, Offsets);
    CHECK(Sculpt.GetOffset(14, 3).Z == 5.0f);
    CHECK(Sculpt.GetOffset(17, 4).Z == 5.0f);
    CHECK(Sculpt.GetOffset(18, 4).Z == 0.0f);
    CHECK(Sculpt.GetTile(40, 40) == nullptr);
    CHECK(LTerrainSculptsLibrary::GetReach(Sculpt, Rect) == 0.0f);

    // Only the tile that changes is new
    FTerrainSculpt Changed = Sculpt;
    Rect.Columns = 1;
    const TArray<FVector> Two = {FVector(3.0f, 0.0f, 0.0f), FVector(0.0f, 0.0f, 1.0f)};
    LTerrainSculptsLibrary::Write(Changed, Rect, Two);
    CHECK(Changed.GetTile(14, 3) != Sculpt.GetTile(14, 3));
    CHECK(Changed.GetTile(17, 3) == Sculpt.GetTile(17, 3));
    CHECK(LTerrainSculptsLibrary::GetReach(Changed, Rect) == doctest::Approx(3.0f));
    CHECK(LTerrainSculptsLibrary::GetKey(Changed) != LTerrainSculptsLibrary::GetKey(Sculpt));

    for (const FTerrainSculpt* const Each : {&Sculpt, &Changed})
    {
        const TArray<uint8> Bytes = LTerrainSculptsLibrary::ToBytes(*Each);
        const TResult<FTerrainSculpt> Read = LTerrainSculptsLibrary::FromBytes(Bytes);
        REQUIRE(Read.IsOk());
        CHECK(Read->Columns == 65);
        CHECK(LTerrainSculptsLibrary::GetKey(*Read) == LTerrainSculptsLibrary::GetKey(*Each));
        TArray<uint8> Cut = Bytes;
        Cut.SetNum(Bytes.Num() - 3);
        CHECK(LTerrainSculptsLibrary::FromBytes(Cut).IsError());
    }

    // Nothing moved leaves no tile
    Rect.Columns = 4;
    Offsets.Clear();
    Offsets.SetNum(8);
    LTerrainSculptsLibrary::Write(Sculpt, Rect, Offsets);
    CHECK(LTerrainSculptsLibrary::GetKey(Sculpt) == LTerrainSculptsLibrary::GetKey(FTerrainSculpt(65, 65)));
}

TEST_CASE("A line finds the ground, misses beside it, and passes through a hole")
{
    FTerrainGround Ground = MTerrainTest::MakeGround();
    const FVector Down(0.0f, 0.0f, -1.0f);
    const TOptional<float> Hit = LTerrainSurfaceLibrary::Raycast(Ground, FVector(130.0f, -70.0f, 500.0f), Down, 10000.0f);
    REQUIRE(Hit.IsSet());
    CHECK(*Hit == doctest::Approx(500.0f));
    CHECK_FALSE(LTerrainSurfaceLibrary::Raycast(Ground, FVector(130.0f, -70.0f, 500.0f), Down, 400.0f).IsSet());
    CHECK_FALSE(LTerrainSurfaceLibrary::Raycast(Ground, FVector(3300.0f, 0.0f, 500.0f), Down, 10000.0f).IsSet());

    // Along a line between samples, where the triangles meet
    CHECK(LTerrainSurfaceLibrary::Raycast(Ground, FVector(100.0f, 0.0f, 500.0f), Down, 10000.0f).IsSet());

    FAreaCapsule Area;
    Area.Radius = 400.0f;
    TArray<uint8> Holes = LTerrainSurfaceLibrary::MakeHoles(Ground, TArrayView<const FAreaCapsule>(&Area, 1));
    REQUIRE_FALSE(Holes.IsEmpty());
    Ground.Holes = MakeShared<const TArray<uint8>>(MoveTemp(Holes));
    CHECK_FALSE(LTerrainSurfaceLibrary::Raycast(Ground, FVector(30.0f, -70.0f, 500.0f), Down, 10000.0f).IsSet());
    CHECK(LTerrainSurfaceLibrary::Raycast(Ground, FVector(930.0f, -70.0f, 500.0f), Down, 10000.0f).IsSet());
}
