#include "MTerrainTest.h"
#include "Terrain/Libraries/LTerrainPaintsLibrary.h"
#include "Terrain/Libraries/LTerrainSculptsLibrary.h"
#include "Terrain/Objects/MTerrainRefiner.h"

/** Ground with 33 samples a side, 100 cm apart, whose heights MakeHeight gives for the samples from the middle */
template <typename HeightType>
static FTerrainGround MakeRefinerGround(HeightType&& MakeHeight)
{
    FTerrainGround Ground;
    Ground.Size = FVector2(3200.0f, 3200.0f);
    LTerrainSurfaceLibrary::SetGrid(Ground, 33);
    FTerrainRect Whole;
    Whole.Columns = 33;
    Whole.Rows = 33;
    TArray<FVector> Offsets;
    for (int32 Index = 0; Index < 33 * 33; ++Index)
    {
        Offsets.Add(FVector(0.0f, 0.0f, MakeHeight(Index % 33 - 16, Index / 33 - 16)));
    }
    FTerrainSculpt Sculpt(33, 33);
    LTerrainSculptsLibrary::Write(Sculpt, Whole, Offsets);
    Ground.Sculpt = MakeShared<const FTerrainSculpt>(MoveTemp(Sculpt));
    return Ground;
}

TEST_CASE("Finer ground goes through every point it had, and bends in between")
{
    const FTerrainGround Coarse = MakeRefinerGround([](int32 X, int32 Y)
    {
        return 400.0f * LMathLibrary::Cos(static_cast<float>(X) * 0.5f) * LMathLibrary::Cos(static_cast<float>(Y) * 0.4f);
    });
    CHECK(MTerrainRefiner::GetParts(Coarse, 0.0f) == 1);
    CHECK(MTerrainRefiner::GetParts(Coarse, 100.0f) == 1);
    CHECK(MTerrainRefiner::GetParts(Coarse, 50.0f) == 2);
    FTerrainGround Fine = Coarse;
    MTerrainRefiner Refiner;
    Refiner.Refine(Fine, 25.0f, nullptr);
    REQUIRE(Fine.Columns == 129);
    float Farthest = 0.0f;
    float FarthestCoarse = 0.0f;
    for (int32 Row = 0; Row < 129; ++Row)
    {
        for (int32 Column = 0; Column < 129; ++Column)
        {
            const FVector Point = LTerrainSurfaceLibrary::GetPoint(Fine, Column, Row);
            if (Column % 4 == 0 && Row % 4 == 0)
            {
                CHECK(Point.Equals(LTerrainSurfaceLibrary::GetPoint(Coarse, Column / 4, Row / 4), 0.001f));
            }
            if (Column < 4 || Row < 4 || Column > 124 || Row > 124)
            {
                // Nothing says how the hills go on beyond the edge
                continue;
            }
            const float X = static_cast<float>(Column) * 0.25f - 16.0f;
            const float Y = static_cast<float>(Row) * 0.25f - 16.0f;
            const float True = 400.0f * LMathLibrary::Cos(X * 0.5f) * LMathLibrary::Cos(Y * 0.4f);
            Farthest = LMathLibrary::Max(Farthest, LMathLibrary::Abs(Point.Z - True));
            FarthestCoarse = LMathLibrary::Max(FarthestCoarse,
                LMathLibrary::Abs(LTerrainSurfaceLibrary::SampleHeight(Coarse, FVector2(Point.X, Point.Y)) - True));
        }
    }

    // Much nearer to the hills that the points were taken from than straight triangles are
    CHECK(FarthestCoarse > 15.0f);
    CHECK(Farthest < FarthestCoarse * 0.5f);
}

TEST_CASE("Finer ground stays flat beside a step, and even on a slope")
{
    MTerrainRefiner Refiner;
    FTerrainGround Step = MakeRefinerGround([](int32 X, int32)
    {
        return X > 0 ? 300.0f : 0.0f;
    });
    Refiner.Refine(Step, 25.0f, nullptr);
    FTerrainGround Slope = MakeRefinerGround([](int32 X, int32 Y)
    {
        return static_cast<float>(X) * 20.0f + static_cast<float>(Y) * 7.0f;
    });
    MTerrainRefiner Other;
    Other.Refine(Slope, 25.0f, nullptr);
    for (int32 Column = 0; Column < 129; ++Column)
    {
        const float Height = LTerrainSurfaceLibrary::GetPoint(Step, Column, 40).Z;
        CHECK(Height >= -0.001f);
        CHECK(Height <= 300.001f);
        const float Even = (static_cast<float>(Column) * 0.25f - 16.0f) * 20.0f - 6.0f * 7.0f;
        CHECK(LTerrainSurfaceLibrary::GetPoint(Slope, Column, 40).Z == doctest::Approx(Even).epsilon(0.001));
    }
}

TEST_CASE("A change of the ground is refined where it is, and gives what a new start gives")
{
    const auto MakeFlat = [](int32, int32)
    {
        return 0.0f;
    };
    FTerrainGround Coarse = MakeRefinerGround(MakeFlat);
    MTerrainRefiner Refiner;
    FTerrainGround Fine = Coarse;
    Refiner.Refine(Fine, 25.0f, nullptr);
    CHECK(Refiner.GetTileCount() == 81);
    CHECK_FALSE(LTerrainSculptsLibrary::HasMoved(*Fine.Sculpt));

    // The same again costs nothing
    Fine = Coarse;
    Refiner.Refine(Fine, 25.0f, nullptr);
    CHECK(Refiner.GetTileCount() == 81);

    FTerrainBrush Brush;
    Brush.Radius = 150.0f;
    MTerrainTest::Sculpt(Coarse, Brush, FVector(-800.0f, 800.0f, 0.0f));
    FTerrainSculpt Painted = *Coarse.Sculpt;
    FTerrainRect Spot;
    Spot.Column = 3;
    Spot.Row = 3;
    Spot.Columns = 1;
    Spot.Rows = 1;
    const TArray<float> Whole = {1.0f};
    LTerrainPaintsLibrary::Cover(Painted, Spot, 2, Whole);
    Coarse.Sculpt = MakeShared<const FTerrainSculpt>(MoveTemp(Painted));
    Fine = Coarse;
    Refiner.Refine(Fine, 25.0f, nullptr);
    CHECK(Refiner.GetTileCount() < 81 + 40);
    CHECK(Fine.Sculpt->GetPaint(2, 12, 12) == 255);
    CHECK(Fine.Sculpt->GetPaint(2, 14, 12) == 127);
    CHECK(Fine.Sculpt->GetPaint(2, 16, 12) == 0);
    MTerrainRefiner New;
    FTerrainGround Again = Coarse;
    New.Refine(Again, 25.0f, nullptr);
    CHECK(LTerrainSculptsLibrary::GetKey(*Again.Sculpt) == LTerrainSculptsLibrary::GetKey(*Fine.Sculpt));
}

TEST_CASE("Bodies, pieces and brushes work on the finer ground of a terrain")
{
    MTerrainTest Test;
    const FEntity Terrain = Test.MakeTerrain();
    Terrain.EditComponent<CTerrainComponent>().Resolution = 33;
    Terrain.EditComponent<CTerrainComponent>().GroundDetail = 50.0f;
    Test.Step(3);
    CHECK(Test.Terrains->FindGround(Terrain)->Columns == 129);

    // What brushes make stays on the grid of the heights
    const TResult<FTerrainGround> Sculpted = Test.Sculpts->GetGround(Terrain.GetComponent<CTerrainComponent>());
    REQUIRE(Sculpted.IsOk());
    CHECK(Sculpted->Columns == 33);
    FTerrainGround Ground = *Sculpted;
    FTerrainBrush Brush;
    Brush.Radius = 900.0f;
    MTerrainTest::Sculpt(Ground, Brush, FVector::Zero());
    Test.Sculpts->Show(Terrain, Ground);
    Test.Step(3);
    const float Height = LTerrainSurfaceLibrary::SampleHeight(*Test.Terrains->FindGround(Terrain), FVector2::Zero());
    CHECK(Height > 1.0f);
    CHECK(Test.Terrains->FindHeight(Terrain, FVector2::Zero(), FEntity()).Get(0.0f) == doctest::Approx(Height));

    Terrain.EditComponent<CTerrainComponent>().GroundDetail = 0.0f;
    Test.Step(3);
    CHECK(Test.Terrains->FindGround(Terrain)->Columns == 33);
}
