#include "Rendering/Libraries/LShadowPagesLibrary.h"
#include "Rendering/Types/RenderingTypes.h"

#include <doctest/doctest.h>

// A view whose sun travels along Direction
static FSceneView MakeSunnyView(const FVector& Direction)
{
    FSceneView View;
    View.SunDirection = Direction;
    return View;
}

// The place of Point on Level, in pages from the world's origin, for an eye at Eye
static FVector2 GetPlace(
    const LShadowPagesLibrary::FAxes& Axes, const FShadowPageLevel& Level, const FVector& Eye, const FVector& Point)
{
    const FVector Away = Point - Eye;
    return FVector2(
        static_cast<float>(Level.EyeColumn) + Level.EyePlace.X + FVector::DotProduct(Axes.Right, Away) / Level.PageSize,
        static_cast<float>(Level.EyeRow) + Level.EyePlace.Y + FVector::DotProduct(Axes.Down, Away) / Level.PageSize);
}

TEST_CASE("Engine.Rendering.ShadowPages.Axes")
{
    // The axes stay square to each other for any sun, straight down too
    const FVector Suns[] = {FVector(0.0f, 0.0f, -1.0f), FVector(0.3f, -0.2f, -0.9f), FVector(1.0f, 0.0f, 0.0f),
        FVector(-0.01f, 0.02f, -1.0f)};
    for (const FVector& Sun : Suns)
    {
        const FVector Along = Sun.GetSafeNormal();
        const LShadowPagesLibrary::FAxes Axes = LShadowPagesLibrary::GetAxes(Along);
        CHECK(Axes.Right.Length() == doctest::Approx(1.0f));
        CHECK(Axes.Down.Length() == doctest::Approx(1.0f));
        CHECK(LMathLibrary::Abs(FVector::DotProduct(Axes.Right, Axes.Down)) < 1e-5f);
        CHECK(LMathLibrary::Abs(FVector::DotProduct(Axes.Right, Along)) < 1e-5f);
        CHECK(LMathLibrary::Abs(FVector::DotProduct(Axes.Down, Along)) < 1e-5f);
    }
}

TEST_CASE("Engine.Rendering.ShadowPages.SunSteps")
{
    // Followed exactly it is the sun's own direction; in steps it is close, and a tiny turn changes nothing
    const FVector Sun = FVector(0.4f, 0.3f, -0.8f).GetSafeNormal();
    const FVector Exact = LShadowPagesLibrary::GetSunDirection(MakeSunnyView(Sun), false);
    CHECK(FVector::DotProduct(Exact, Sun) == doctest::Approx(1.0f));
    const FVector Step = LShadowPagesLibrary::GetSunDirection(MakeSunnyView(Sun), true);
    CHECK(FVector::DotProduct(Step, Sun) > LMathLibrary::Cos(LMathLibrary::DegreesToRadians(0.1f)));
    CHECK(Step == LShadowPagesLibrary::GetSunDirection(MakeSunnyView(Step), true));
    CHECK(Step == LShadowPagesLibrary::GetSunDirection(MakeSunnyView(Step + FVector(1e-5f, 0.0f, 0.0f)), true));

    // Straight down has no turn, and a sun without a direction shines down
    const FVector Down = FVector(0.0f, 0.0f, -1.0f);
    CHECK(LShadowPagesLibrary::GetSunDirection(MakeSunnyView(FVector(0.0005f, 0.0005f, -1.0f)), true) == Down);
    CHECK(LShadowPagesLibrary::GetSunDirection(MakeSunnyView(FVector::Zero()), true) == Down);
}

TEST_CASE("Engine.Rendering.ShadowPages.LevelCount")
{
    // The pages that always exist on the last level reach as far as shadows do, and one level less would not
    for (const float Distance : {100.0f, 1000.0f, 20000.0f, 150000.0f})
    {
        const int32 Count = LShadowPagesLibrary::GetLevelCount(Distance);
        const float Sure = static_cast<float>((LShadowPagesLibrary::LastingPages - 1) * LShadowPagesLibrary::PageInside);
        CHECK(LShadowPagesLibrary::GetTexelSize(Count - 1) * Sure >= Distance);
        if (Count > 1)
        {
            CHECK(LShadowPagesLibrary::GetTexelSize(Count - 2) * Sure < Distance);
        }
    }
    CHECK(LShadowPagesLibrary::GetLevelCount(1.0e12f) == LShadowPagesLibrary::MaxLevels);
}

TEST_CASE("Engine.Rendering.ShadowPages.Eye")
{
    // A point keeps its place in the map when the eye moves, so its page can be kept
    const LShadowPagesLibrary::FAxes Axes = LShadowPagesLibrary::GetAxes(FVector(0.3f, -0.2f, -0.9f).GetSafeNormal());
    const FVector Point = FVector(1234.0f, -567.0f, 89.0f);
    const FVector First = FVector(1000.0f, -500.0f, 200.0f);
    const FVector Second = FVector(1700.0f, 300.0f, 150.0f);
    for (int32 Level = 0; Level < 8; ++Level)
    {
        const FShadowPageLevel A = LShadowPagesLibrary::GetLevel(Axes, First, Level);
        const FShadowPageLevel B = LShadowPagesLibrary::GetLevel(Axes, Second, Level);
        const FVector2 PlaceA = GetPlace(Axes, A, First, Point);
        const FVector2 PlaceB = GetPlace(Axes, B, Second, Point);
        CHECK(PlaceA.X == doctest::Approx(PlaceB.X).epsilon(1e-3));
        CHECK(PlaceA.Y == doctest::Approx(PlaceB.Y).epsilon(1e-3));
        CHECK(A.EyePlace.X >= 0.0f);
        CHECK(A.EyePlace.X <= 1.0f);
        CHECK(A.TexelSize * 2.0f == LShadowPagesLibrary::GetTexelSize(Level + 1));
    }
}

TEST_CASE("Engine.Rendering.ShadowPages.Depth")
{
    // The eye stays inside its cell, and everything shadows reach stays inside the map after two cells of moving
    const FVector Along = FVector(0.0f, 0.0f, -1.0f);
    const LShadowPagesLibrary::FAxes Axes = LShadowPagesLibrary::GetAxes(Along);
    static constexpr float Distance = 20000.0f;
    for (const float Height : {0.0f, 4999.0f, 5001.0f, -123456.0f})
    {
        const LShadowPagesLibrary::FDepthCell Cell = LShadowPagesLibrary::GetDepthCell(Axes, FVector(0.0f, 0.0f, Height), Distance);
        CHECK(LMathLibrary::Abs(Cell.EyeDepth) <= Cell.Size * 0.5f + 1.0f);
        CHECK(static_cast<float>(Cell.Cell) * Cell.Size + Cell.EyeDepth == doctest::Approx(-Height).epsilon(1e-3));
        CHECK((2.5f * Cell.Size + Distance) * Cell.DepthPerCentimeter <= 0.5f);
    }
}

TEST_CASE("Engine.Rendering.ShadowPages.PageCount")
{
    // Whole rows of the pool, more for larger views, within what the shaders can name
    int32 Last = 0;
    for (const uint32 Height : {1u, 720u, 1080u, 2160u, 16000u})
    {
        const int32 Count = LShadowPagesLibrary::GetPageCount(Height * 16 / 9, Height);
        CHECK(Count % LShadowPagesLibrary::PoolAcross == 0);
        CHECK(Count >= Last);
        CHECK(Count <= 2048);
        Last = Count;
    }
    CHECK(Last == 2048);
}
