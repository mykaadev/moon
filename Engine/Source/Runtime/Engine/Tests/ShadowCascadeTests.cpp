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
    View.ShadowDistance = 20000.0f;
    View.ShadowCascades = 4;
    View.ShadowResolution = 2048;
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
    const TArray<FShadowCascade> Cascades = FShadowCascades::Build(View, Aspect);
    REQUIRE(Cascades.Num() == 4);
    CHECK(Cascades.Last().SplitDistance == doctest::Approx(View.ShadowDistance));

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
                    const float Limit = 1.0f - 2.0f * static_cast<float>(FShadowCascades::EdgeTexels - 1) / static_cast<float>(View.ShadowResolution);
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
    const TArray<FShadowCascade> FirstCascades = FShadowCascades::Build(First, 16.0f / 9.0f);
    const TArray<FShadowCascade> SecondCascades = FShadowCascades::Build(Second, 16.0f / 9.0f);
    REQUIRE(FirstCascades.Num() == SecondCascades.Num());
    for (int32 Index = 0; Index < FirstCascades.Num(); ++Index)
    {
        CHECK(FirstCascades[Index].TexelSize == SecondCascades[Index].TexelSize);
        const FVector2 Before = ToTexels(FirstCascades[Index], First.Eye, Place, First.ShadowResolution);
        const FVector2 After = ToTexels(SecondCascades[Index], Second.Eye, Place, Second.ShadowResolution);
        const FVector2 Moved = After - Before;
        CHECK(FMath::Abs(Moved.X - FMath::Round(Moved.X)) < 0.01f);
        CHECK(FMath::Abs(Moved.Y - FMath::Round(Moved.Y)) < 0.01f);
    }
}

TEST_CASE("A sun that casts no shadows has no cascades")
{
    FSceneView View = MakeShadowView(FVector::Zero(), 0.0f);
    View.bSunShadows = false;
    CHECK(FShadowCascades::Build(View, 1.0f).IsEmpty());
}

TEST_CASE("A cascade skips casters whose bounding sphere is narrower than one of its texels")
{
    const FSceneView View = MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    const TArray<FShadowCascade> Cascades = FShadowCascades::Build(View, 16.0f / 9.0f);
    REQUIRE(Cascades.Num() == 4);
    for (const FShadowCascade& Cascade : Cascades)
    {
        // A texel spans the box's full width over the map's texels; a sphere narrower than it has half that radius
        const float Texel = 2.0f * Cascade.HalfWidth / static_cast<float>(View.ShadowResolution);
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
    const TArray<FShadowCascade> Cascades = FShadowCascades::Build(MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f), 16.0f / 9.0f);
    REQUIRE(Cascades.Num() == 4);
    for (int32 Index = 0; Index < 3; ++Index)
    {
        CHECK_FALSE(Cascades[Index].bCached);
    }
    CHECK(Cascades.Last().bCached);

    FSceneView Flat = MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    Flat.Projection = ECameraProjection::Orthographic;
    for (const FShadowCascade& Cascade : FShadowCascades::Build(Flat, 16.0f / 9.0f))
    {
        CHECK_FALSE(Cascade.bCached);
    }
}

TEST_CASE("The cached cascade keeps its key while the eye stays in its cell, and changes past it")
{
    const FSceneView View = MakeShadowView({120.0f, -40.0f, 180.0f}, 35.0f);
    const FShadowCascade Cached = FShadowCascades::Build(View, 16.0f / 9.0f).Last();
    const FVector CellMiddle = View.Eye + Cached.Center;
    const FVector Right = GetLightRight(Cached);
    const float Step = Cached.HalfWidth / 8.0f;

    // Turned, and moved within the cell: the same map serves
    FSceneView Inside = MakeShadowView(CellMiddle + Right * (0.4f * Step), 170.0f);
    CHECK(FShadowCascades::HasSameKey(Cached, FShadowCascades::Build(Inside, 16.0f / 9.0f).Last()));

    // Moved past the cell's edge: the map is drawn again
    FSceneView Outside = MakeShadowView(CellMiddle + Right * (0.6f * Step), 35.0f);
    CHECK_FALSE(FShadowCascades::HasSameKey(Cached, FShadowCascades::Build(Outside, 16.0f / 9.0f).Last()));
}

TEST_CASE("The cached cascade's box holds the whole view out to the shadow distance, wherever the eye is in its cell")
{
    const float Aspect = 16.0f / 9.0f;
    const FSceneView First = MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    const FShadowCascade Cached = FShadowCascades::Build(First, Aspect).Last();
    const FVector CellMiddle = First.Eye + Cached.Center;
    const FVector Right = GetLightRight(Cached);
    const float Step = Cached.HalfWidth / 8.0f;
    const float TanVertical = std::tan(FMath::DegreesToRadians(First.FieldOfView) * 0.5f);
    for (const float Yaw : {0.0f, 90.0f, 225.0f})
    {
        for (const float Offset : {-0.49f, 0.0f, 0.49f})
        {
            const FSceneView View = MakeShadowView(CellMiddle + Right * (Offset * Step), Yaw);
            const FShadowCascade Cascade = FShadowCascades::Build(View, Aspect).Last();
            REQUIRE(FShadowCascades::HasSameKey(Cached, Cascade));
            const FVector Forward = View.Rotation.RotateVector(FVector::Forward());
            const FVector Across = View.Rotation.RotateVector(FVector::Right());
            const FVector Up = View.Rotation.RotateVector(FVector::Up());
            const float Depth = View.ShadowDistance;
            for (const float Horizontal : {-1.0f, 1.0f})
            {
                for (const float Vertical : {-1.0f, 1.0f})
                {
                    const FVector Corner = Forward * Depth + Across * (Depth * TanVertical * Aspect * Horizontal) + Up * (Depth * TanVertical * Vertical);
                    float Clip[4];
                    Cascade.ViewProjection.TransformPoint(Corner, Clip);
                    const float Limit = 1.0f - 2.0f * static_cast<float>(FShadowCascades::EdgeTexels - 1) / static_cast<float>(View.ShadowResolution);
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
    const FShadowCascade Before = FShadowCascades::Build(View, 16.0f / 9.0f).Last();

    // About a hundredth of a degree stays inside the same tenth of a degree; three degrees does not
    View.SunDirection = FQuat::FromAxisAngle(FVector::Up(), FMath::DegreesToRadians(0.01f)).RotateVector(FVector{0.4f, 0.3f, -0.8f}.GetSafeNormal());
    const FShadowCascade Nudged = FShadowCascades::Build(View, 16.0f / 9.0f).Last();
    View.SunDirection = FQuat::FromAxisAngle(FVector::Up(), FMath::DegreesToRadians(3.0f)).RotateVector(FVector{0.4f, 0.3f, -0.8f}.GetSafeNormal());
    const FShadowCascade Turned = FShadowCascades::Build(View, 16.0f / 9.0f).Last();
    CHECK(FShadowCascades::HasSameKey(Before, Nudged));
    CHECK_FALSE(FShadowCascades::HasSameKey(Before, Turned));
}
