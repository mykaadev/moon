#include "MTerrainTest.h"
#include "ProceduralContent/Carving/Types/CarvingTypes.h"
#include "Terrain/Libraries/LTerrainFillLibrary.h"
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

TEST_CASE("Raise and lower move the ground under the brush by its strength, and fade out toward its edge")
{
    FTerrainGround Ground = MTerrainTest::MakeGround();
    FTerrainBrush Brush;
    Brush.Radius = 1000.0f;
    Brush.Strength = 0.5f;
    MTerrainTest::Sculpt(Ground, Brush, FVector(500.0f, -300.0f, 0.0f), 0.4f);
    const auto Height = [&Ground](float X, float Y) { return LTerrainSurfaceLibrary::SampleHeight(Ground, FVector2(X, Y)); };
    CHECK(Height(500.0f, -300.0f) == doctest::Approx(200.0f));
    CHECK(Height(1200.0f, -300.0f) > 0.0f);
    CHECK(Height(1200.0f, -300.0f) < 200.0f);
    CHECK(Height(1600.0f, -300.0f) == 0.0f);

    Brush.Kind = ETerrainBrush::Lower;
    MTerrainTest::Sculpt(Ground, Brush, FVector(-2000.0f, 2000.0f, 0.0f), 0.4f);
    CHECK(Height(-2000.0f, 2000.0f) == doctest::Approx(-200.0f));

    // Straight up and down leaves the samples in their places
    FTerrainRect Whole;
    Whole.Columns = Ground.Columns;
    Whole.Rows = Ground.Rows;
    CHECK(LTerrainSculptsLibrary::GetReach(*Ground.Sculpt, Whole) == 0.0f);
}

TEST_CASE("Smooth evens out a spike, flatten finds the plane of the stroke, erase takes the sculpt away")
{
    FTerrainGround Ground = MTerrainTest::MakeGround();
    FTerrainBrush Brush;
    Brush.Radius = 300.0f;
    Brush.Strength = 1.0f;
    MTerrainTest::Sculpt(Ground, Brush, FVector::Zero(), 1.0f);
    const auto Height = [&Ground]() { return LTerrainSurfaceLibrary::SampleHeight(Ground, FVector2::Zero()); };
    CHECK(Height() == doctest::Approx(300.0f));

    Brush.Radius = 1000.0f;
    Brush.Kind = ETerrainBrush::Smooth;
    MTerrainTest::Sculpt(Ground, Brush, FVector::Zero(), 0.2f);
    CHECK(Height() > 0.0f);
    CHECK(Height() < 280.0f);

    Brush.Kind = ETerrainBrush::Flatten;
    FTerrainStamp Stamp;
    Stamp.PlanePoint = FVector(0.0f, 0.0f, 50.0f);
    Stamp.Time = 5.0f;
    LTerrainBrushesLibrary::ApplyLine(Ground, Brush, FVector::Zero(), Stamp);
    CHECK(Height() == doctest::Approx(50.0f));

    Brush.Kind = ETerrainBrush::Erase;
    Brush.Radius = 3000.0f;
    MTerrainTest::Sculpt(Ground, Brush, FVector::Zero(), 20.0f);
    CHECK(Height() == 0.0f);
    CHECK(LTerrainSculptsLibrary::GetKey(*Ground.Sculpt) == LTerrainSculptsLibrary::GetKey(FTerrainSculpt(65, 65)));
}

TEST_CASE("Smooth leaves a slope alone, up to the edge of the terrain")
{
    FTerrainGround Ground = MTerrainTest::MakeGround();
    LTerrainFillLibrary::Shape(Ground, [](const FVector& Point) { return FVector(Point.X, Point.Y, Point.X * 0.5f); });
    FTerrainBrush Brush;
    Brush.Kind = ETerrainBrush::Smooth;
    Brush.Radius = 2000.0f;
    Brush.Strength = 1.0f;
    MTerrainTest::Sculpt(Ground, Brush, FVector(3200.0f, 3200.0f, 1600.0f), 1.0f);
    CHECK(LTerrainSurfaceLibrary::GetPoint(Ground, 0, 64).Z == doctest::Approx(1600.0f).epsilon(0.001));
    CHECK(LTerrainSurfaceLibrary::GetPoint(Ground, 0, 60).Z == doctest::Approx(1400.0f).epsilon(0.001));
}

TEST_CASE("A brush that pushes along the ground's normal moves a wall sideways")
{
    FTerrainGround Ground = MTerrainTest::MakeGround();
    LTerrainFillLibrary::Shape(Ground, [](const FVector& Point)
    {
        return FVector(Point.X, Point.Y, LMathLibrary::Clamp(Point.X * 10.0f, 0.0f, 3000.0f));
    });
    FTerrainBrush Brush;
    Brush.Push = ETerrainPush::Normal;
    Brush.Radius = 800.0f;
    const auto FindWall = [&Ground]()
    {
        return LTerrainSurfaceLibrary::Raycast(Ground, FVector(-3000.0f, 0.0f, 1500.0f), FVector::Forward(), 10000.0f);
    };
    const TOptional<float> Before = FindWall();
    MTerrainTest::Sculpt(Ground, Brush, FVector(150.0f, 0.0f, 1500.0f), 1.0f);
    FTerrainRect Whole;
    Whole.Columns = Ground.Columns;
    Whole.Rows = Ground.Rows;
    CHECK(LTerrainSculptsLibrary::GetReach(*Ground.Sculpt, Whole) > 100.0f);

    // A line toward the wall meets it nearer than before, as the wall leans out
    const TOptional<float> After = FindWall();
    REQUIRE(Before.IsSet());
    REQUIRE(After.IsSet());
    CHECK(*After < *Before - 50.0f);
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

TEST_CASE("Lines from afar meet a hill wherever they point, also between its triangles")
{
    FTerrainGround Ground = MTerrainTest::MakeGround();
    LTerrainFillLibrary::Shape(Ground, [](const FVector& Point)
    {
        const float FarSquared = Point.X * Point.X + Point.Y * Point.Y;
        return FVector(Point.X, Point.Y, 900.0f * LMathLibrary::Exp(-FarSquared / 500000.0f));
    });
    const FVector Start(-16526.0f, 0.0f, 5506.264f);
    int32 Missed = 0;
    for (int32 X = -20; X <= 20; ++X)
    {
        for (int32 Y = -20; Y <= 20; ++Y)
        {
            // At samples, along the sides of squares, and between them
            const FVector2 Place(static_cast<float>(X) * 50.0f, static_cast<float>(Y) * 50.0f);
            const FVector Target(Place.X, Place.Y, LTerrainSurfaceLibrary::SampleHeight(Ground, Place));
            const FVector Direction = (Target - Start).GetSafeNormal();
            Missed += LTerrainSurfaceLibrary::Raycast(Ground, Start, Direction, 1.0e8f).IsSet() ? 0 : 1;
        }
    }
    CHECK(Missed == 0);
}

TEST_CASE("An empty sculpt is an empty file")
{
    CHECK(LTerrainSculptsLibrary::ToBytes(FTerrainSculpt()).IsEmpty());
}

TEST_CASE("Code sets heights from a field and carves a river into them")
{
    FTerrainGround Ground = MTerrainTest::MakeGround();
    LTerrainFillLibrary::Shape(Ground, [](const FVector& Point) { return FVector(Point.X, Point.Y, 1000.0f); });
    TArray<FTubePoint> Tube;
    for (const float X : {-5000.0f, 5000.0f})
    {
        FTubePoint Point;
        Point.Location = FVector(X, 0.0f, 900.0f);
        Point.Radius = 400.0f;
        Tube.Add(Point);
    }
    FTerrainCarve River;
    River.Bank = 500.0f;
    FTerrainGround Road = Ground;
    LTerrainFillLibrary::Carve(Ground, Tube, River);
    const auto Height = [](const FTerrainGround& In, float Y) { return LTerrainSurfaceLibrary::SampleHeight(In, FVector2(0.0f, Y)); };
    CHECK(Height(Ground, 0.0f) == doctest::Approx(500.0f));
    CHECK(Height(Ground, 400.0f) == doctest::Approx(900.0f));
    CHECK(Height(Ground, 700.0f) > 900.0f);
    CHECK(Height(Ground, 1000.0f) == doctest::Approx(1000.0f));

    River.bFlat = true;
    LTerrainFillLibrary::Carve(Road, Tube, River);
    CHECK(Height(Road, 0.0f) == doctest::Approx(900.0f));
    CHECK(Height(Road, 300.0f) == doctest::Approx(900.0f));
}
