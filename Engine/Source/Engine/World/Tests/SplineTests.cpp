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
