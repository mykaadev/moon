#include "Math/FQuat.h"
#include "Math/FRotator.h"
#include "Rendering/Library/FShadowCascades.h"

#include <doctest/doctest.h>

#include <cmath>

// A view with perspective whose sun shines down at a slant, and casts shadows
static FSceneView MakeShadowView(FVector Eye, float YawDegrees)
{
    FSceneView View;
    View.Eye = Eye;
    View.Rotation = FRotator{-10.0f, YawDegrees, 0.0f}.ToQuat();
    View.FieldOfView = 60.0f;
    View.NearClip = 10.0f;
    View.SunDirection = FVector{0.4f, 0.3f, -0.8f}.GetSafeNormal();
    View.bSunShadows = true;
    View.Shadows.Distance = 20000.0f;
    View.Shadows.CascadeCount = 4;
    View.Shadows.Resolution = 2048;
    return View;
}

// Where Point, a place in the world, falls on Cascade's map seen from Eye, in texels
static FVector2 ToTexels(const FShadowCascade& Cascade, const FVector& Eye, const FVector& Point, int32 Resolution)
{
    float Clip[4];
    Cascade.ViewProjection.TransformPoint(Point - Eye, Clip);
    return {(Clip[0] * 0.5f + 0.5f) * static_cast<float>(Resolution), (Clip[1] * 0.5f + 0.5f) * static_cast<float>(Resolution)};
}

TEST_CASE("FShadowCascades::GetSplits spaces cascades evenly at 0 and by equal factors at 1")
{
    const TArray<float> Even = FShadowCascades::GetSplits(10.0f, 1010.0f, 4, 0.0f);
    REQUIRE(Even.Num() == 4);
    CHECK(Even[0] == doctest::Approx(260.0f));
    CHECK(Even[1] == doctest::Approx(510.0f));
    CHECK(Even[2] == doctest::Approx(760.0f));
    CHECK(Even[3] == doctest::Approx(1010.0f));

    const TArray<float> Growing = FShadowCascades::GetSplits(1.0f, 10000.0f, 4, 1.0f);
    REQUIRE(Growing.Num() == 4);
    CHECK(Growing[0] == doctest::Approx(10.0f));
    CHECK(Growing[1] == doctest::Approx(100.0f));
    CHECK(Growing[2] == doctest::Approx(1000.0f));
    CHECK(Growing[3] == doctest::Approx(10000.0f));
}

TEST_CASE("Each shadow cascade's box holds its part of the view, clear of the map's edges")
{
    const FSceneView View = MakeShadowView({120.0f, -40.0f, 180.0f}, 35.0f);
    const float Aspect = 16.0f / 9.0f;
    const TArray<FShadowCascade> Cascades = FShadowCascades::Build(View, Aspect, true);
    REQUIRE(Cascades.Num() == 4);
    CHECK(Cascades.Last().SplitDistance == doctest::Approx(View.Shadows.Distance));

    const FVector Forward = View.Rotation.RotateVector(FVector::Forward());
    const FVector Right = View.Rotation.RotateVector(FVector::Right());
    const FVector Up = View.Rotation.RotateVector(FVector::Up());
    const float TanVertical = std::tan(FMath::DegreesToRadians(View.FieldOfView) * 0.5f);
    const float TanHorizontal = TanVertical * Aspect;
    float Start = View.NearClip;
    for (const FShadowCascade& Cascade : Cascades)
    {
        for (const float Depth : {Start, Cascade.SplitDistance})
        {
            for (const float Across : {-1.0f, 1.0f})
            {
                for (const float Vertical : {-1.0f, 1.0f})
                {
                    const FVector Corner = Forward * Depth + Right * (Depth * TanHorizontal * Across) + Up * (Depth * TanVertical * Vertical);
                    float Clip[4];
                    Cascade.ViewProjection.TransformPoint(Corner, Clip);
                    const float Limit = 1.0f - 2.0f * static_cast<float>(FShadowCascades::EdgeTexels - 1) / static_cast<float>(View.Shadows.Resolution);
                    CHECK(FMath::Abs(Clip[0]) <= Limit);
                    CHECK(FMath::Abs(Clip[1]) <= Limit);
                    CHECK(Clip[2] > 0.0f);
                    CHECK(Clip[2] < 1.0f);
                }
            }
        }
        Start = Cascade.SplitDistance;
    }
}

TEST_CASE("A place in the world keeps its place within a shadow texel as the eye turns and moves")
{
    // Shadow edges shimmer when the texels slide over the world: whatever the view does, a fixed
    // place must land on the same point inside a texel, so only whole texels may change
    const FVector Place{350.0f, 120.0f, 0.0f};
    const FSceneView First = MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    const FSceneView Second = MakeShadowView({37.3f, -12.9f, 181.7f}, 23.0f);
    const TArray<FShadowCascade> FirstCascades = FShadowCascades::Build(First, 16.0f / 9.0f, true);
    const TArray<FShadowCascade> SecondCascades = FShadowCascades::Build(Second, 16.0f / 9.0f, true);
    REQUIRE(FirstCascades.Num() == SecondCascades.Num());
    for (int32 Index = 0; Index < FirstCascades.Num(); ++Index)
    {
        CHECK(FirstCascades[Index].TexelSize == SecondCascades[Index].TexelSize);
        const FVector2 Before = ToTexels(FirstCascades[Index], First.Eye, Place, First.Shadows.Resolution);
        const FVector2 After = ToTexels(SecondCascades[Index], Second.Eye, Place, Second.Shadows.Resolution);
        const FVector2 Moved = After - Before;
        CHECK(FMath::Abs(Moved.X - FMath::Round(Moved.X)) < 0.01f);
        CHECK(FMath::Abs(Moved.Y - FMath::Round(Moved.Y)) < 0.01f);
    }
}

TEST_CASE("A sun that casts no shadows has no cascades")
{
    FSceneView View = MakeShadowView(FVector::Zero(), 0.0f);
    View.bSunShadows = false;
    CHECK(FShadowCascades::Build(View, 1.0f, true).IsEmpty());
}

TEST_CASE("A cascade skips casters whose bounding sphere is narrower than one of its texels")
{
    const FSceneView View = MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    const TArray<FShadowCascade> Cascades = FShadowCascades::Build(View, 16.0f / 9.0f, true);
    REQUIRE(Cascades.Num() == 4);
    for (const FShadowCascade& Cascade : Cascades)
    {
        // A texel spans the box's full width over the map's texels; a sphere narrower than it has half that radius
        const float Texel = 2.0f * Cascade.HalfWidth / static_cast<float>(View.Shadows.Resolution);
        CHECK(Cascade.MinCasterRadius == doctest::Approx(Texel * 0.5f));
    }
}

// The light's axis across the cascade's map, read from its projection, which scales it by one over the half width
static FVector GetLightRight(const FShadowCascade& Cascade)
{
    return (FVector{Cascade.ViewProjection.M[0][0], Cascade.ViewProjection.M[1][0], Cascade.ViewProjection.M[2][0]} * Cascade.HalfWidth).GetSafeNormal();
}

TEST_CASE("Only the farthest cascade of a view with perspective is cached")
{
    const TArray<FShadowCascade> Cascades = FShadowCascades::Build(MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f), 16.0f / 9.0f, true);
    REQUIRE(Cascades.Num() == 4);
    for (int32 Index = 0; Index < 3; ++Index)
    {
        CHECK_FALSE(Cascades[Index].bCached);
    }
    CHECK(Cascades.Last().bCached);
    CHECK(FShadowCascades::HasSameKey(Cascades.Last(), FShadowCascades::BuildCached(MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f), 16.0f / 9.0f)));

    // Not caching: every cascade is fitted to the view
    for (const FShadowCascade& Cascade : FShadowCascades::Build(MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f), 16.0f / 9.0f, false))
    {
        CHECK_FALSE(Cascade.bCached);
    }

    FSceneView Flat = MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    Flat.Projection = ECameraProjection::Orthographic;
    for (const FShadowCascade& Cascade : FShadowCascades::Build(Flat, 16.0f / 9.0f, true))
    {
        CHECK_FALSE(Cascade.bCached);
    }
}

TEST_CASE("The cached cascade keeps its key while the eye stays in its cell, and changes past it")
{
    const FSceneView View = MakeShadowView({120.0f, -40.0f, 180.0f}, 35.0f);
    const FShadowCascade Cached = FShadowCascades::Build(View, 16.0f / 9.0f, true).Last();
    const FVector CellMiddle = View.Eye + Cached.Center;
    const FVector Right = GetLightRight(Cached);
    const float Step = Cached.HalfWidth / 8.0f;

    // Turned, and moved within the cell: the same map serves
    FSceneView Inside = MakeShadowView(CellMiddle + Right * (0.4f * Step), 170.0f);
    CHECK(FShadowCascades::HasSameKey(Cached, FShadowCascades::Build(Inside, 16.0f / 9.0f, true).Last()));

    // Moved past the cell's edge: the map is drawn again
    FSceneView Outside = MakeShadowView(CellMiddle + Right * (0.6f * Step), 35.0f);
    CHECK_FALSE(FShadowCascades::HasSameKey(Cached, FShadowCascades::Build(Outside, 16.0f / 9.0f, true).Last()));
}

TEST_CASE("The cached cascade's box holds the whole view out to the shadow distance, wherever the eye is in its cell")
{
    const float Aspect = 16.0f / 9.0f;
    const FSceneView First = MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    const FShadowCascade Cached = FShadowCascades::Build(First, Aspect, true).Last();
    const FVector CellMiddle = First.Eye + Cached.Center;
    const FVector Right = GetLightRight(Cached);
    const float Step = Cached.HalfWidth / 8.0f;
    const float TanVertical = std::tan(FMath::DegreesToRadians(First.FieldOfView) * 0.5f);
    for (const float Yaw : {0.0f, 90.0f, 225.0f})
    {
        for (const float Offset : {-0.49f, 0.0f, 0.49f})
        {
            const FSceneView View = MakeShadowView(CellMiddle + Right * (Offset * Step), Yaw);
            const FShadowCascade Cascade = FShadowCascades::Build(View, Aspect, true).Last();
            REQUIRE(FShadowCascades::HasSameKey(Cached, Cascade));
            const FVector Forward = View.Rotation.RotateVector(FVector::Forward());
            const FVector Across = View.Rotation.RotateVector(FVector::Right());
            const FVector Up = View.Rotation.RotateVector(FVector::Up());
            const float Depth = View.Shadows.Distance;
            for (const float Horizontal : {-1.0f, 1.0f})
            {
                for (const float Vertical : {-1.0f, 1.0f})
                {
                    const FVector Corner = Forward * Depth + Across * (Depth * TanVertical * Aspect * Horizontal) + Up * (Depth * TanVertical * Vertical);
                    float Clip[4];
                    Cascade.ViewProjection.TransformPoint(Corner, Clip);
                    const float Limit = 1.0f - 2.0f * static_cast<float>(FShadowCascades::EdgeTexels - 1) / static_cast<float>(View.Shadows.Resolution);
                    CHECK(FMath::Abs(Clip[0]) <= Limit);
                    CHECK(FMath::Abs(Clip[1]) <= Limit);
                }
            }
        }
    }
}

TEST_CASE("A sun that turns by less than the snap keeps the cached cascade's key")
{
    FSceneView View = MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    View.SunDirection = FVector{0.4f, 0.3f, -0.8f}.GetSafeNormal();
    const FShadowCascade Before = FShadowCascades::Build(View, 16.0f / 9.0f, true).Last();

    // About a hundredth of a degree stays inside the same tenth of a degree; three degrees does not
    View.SunDirection = FQuat::FromAxisAngle(FVector::Up(), FMath::DegreesToRadians(0.01f)).RotateVector(FVector{0.4f, 0.3f, -0.8f}.GetSafeNormal());
    const FShadowCascade Nudged = FShadowCascades::Build(View, 16.0f / 9.0f, true).Last();
    View.SunDirection = FQuat::FromAxisAngle(FVector::Up(), FMath::DegreesToRadians(3.0f)).RotateVector(FVector{0.4f, 0.3f, -0.8f}.GetSafeNormal());
    const FShadowCascade Turned = FShadowCascades::Build(View, 16.0f / 9.0f, true).Last();
    CHECK(FShadowCascades::HasSameKey(Before, Nudged));
    CHECK_FALSE(FShadowCascades::HasSameKey(Before, Turned));
}

// A few casters at fixed places in the world, each with its own hash
struct FTestCaster
{
    /** Its bounding sphere's center in the world, in centimeters */
    FVector Place;

    /** Its bounding sphere's radius, in centimeters */
    float Radius = 0.0f;

    /** What it hashes to, where it is */
    uint64 Hash = 0;
};

// The region sums of Cascade's map for Casters seen from Eye
static TArray<uint64> SumRegions(const FShadowCascade& Cascade, const FVector& Eye, TArrayView<const FTestCaster> Casters)
{
    TArray<uint64> Sums;
    Sums.SetNum(FShadowCascades::RegionCount);
    for (const FTestCaster& Caster : Casters)
    {
        FShadowCascades::AddToRegions(Sums, FShadowCascades::GetRegions(Cascade, Caster.Place - Eye, Caster.Radius), Caster.Hash);
    }
    return Sums;
}

TEST_CASE("The cached map's region sums stay the same while the eye moves inside one cell")
{
    const FSceneView First = MakeShadowView({120.0f, -40.0f, 180.0f}, 35.0f);
    const FShadowCascade Cached = FShadowCascades::Build(First, 16.0f / 9.0f, true).Last();
    const FVector CellMiddle = First.Eye + Cached.Center;
    const FVector Right = GetLightRight(Cached);
    const float Step = Cached.HalfWidth / 8.0f;
    const FTestCaster Casters[] = {{{0.0f, 0.0f, 0.0f}, 50000.0f, 11}, {{3000.0f, 800.0f, 100.0f}, 300.0f, 22}, {{-9000.0f, 4000.0f, 0.0f}, 900.0f, 33}};

    // Moved and turned, still in the cell: the same casters give the same sums
    const FSceneView Second = MakeShadowView(CellMiddle - Right * (0.4f * Step), 200.0f);
    const FShadowCascade Moved = FShadowCascades::Build(Second, 16.0f / 9.0f, true).Last();
    REQUIRE(FShadowCascades::HasSameKey(Cached, Moved));
    const TArray<uint64> Before = SumRegions(Cached, First.Eye, Casters);
    const TArray<uint64> After = SumRegions(Moved, Second.Eye, Casters);
    CHECK(FShadowCascades::GetChangedRegions(Before, After) == 0);
}

TEST_CASE("A caster that moves, comes or goes changes the sums of its old and new regions alone")
{
    const FSceneView View = MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    const FShadowCascade Cached = FShadowCascades::Build(View, 16.0f / 9.0f, true).Last();
    const FTestCaster Still[] = {{{0.0f, 0.0f, 0.0f}, 400.0f, 11}, {{-12000.0f, 6000.0f, 0.0f}, 400.0f, 22}};
    const FTestCaster Before{{8000.0f, -3000.0f, 0.0f}, 300.0f, 33};
    const FTestCaster After{{-4000.0f, 9000.0f, 0.0f}, 300.0f, 44};
    const uint64 OldRegions = FShadowCascades::GetRegions(Cached, Before.Place - View.Eye, Before.Radius);
    const uint64 NewRegions = FShadowCascades::GetRegions(Cached, After.Place - View.Eye, After.Radius);
    REQUIRE(OldRegions != 0);
    REQUIRE(NewRegions != 0);
    REQUIRE((OldRegions & NewRegions) == 0);

    const FTestCaster WithBefore[] = {Still[0], Still[1], Before};
    const FTestCaster WithAfter[] = {Still[0], Still[1], After};
    const TArray<uint64> Base = SumRegions(Cached, View.Eye, Still);
    const TArray<uint64> Old = SumRegions(Cached, View.Eye, WithBefore);
    const TArray<uint64> New = SumRegions(Cached, View.Eye, WithAfter);
    CHECK(FShadowCascades::GetChangedRegions(Old, New) == (OldRegions | NewRegions));
    CHECK(FShadowCascades::GetChangedRegions(Base, New) == NewRegions);
    CHECK(FShadowCascades::GetChangedRegions(Old, Base) == OldRegions);
}

TEST_CASE("FShadowCascades::GetRegions grows a sphere by one texel and gives none off the map")
{
    // A map 1600 cm across with a texel of 1 cm: each region is 200 cm, the first column from -800 to -600
    FShadowCascade Cascade;
    Cascade.HalfWidth = 800.0f;
    Cascade.TexelSize = 1.0f;
    Cascade.ViewProjection = FMatrix44::Orthographic(1600.0f, 1600.0f, 0.0f, 10000.0f);

    // A sphere in the middle of the first region, with less than a texel to its edges, stays in it
    CHECK(FShadowCascades::GetRegions(Cascade, {-700.0f, -700.0f, 0.0f}, 98.0f) == 1ull);

    // Half a texel from the edges, the texel it is grown by reaches the next column and row
    CHECK(FShadowCascades::GetRegions(Cascade, {-700.0f, -700.0f, 0.0f}, 99.5f) == ((1ull << 0) | (1ull << 1) | (1ull << 8) | (1ull << 9)));

    // Off the map's edge: no region
    CHECK(FShadowCascades::GetRegions(Cascade, {900.0f, 0.0f, 0.0f}, 50.0f) == 0);
    CHECK(FShadowCascades::GetRegions(Cascade, {0.0f, -2000.0f, 0.0f}, 100.0f) == 0);
}

TEST_CASE("While the farthest map is cached, every cascade uses the same snapped sun")
{
    // Yaw and pitch 0.04 degrees off a tenth of a degree, so snapping moves the sun
    FSceneView View = MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    const float Yaw = FMath::DegreesToRadians(36.94f);
    const float Pitch = FMath::DegreesToRadians(-53.14f);
    View.SunDirection = {std::cos(Pitch) * std::cos(Yaw), std::cos(Pitch) * std::sin(Yaw), std::sin(Pitch)};
    const FVector Snapped = FShadowCascades::GetSunDirection(View, true);
    REQUIRE((Snapped - FShadowCascades::GetSunDirection(View, false)).Length() > 5.0e-4f);

    // The light's axis along its depth, read from the projection, which scales it by minus one over the depth range
    const auto GetLightForward = [](const FShadowCascade& Cascade)
    {
        return FVector{Cascade.ViewProjection.M[0][2], Cascade.ViewProjection.M[1][2], Cascade.ViewProjection.M[2][2]} * -Cascade.DepthRange;
    };
    for (const FShadowCascade& Cascade : FShadowCascades::Build(View, 16.0f / 9.0f, true))
    {
        CHECK((GetLightForward(Cascade) - Snapped).Length() < 1.0e-4f);
    }
    for (const FShadowCascade& Cascade : FShadowCascades::Build(View, 16.0f / 9.0f, false))
    {
        CHECK((GetLightForward(Cascade) - FShadowCascades::GetSunDirection(View, false)).Length() < 1.0e-4f);
    }
}
