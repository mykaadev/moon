#include "ProceduralContent/Noise/Libraries/LNoiseLibrary.h"
#include "ProceduralContent/Points/Libraries/LPointsLibrary.h"
#include "ProceduralContent/Points/Libraries/LScatterLibrary.h"

#include <doctest/doctest.h>

namespace
{
    /** The smallest distance between two of Points */
    float GetClosest(TArrayView<const FProceduralPoint> Points)
    {
        float Closest = 1.0e30f;
        for (int32 A = 0; A < Points.Num(); ++A)
        {
            for (int32 B = A + 1; B < Points.Num(); ++B)
            {
                Closest = LMathLibrary::Min(Closest, (Points[A].Location - Points[B].Location).Length());
            }
        }
        return Closest;
    }

    /** A point at (X, Y) with Extent */
    FProceduralPoint MakePoint(float X, float Y, float Extent, uint64 Seed = 0)
    {
        FProceduralPoint Point;
        Point.Location = FVector(X, Y, 0.0f);
        Point.Extent = Extent;
        Point.Seed = Seed;
        return Point;
    }
}

TEST_CASE("Poisson disk keeps every point a spacing apart and fills the area, the same each time")
{
    const TArray<FProceduralPoint> Points = LScatterLibrary::PoissonDisk(FVector2(0.0f, 0.0f), FVector2(5000.0f, 3000.0f), 300.0f, 4);
    CHECK(GetClosest(Points) >= 300.0f - 0.01f);

    // A hexagonal packing fits about 1.15 points per spacing squared; a natural one fills well over half of that
    CHECK(Points.Num() > 5000.0f * 3000.0f / (300.0f * 300.0f) * 0.6f);
    for (const FProceduralPoint& Point : Points)
    {
        REQUIRE(Point.Location.X >= 0.0f);
        REQUIRE(Point.Location.Y < 3000.0f);
    }
    const TArray<FProceduralPoint> Again = LScatterLibrary::PoissonDisk(FVector2(0.0f, 0.0f), FVector2(5000.0f, 3000.0f), 300.0f, 4);
    REQUIRE(Again.Num() == Points.Num());
    CHECK(Again[10].Location == Points[10].Location);
    CHECK(Again[10].Seed == Points[10].Seed);
    CHECK(LScatterLibrary::PoissonDisk(FVector2(0.0f, 0.0f), FVector2(0.0f, 100.0f), 10.0f, 4).IsEmpty());
}

TEST_CASE("A jittered grid gives the same points wherever two areas overlap")
{
    const TArray<FProceduralPoint> Left = LScatterLibrary::JitteredGrid(FVector2(0.0f, 0.0f), FVector2(2000.0f, 2000.0f), 200.0f, 0.8f, 5);
    const TArray<FProceduralPoint> Right = LScatterLibrary::JitteredGrid(FVector2(1000.0f, 0.0f), FVector2(3000.0f, 2000.0f), 200.0f, 0.8f, 5);
    CHECK(Left.Num() > 90);
    int32 Shared = 0;
    int32 Missing = 0;
    for (const FProceduralPoint& Point : Left)
    {
        if (Point.Location.X >= 1000.0f)
        {
            const bool bFound = Right.FindByPredicate([&Point](const FProceduralPoint& Other)
            {
                return Other.Location == Point.Location && Other.Seed == Point.Seed;
            }) != nullptr;
            Shared += bFound ? 1 : 0;
            Missing += bFound ? 0 : 1;
        }
    }
    CHECK(Shared > 40);
    CHECK(Missing == 0);
}

TEST_CASE("A density keeps about as many points as it says, and keeps the same ones each time")
{
    const FPointDensity Half = [](FVector2) { return 0.5f; };
    const TArray<FProceduralPoint> All = LScatterLibrary::JitteredGrid(FVector2(0.0f, 0.0f), FVector2(10000.0f, 10000.0f), 100.0f, 1.0f, 6);
    const TArray<FProceduralPoint> Kept = LScatterLibrary::JitteredGrid(FVector2(0.0f, 0.0f), FVector2(10000.0f, 10000.0f), 100.0f, 1.0f, 6, Half);
    CHECK(Kept.Num() > All.Num() * 0.45f);
    CHECK(Kept.Num() < All.Num() * 0.55f);
    CHECK(Kept[0].Density == 0.5f);

    // Thinning by a half afterwards keeps about a quarter of all: the same test, against the product
    TArray<FProceduralPoint> Thinned = Kept;
    LPointsLibrary::Thin(Thinned, Half);
    CHECK(Thinned.Num() > All.Num() * 0.2f);
    CHECK(Thinned.Num() < All.Num() * 0.3f);

    const FPointDensity Never = [](FVector2) { return 0.0f; };
    CHECK(LScatterLibrary::PoissonDisk(FVector2(0.0f, 0.0f), FVector2(1000.0f, 1000.0f), 100.0f, 1, Never).IsEmpty());

    TArray<FProceduralPoint> Filtered = Kept;
    LPointsLibrary::FilterByDensity(Filtered, 0.6f);
    CHECK(Filtered.IsEmpty());
}

TEST_CASE("Pruning removes crowded points, keeping the larger first, and subtracting removes those over others")
{
    TArray<FProceduralPoint> Points;
    Points.Add(MakePoint(0.0f, 0.0f, 50.0f));
    Points.Add(MakePoint(60.0f, 0.0f, 100.0f));
    Points.Add(MakePoint(500.0f, 0.0f, 10.0f));
    Points.Add(MakePoint(505.0f, 0.0f, 0.0f));
    TArray<FProceduralPoint> Largest = Points;
    LPointsLibrary::Prune(Largest, EPruneOrder::LargestFirst);
    REQUIRE(Largest.Num() == 2);
    CHECK(Largest[0].Location.X == 60.0f);
    CHECK(Largest[1].Location.X == 500.0f);
    TArray<FProceduralPoint> Smallest = Points;
    LPointsLibrary::Prune(Smallest, EPruneOrder::SmallestFirst);
    REQUIRE(Smallest.Num() == 2);
    CHECK(Smallest[0].Location.X == 0.0f);
    CHECK(Smallest[1].Location.X == 505.0f);

    TArray<FProceduralPoint> Bushes;
    Bushes.Add(MakePoint(20.0f, 0.0f, 10.0f));
    Bushes.Add(MakePoint(300.0f, 0.0f, 10.0f));
    LPointsLibrary::Subtract(Bushes, Largest);
    REQUIRE(Bushes.Num() == 1);
    CHECK(Bushes[0].Location.X == 300.0f);
}

TEST_CASE("Randomizing moves, turns and sizes points within the jitter, by their own seeds")
{
    TArray<FProceduralPoint> Points;
    for (int32 Index = 0; Index < 200; ++Index)
    {
        Points.Add(MakePoint(0.0f, 0.0f, 10.0f, static_cast<uint64>(Index) * 7919u));
    }
    FPointJitter Jitter;
    Jitter.Offset = 50.0f;
    Jitter.MinYaw = 10.0f;
    Jitter.MaxYaw = 20.0f;
    Jitter.MinScale = 0.5f;
    Jitter.MaxScale = 2.0f;
    TArray<FProceduralPoint> Moved = Points;
    LPointsLibrary::Randomize(Moved, Jitter);
    for (const FProceduralPoint& Point : Moved)
    {
        REQUIRE(Point.Location.Length() <= 50.0f + 0.01f);
        REQUIRE(Point.Yaw >= 10.0f);
        REQUIRE(Point.Yaw <= 20.0f);
        REQUIRE(Point.Scale >= 0.5f);
        REQUIRE(Point.Extent == doctest::Approx(10.0f * Point.Scale));
    }
    TArray<FProceduralPoint> Again = Points;
    LPointsLibrary::Randomize(Again, Jitter);
    CHECK(Again[3].Location == Moved[3].Location);
    CHECK(Moved[3].Location != Moved[4].Location);

    const float Weights[] = {0.0f, 1.0f};
    CHECK(LPointsLibrary::PickWeighted(Moved[0], Weights) == 1);
}
