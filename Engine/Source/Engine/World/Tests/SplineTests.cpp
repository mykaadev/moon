#include "World/Splines/Components/CSplineComponent.h"
#include "World/Splines/Objects/MSplinePath.h"
#include "World/Splines/Types/FSplinePoint.h"

#include <doctest/doctest.h>

TEST_CASE("A spline goes through its points, in bends that do not overshoot")
{
    CSplineComponent Spline;
    Spline.Points = {FSplinePoint(FVector(0.0f, 0.0f, 0.0f), 200.0f), FSplinePoint(FVector(1000.0f, 0.0f, 0.0f), 400.0f),
        FSplinePoint(FVector(1000.0f, 1000.0f, 100.0f), 600.0f)};
    const MSplinePath Path(Spline);
    REQUIRE_FALSE(Path.IsEmpty());
    CHECK(Path.GetLength() > 1900.0f);
    CHECK(Path.GetLength() < 2100.0f);
    for (const FSplinePoint& Point : Spline.Points)
    {
        const FSplinePlace Nearest = Path.FindNearest(Point.Location);
        CHECK(Nearest.Location.Equals(Point.Location, 0.1f));
        CHECK(Nearest.Width == doctest::Approx(Point.Width).epsilon(0.001));
    }
    CHECK(Path.FindNearest(FVector(1000.0f, 0.0f, 0.0f)).Point == doctest::Approx(1.0f));
    FVector Low;
    FVector High;
    Path.GetBounds(Low, High);
    CHECK(High.X < 1000.0f + 300.0f + 150.0f);
    CHECK(Low.Y > -300.0f - 150.0f);
}

TEST_CASE("Places along a spline are even, and stop at its ends")
{
    CSplineComponent Spline;
    Spline.Points = {FSplinePoint(FVector(0.0f, 0.0f, 0.0f)), FSplinePoint(FVector(1000.0f, 0.0f, 0.0f))};
    const MSplinePath Path(Spline);
    CHECK(Path.GetLength() == doctest::Approx(1000.0f));
    CHECK(Path.GetPlace(250.0f).Location.Equals(FVector(250.0f, 0.0f, 0.0f), 0.1f));
    CHECK(Path.GetPlace(-50.0f).Location.Equals(FVector(0.0f, 0.0f, 0.0f), 0.1f));
    CHECK(Path.GetPlace(5000.0f).Location.Equals(FVector(1000.0f, 0.0f, 0.0f), 0.1f));
    CHECK(Path.GetPlace(500.0f).Direction.Equals(FVector::Forward(), 0.001f));
}

TEST_CASE("A corner turns sharply, and a closed spline comes back to its start")
{
    CSplineComponent Spline;
    Spline.Points = {FSplinePoint(FVector(0.0f, 0.0f, 0.0f)), FSplinePoint(FVector(1000.0f, 0.0f, 0.0f)),
        FSplinePoint(FVector(1000.0f, 1000.0f, 0.0f)), FSplinePoint(FVector(0.0f, 1000.0f, 0.0f))};
    for (FSplinePoint& Point : Spline.Points)
    {
        Point.bCorner = true;
    }
    Spline.bClosed = true;
    const MSplinePath Square(Spline);
    CHECK(Square.GetLength() == doctest::Approx(4000.0f));
    CHECK(Square.GetPlaces().Num() == 5);
    CHECK(Square.GetPlace(3500.0f).Location.Equals(FVector(0.0f, 500.0f, 0.0f), 0.1f));
    for (FSplinePoint& Point : Spline.Points)
    {
        Point.bCorner = false;
    }
    CHECK(MSplinePath(Spline).GetLength() > 4000.0f);
}

TEST_CASE("Seen from above, the nearest place leaves heights out, also among the near pieces only")
{
    CSplineComponent Spline;
    for (int32 Index = 0; Index < 20; ++Index)
    {
        const float X = static_cast<float>(Index) * 500.0f;
        Spline.Points.Add(FSplinePoint(FVector(X, LMathLibrary::Sin(X * 0.002f) * 600.0f, X * 0.5f), 300.0f));
    }
    const MSplinePath Path(Spline);
    const FVector2 Point(4100.0f, 900.0f);
    const TArray<int32> Pieces = Path.GatherPieces(Point - FVector2(50.0f, 50.0f), Point + FVector2(50.0f, 50.0f), 1500.0f);
    CHECK(Pieces.Num() > 0);
    CHECK(Pieces.Num() < Path.GetPlaces().Num() / 2);
    const FSplinePlace All = Path.FindNearestFlat(Point);
    const FSplinePlace Near = Path.FindNearestFlat(Point, Pieces);
    CHECK(All.Along == doctest::Approx(Near.Along));
    CHECK(All.Location.Z == doctest::Approx(Near.Location.Z));
}

TEST_CASE("A spline follows the space it is in, and one point alone makes no path")
{
    CSplineComponent Spline;
    Spline.Points = {FSplinePoint(FVector(0.0f, 0.0f, 0.0f), 100.0f)};
    CHECK(MSplinePath(Spline).IsEmpty());
    CHECK(MSplinePath(Spline).GetLength() == 0.0f);
    Spline.Points.Add(FSplinePoint(FVector(100.0f, 0.0f, 0.0f), 100.0f));
    FTransform Space;
    Space.Location = FVector(50.0f, 60.0f, 70.0f);
    Space.Scale = FVector(2.0f, 2.0f, 2.0f);
    const MSplinePath Path(Spline, Space);
    CHECK(Path.GetLength() == doctest::Approx(200.0f));
    CHECK(Path.GetPlace(0.0f).Location.Equals(Space.Location, 0.01f));
    CHECK(Path.GetPlace(0.0f).Width == doctest::Approx(200.0f));
}
