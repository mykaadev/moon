#include "Terrain/Library/FTerrainChunks.h"

#include <doctest/doctest.h>

// A 9 by 9 image 800 cm across, so its cells are 100 cm, where each pixel's value is its height in centimeters
class FTerrainChunksTest final
{
public: // Functions
    /** Constructor */
    FTerrainChunksTest() { Heights.Pixels.SetNum(Heights.Width * Heights.Height); }

    /** Sets the pixel at Column and Row to Value */
    void Set(int32 Column, int32 Row, uint16 Value) { Heights.Pixels[Row * Heights.Width + Column] = Value; }

    /** The triangles of a level of Mesh, counted from its sections */
    [[nodiscard]] static int32 CountTriangles(const FMeshData& Mesh, int32 Lod)
    {
        int32 Count = 0;
        for (const FMeshSection& Section : Mesh.Sections)
        {
            Count += Section.Lod == Lod ? static_cast<int32>(Section.IndexCount / 3) : 0;
        }
        return Count;
    }

public: // Variables
    /** The heights */
    FGrayImage Heights{.Width = 9, .Height = 9};

    /** The size across */
    FVector2 Size{800.0f, 800.0f};

    /** Black at 0, each step of a pixel one centimeter */
    FVector2 HeightRange{0.0f, 65535.0f};
};

TEST_CASE("FTerrainChunks builds levels of detail with skirts, and an error that grows with the level")
{
    FTerrainChunksTest Test;
    // One bump on a sample that the coarser level skips, where that level's diagonal runs across flat ground
    Test.Set(3, 3, 1000);
    const FMeshData Mesh = FTerrainChunks::Build(Test.Heights, Test.Size, Test.HeightRange, 0, 0, 8);

    // 8 cells a side, then 4: two triangles a cell, and two a skirt step on each of the four edges
    REQUIRE(Mesh.LodErrors.Num() == 2);
    CHECK(FTerrainChunksTest::CountTriangles(Mesh, 0) == 8 * 8 * 2 + 4 * 8 * 2);
    CHECK(FTerrainChunksTest::CountTriangles(Mesh, 1) == 4 * 4 * 2 + 4 * 4 * 2);
    CHECK(Mesh.Vertices.Num() == 9 * 9 + 4 * 9);
    CHECK(Mesh.LodErrors[0] == doctest::Approx(0.0f));
    CHECK(Mesh.LodErrors[1] == doctest::Approx(1000.0f));
    CHECK(Mesh.Warnings.IsEmpty());

    // The edges are flat, so the skirt hangs only its margin, a twentieth of a cell, below the edge
    const FMeshVertex& Corner = Mesh.Vertices[0];
    const FMeshVertex& CornerSkirt = Mesh.Vertices[9 * 9];
    CHECK(CornerSkirt.Position.X == doctest::Approx(Corner.Position.X));
    CHECK(CornerSkirt.Position.Z == doctest::Approx(Corner.Position.Z - 5.0f));

    // The bump's sample: three rows from the back edge, three columns from the right edge
    CHECK(FTerrainChunks::SampleHeight(Test.Heights, Test.Size, Test.HeightRange, {-100.0f, 100.0f})
        == doctest::Approx(1000.0f));
    CHECK(FTerrainChunks::SampleHeight(Test.Heights, Test.Size, Test.HeightRange, {300.0f, -300.0f})
        == doctest::Approx(0.0f));
}

TEST_CASE("FTerrainChunks samples the same surface that its chunks draw, and neighbors share their edges")
{
    FTerrainChunksTest Test;
    for (int32 Row = 0; Row < 9; ++Row)
    {
        for (int32 Column = 0; Column < 9; ++Column)
        {
            Test.Set(Column, Row, static_cast<uint16>((Column * 37 + Row * 91) % 17 * 60));
        }
    }
    REQUIRE(FTerrainChunks::GetChunkCount(9, 4) == 2);
    for (int32 ChunkY = 0; ChunkY < 2; ++ChunkY)
    {
        for (int32 ChunkX = 0; ChunkX < 2; ++ChunkX)
        {
            const FMeshData Mesh = FTerrainChunks::Build(Test.Heights, Test.Size, Test.HeightRange, ChunkX, ChunkY, 4);
            const FVector Origin = FTerrainChunks::GetChunkOrigin(Test.Heights, Test.Size, ChunkX, ChunkY, 4);
            REQUIRE(Mesh.Sections.Num() == 1);
            for (uint32 Index = 0; Index < Mesh.Sections[0].IndexCount; Index += 3)
            {
                const FVector A = Mesh.Vertices[Mesh.Indices[Index]].Position;
                const FVector B = Mesh.Vertices[Mesh.Indices[Index + 1]].Position;
                const FVector C = Mesh.Vertices[Mesh.Indices[Index + 2]].Position;
                if ((A.X == B.X && B.X == C.X) || (A.Y == B.Y && B.Y == C.Y))
                {
                    continue; // a skirt triangle, which stands upright
                }
                const FVector Center = (A + B + C) / 3.0f + Origin;
                CHECK(FMath::Abs(
                          FTerrainChunks::SampleHeight(Test.Heights, Test.Size, Test.HeightRange, {Center.X, Center.Y})
                          - Center.Z)
                    < 0.01f);
                CHECK(FVector::CrossProduct(B - A, C - A).Z < 0.0f); // a front face, in the engine's left-handed axes
            }
        }
    }

    // The right edge of the first chunk is the left edge of the second, sample for sample
    const FMeshData First = FTerrainChunks::Build(Test.Heights, Test.Size, Test.HeightRange, 0, 0, 4);
    const FMeshData Second = FTerrainChunks::Build(Test.Heights, Test.Size, Test.HeightRange, 1, 0, 4);
    const FVector FirstOrigin = FTerrainChunks::GetChunkOrigin(Test.Heights, Test.Size, 0, 0, 4);
    const FVector SecondOrigin = FTerrainChunks::GetChunkOrigin(Test.Heights, Test.Size, 1, 0, 4);
    for (int32 Row = 0; Row <= 4; ++Row)
    {
        CHECK((First.Vertices[Row * 5 + 4].Position + FirstOrigin)
                .Equals(Second.Vertices[Row * 5].Position + SecondOrigin, 0.01f));
    }
}

TEST_CASE("FTerrainChunks leaves hole cells out and keeps a holed chunk at its full level")
{
    FTerrainChunksTest Test;
    // A circle around the center of the cell five columns and five rows in
    const FAreaCapsule Area{.Start = {150.0f, -150.0f}, .End = {150.0f, -150.0f}, .Radius = 10.0f};
    FGrayImage Holed = Test.Heights;
    Holed.Holes = FTerrainChunks::MakeHoles(Test.Heights, Test.Size, TArrayView<const FAreaCapsule>(&Area, 1));
    REQUIRE(Holed.Holes.Num() == 8 * 8);
    for (int32 Cell = 0; Cell < Holed.Holes.Num(); ++Cell)
    {
        CHECK(Holed.IsHole(Cell % 8, Cell / 8) == (Cell == 5 * 8 + 5));
    }
    CHECK(FTerrainChunks::IsHole(Holed, Test.Size, {150.0f, -150.0f}));
    CHECK(!FTerrainChunks::IsHole(Holed, Test.Size, {50.0f, -150.0f}));
    CHECK(!FTerrainChunks::IsHole(Holed, Test.Size, {150.0f, -15000.0f}));

    const FMeshData Mesh = FTerrainChunks::Build(Holed, Test.Size, Test.HeightRange, 0, 0, 8);
    CHECK(Mesh.Sections.Num() == 1);
    CHECK(Mesh.LodErrors.Num() == 1);
    CHECK(FTerrainChunksTest::CountTriangles(Mesh, 0) == 8 * 8 * 2 - 2 + 4 * 8 * 2);
}

TEST_CASE("FTerrainChunks faces a slope away from where it rises")
{
    // Each row one centimeter higher per centimeter toward +X: a slope of 45 degrees
    FTerrainChunksTest Test;
    for (int32 Row = 0; Row < 9; ++Row)
    {
        for (int32 Column = 0; Column < 9; ++Column)
        {
            Test.Set(Column, Row, static_cast<uint16>(Row * 100));
        }
    }
    const FVector Normal = FTerrainChunks::SampleNormal(Test.Heights, Test.Size, Test.HeightRange, {30.0f, 70.0f});
    CHECK(Normal.Equals(FVector{-1.0f, 0.0f, 1.0f}.GetSafeNormal(), 0.001f));
}
