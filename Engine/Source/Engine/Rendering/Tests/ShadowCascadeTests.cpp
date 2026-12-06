#include "Math/FQuat.h"
#include "Math/FRotator.h"
#include "Rendering/Library/FShadowCascades.h"
#include "Rendering/MInstanceScene.h"

#include <doctest/doctest.h>

// A caster at a fixed place in the world
struct FShadowRegionTestCaster final
{
    /** Its bounding sphere's center in the world, in centimeters */
    FVector Place;

    /** Its bounding sphere's radius, in centimeters */
    float Radius = 0.0f;
};

// Builds the views and reads the cascades that the shadow cascade tests look at
class FShadowCascadeTestLibrary final
{
public: // Functions
    FShadowCascadeTestLibrary() = delete;

    /** A view with perspective whose sun shines down at a slant, and casts shadows */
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

    /** Where Point, a place in the world, falls on Cascade's map seen from Eye, in texels */
    static FVector2 ToTexels(const FShadowCascade& Cascade, const FVector& Eye, const FVector& Point, int32 Resolution)
    {
        float Clip[4];
        Cascade.ViewProjection.TransformPoint(Point - Eye, Clip);
        return {(Clip[0] * 0.5f + 0.5f) * static_cast<float>(Resolution),
            (Clip[1] * 0.5f + 0.5f) * static_cast<float>(Resolution)};
    }

    /**
     * The light's axis across the cascade's map, read from its projection, which scales it by one over the half width
     */
    static FVector GetLightRight(const FShadowCascade& Cascade)
    {
        return (FVector{Cascade.ViewProjection.M[0][0], Cascade.ViewProjection.M[1][0], Cascade.ViewProjection.M[2][0]}
            * Cascade.HalfWidth)
            .GetSafeNormal();
    }

    /** The regions of Cascade's map each of Casters covers, seen from Eye */
    static TArray<uint64> GetCasterRegions(
        const FShadowCascade& Cascade, const FVector& Eye, TArrayView<const FShadowRegionTestCaster> Casters)
    {
        TArray<uint64> Regions;
        for (const FShadowRegionTestCaster& Caster : Casters)
        {
            Regions.Add(FShadowCascades::GetRegions(Cascade, Caster.Place - Eye, Caster.Radius));
        }
        return Regions;
    }

    /** A primitive casting shadows with a bounding sphere around Caster */
    static MInstanceScene::FPrimitive MakeCaster(const FShadowRegionTestCaster& Caster)
    {
        MInstanceScene::FPrimitive Primitive;
        Primitive.Sphere[0] = Caster.Place.X;
        Primitive.Sphere[1] = Caster.Place.Y;
        Primitive.Sphere[2] = Caster.Place.Z;
        Primitive.Sphere[3] = Caster.Radius;
        Primitive.Flags = MInstanceScene::FlagCastsShadows;
        return Primitive;
    }

    /**
     * A kept map of Cascade drawn allowing one texel of level-of-detail error for Scene, having heard every change
     * before its last ones
     */
    static MInstanceScene::FKeptMap MakeKept(const MInstanceScene& Scene, const FShadowCascade& Cascade)
    {
        return {
            .Cascade = Cascade, .Scene = Scene.GetSerial(), .Changes = Scene.GetChangeSerial() - 1, .LodTexels = 1.0f};
    }

    /**
     * True when a sphere of Radius around EyeRelativeCenter is inside every plane of ViewProjection that culling uses,
     * the one toward the sun left out
     */
    static bool PassesCulling(const FMatrix44& ViewProjection, const FVector& EyeRelativeCenter, float Radius)
    {
        float Planes[6][4];
        ViewProjection.GetViewPlanes(Planes);
        for (int32 Plane = 0; Plane < 6; ++Plane)
        {
            if (Plane != 4
                && Planes[Plane][0] * EyeRelativeCenter.X + Planes[Plane][1] * EyeRelativeCenter.Y
                        + Planes[Plane][2] * EyeRelativeCenter.Z + Planes[Plane][3]
                    < -Radius)
            {
                return false;
            }
        }
        return true;
    }

    /** True when a sphere of Radius around Center is inside each of the Count planes in Planes, as culling tests it */
    static bool PassesPlanes(const float (&Planes)[12][4], int32 Count, const FVector& Center, float Radius)
    {
        for (int32 Plane = 0; Plane < Count; ++Plane)
        {
            if (Planes[Plane][0] * Center.X + Planes[Plane][1] * Center.Y + Planes[Plane][2] * Center.Z
                    + Planes[Plane][3]
                < -Radius)
            {
                return false;
            }
        }
        return true;
    }
};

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
    const FSceneView View = FShadowCascadeTestLibrary::MakeShadowView({120.0f, -40.0f, 180.0f}, 35.0f);
    const float Aspect = 16.0f / 9.0f;
    const TArray<FShadowCascade> Cascades = FShadowCascades::Build(View, Aspect, true);
    REQUIRE(Cascades.Num() == 4);
    CHECK(Cascades.Last().SplitDistance == doctest::Approx(View.Shadows.Distance));

    const FVector Forward = View.Rotation.RotateVector(FVector::Forward());
    const FVector Right = View.Rotation.RotateVector(FVector::Right());
    const FVector Up = View.Rotation.RotateVector(FVector::Up());
    const float TanVertical = FMath::Tan(FMath::DegreesToRadians(View.FieldOfView) * 0.5f);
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
                    const FVector Corner = Forward * Depth + Right * (Depth * TanHorizontal * Across)
                        + Up * (Depth * TanVertical * Vertical);
                    float Clip[4];
                    Cascade.ViewProjection.TransformPoint(Corner, Clip);
                    const float Limit = 1.0f
                        - 2.0f * static_cast<float>(FShadowCascades::EdgeTexels - 1)
                            / static_cast<float>(View.Shadows.Resolution);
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
    const FSceneView First = FShadowCascadeTestLibrary::MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    const FSceneView Second = FShadowCascadeTestLibrary::MakeShadowView({37.3f, -12.9f, 181.7f}, 23.0f);
    const TArray<FShadowCascade> FirstCascades = FShadowCascades::Build(First, 16.0f / 9.0f, true);
    const TArray<FShadowCascade> SecondCascades = FShadowCascades::Build(Second, 16.0f / 9.0f, true);
    REQUIRE(FirstCascades.Num() == SecondCascades.Num());
    for (int32 Index = 0; Index < FirstCascades.Num(); ++Index)
    {
        CHECK(FirstCascades[Index].TexelSize == SecondCascades[Index].TexelSize);
        const FVector2 Before =
            FShadowCascadeTestLibrary::ToTexels(FirstCascades[Index], First.Eye, Place, First.Shadows.Resolution);
        const FVector2 After =
            FShadowCascadeTestLibrary::ToTexels(SecondCascades[Index], Second.Eye, Place, Second.Shadows.Resolution);
        const FVector2 Moved = After - Before;
        CHECK(FMath::Abs(Moved.X - FMath::Round(Moved.X)) < 0.01f);
        CHECK(FMath::Abs(Moved.Y - FMath::Round(Moved.Y)) < 0.01f);
    }
}

TEST_CASE("A sun that casts no shadows has no cascades")
{
    FSceneView View = FShadowCascadeTestLibrary::MakeShadowView(FVector::Zero(), 0.0f);
    View.bSunShadows = false;
    CHECK(FShadowCascades::Build(View, 1.0f, true).IsEmpty());
}

TEST_CASE("A cascade skips casters whose bounding sphere is narrower than one of its texels")
{
    const FSceneView View = FShadowCascadeTestLibrary::MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    const TArray<FShadowCascade> Cascades = FShadowCascades::Build(View, 16.0f / 9.0f, true);
    REQUIRE(Cascades.Num() == 4);
    for (const FShadowCascade& Cascade : Cascades)
    {
        // A texel spans the box's full width over the map's texels; a sphere narrower than it has half that radius
        const float Texel = 2.0f * Cascade.HalfWidth / static_cast<float>(View.Shadows.Resolution);
        CHECK(FShadowCascades::GetMinCasterRadius(Cascade) == doctest::Approx(Texel * 0.5f));
    }
}

TEST_CASE("Only the farthest cascade of a view with perspective is cached")
{
    const TArray<FShadowCascade> Cascades = FShadowCascades::Build(
        FShadowCascadeTestLibrary::MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f), 16.0f / 9.0f, true);
    REQUIRE(Cascades.Num() == 4);
    for (int32 Index = 0; Index < 3; ++Index)
    {
        CHECK_FALSE(Cascades[Index].bCached);
    }
    CHECK(Cascades.Last().bCached);
    CHECK(FShadowCascades::HasSameKey(Cascades.Last(),
        FShadowCascades::BuildCached(
            FShadowCascadeTestLibrary::MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f), 16.0f / 9.0f)));

    // Not caching: every cascade is fitted to the view
    for (const FShadowCascade& Cascade : FShadowCascades::Build(
             FShadowCascadeTestLibrary::MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f), 16.0f / 9.0f, false))
    {
        CHECK_FALSE(Cascade.bCached);
    }

    FSceneView Flat = FShadowCascadeTestLibrary::MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    Flat.Projection = ECameraProjection::Orthographic;
    for (const FShadowCascade& Cascade : FShadowCascades::Build(Flat, 16.0f / 9.0f, true))
    {
        CHECK_FALSE(Cascade.bCached);
    }
}

TEST_CASE("The cached cascade keeps its key while the eye stays in its cell, and changes past it")
{
    const FSceneView View = FShadowCascadeTestLibrary::MakeShadowView({120.0f, -40.0f, 180.0f}, 35.0f);
    const FShadowCascade Cached = FShadowCascades::Build(View, 16.0f / 9.0f, true).Last();
    const FVector CellMiddle = View.Eye + Cached.Center;
    const FVector Right = FShadowCascadeTestLibrary::GetLightRight(Cached);
    const float Step = Cached.HalfWidth / 8.0f;

    // Turned, and moved within the cell: the same map serves
    FSceneView Inside = FShadowCascadeTestLibrary::MakeShadowView(CellMiddle + Right * (0.4f * Step), 170.0f);
    CHECK(FShadowCascades::HasSameKey(Cached, FShadowCascades::Build(Inside, 16.0f / 9.0f, true).Last()));

    // Moved past the cell's edge: the map is drawn again
    FSceneView Outside = FShadowCascadeTestLibrary::MakeShadowView(CellMiddle + Right * (0.6f * Step), 35.0f);
    CHECK_FALSE(FShadowCascades::HasSameKey(Cached, FShadowCascades::Build(Outside, 16.0f / 9.0f, true).Last()));
}

TEST_CASE("The cached cascade's box holds the whole view out to the shadow distance, wherever the eye is in its cell")
{
    const float Aspect = 16.0f / 9.0f;
    const FSceneView First = FShadowCascadeTestLibrary::MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    const FShadowCascade Cached = FShadowCascades::Build(First, Aspect, true).Last();
    const FVector CellMiddle = First.Eye + Cached.Center;
    const FVector Right = FShadowCascadeTestLibrary::GetLightRight(Cached);
    const float Step = Cached.HalfWidth / 8.0f;
    const float TanVertical = FMath::Tan(FMath::DegreesToRadians(First.FieldOfView) * 0.5f);
    for (const float Yaw : {0.0f, 90.0f, 225.0f})
    {
        for (const float Offset : {-0.49f, 0.0f, 0.49f})
        {
            const FSceneView View =
                FShadowCascadeTestLibrary::MakeShadowView(CellMiddle + Right * (Offset * Step), Yaw);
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
                    const FVector Corner = Forward * Depth + Across * (Depth * TanVertical * Aspect * Horizontal)
                        + Up * (Depth * TanVertical * Vertical);
                    float Clip[4];
                    Cascade.ViewProjection.TransformPoint(Corner, Clip);
                    const float Limit = 1.0f
                        - 2.0f * static_cast<float>(FShadowCascades::EdgeTexels - 1)
                            / static_cast<float>(View.Shadows.Resolution);
                    CHECK(FMath::Abs(Clip[0]) <= Limit);
                    CHECK(FMath::Abs(Clip[1]) <= Limit);
                }
            }
        }
    }
}

TEST_CASE("A sun that turns by less than the snap keeps the cached cascade's key")
{
    FSceneView View = FShadowCascadeTestLibrary::MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    View.SunDirection = FVector{0.4f, 0.3f, -0.8f}.GetSafeNormal();
    const FShadowCascade Before = FShadowCascades::Build(View, 16.0f / 9.0f, true).Last();

    // About a hundredth of a degree stays inside the same tenth of a degree; three degrees does not
    View.SunDirection = FQuat::FromAxisAngle(FVector::Up(), FMath::DegreesToRadians(0.01f))
                            .RotateVector(FVector{0.4f, 0.3f, -0.8f}.GetSafeNormal());
    const FShadowCascade Nudged = FShadowCascades::Build(View, 16.0f / 9.0f, true).Last();
    View.SunDirection = FQuat::FromAxisAngle(FVector::Up(), FMath::DegreesToRadians(3.0f))
                            .RotateVector(FVector{0.4f, 0.3f, -0.8f}.GetSafeNormal());
    const FShadowCascade Turned = FShadowCascades::Build(View, 16.0f / 9.0f, true).Last();
    CHECK(FShadowCascades::HasSameKey(Before, Nudged));
    CHECK_FALSE(FShadowCascades::HasSameKey(Before, Turned));
}

TEST_CASE("The cached map's regions of a caster stay the same while the eye moves inside one cell")
{
    const FSceneView First = FShadowCascadeTestLibrary::MakeShadowView({120.0f, -40.0f, 180.0f}, 35.0f);
    const FShadowCascade Cached = FShadowCascades::Build(First, 16.0f / 9.0f, true).Last();
    const FVector CellMiddle = First.Eye + Cached.Center;
    const FVector Right = FShadowCascadeTestLibrary::GetLightRight(Cached);
    const float Step = Cached.HalfWidth / 8.0f;
    const FShadowRegionTestCaster Casters[] = {
        {{0.0f, 0.0f, 0.0f}, 50000.0f}, {{3000.0f, 800.0f, 100.0f}, 300.0f}, {{-9000.0f, 4000.0f, 0.0f}, 900.0f}};

    // Moved and turned, still in the cell: the same casters cover the same regions
    const FSceneView Second = FShadowCascadeTestLibrary::MakeShadowView(CellMiddle - Right * (0.4f * Step), 200.0f);
    const FShadowCascade Moved = FShadowCascades::Build(Second, 16.0f / 9.0f, true).Last();
    REQUIRE(FShadowCascades::HasSameKey(Cached, Moved));
    const TArray<uint64> Before = FShadowCascadeTestLibrary::GetCasterRegions(Cached, First.Eye, Casters);
    const TArray<uint64> After = FShadowCascadeTestLibrary::GetCasterRegions(Moved, Second.Eye, Casters);
    CHECK(Before == After);
}

TEST_CASE("A caster that moves, comes or goes among still ones marks its old and new regions alone")
{
    const FSceneView View = FShadowCascadeTestLibrary::MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    const FShadowCascade Cached = FShadowCascades::Build(View, 16.0f / 9.0f, true).Last();
    const FShadowRegionTestCaster Still[] = {{{0.0f, 0.0f, 0.0f}, 400.0f}, {{-12000.0f, 6000.0f, 0.0f}, 400.0f}};
    const FShadowRegionTestCaster Before{{8000.0f, -3000.0f, 0.0f}, 300.0f};
    const FShadowRegionTestCaster After{{-4000.0f, 9000.0f, 0.0f}, 300.0f};
    const uint64 OldRegions = FShadowCascades::GetRegions(Cached, Before.Place - View.Eye, Before.Radius);
    const uint64 NewRegions = FShadowCascades::GetRegions(Cached, After.Place - View.Eye, After.Radius);
    REQUIRE(OldRegions != 0);
    REQUIRE(NewRegions != 0);
    REQUIRE((OldRegions & NewRegions) == 0);

    // The still casters are sent once; after that only the one that changes marks regions
    MInstanceScene Scene(1);
    const MInstanceScene::FMeshSection Section;
    Scene.Set(0, nullptr, TArrayView<const MInstanceScene::FMeshSection>(&Section, 1),
        FShadowCascadeTestLibrary::MakeCaster(Still[0]));
    Scene.Set(1, nullptr, TArrayView<const MInstanceScene::FMeshSection>(&Section, 1),
        FShadowCascadeTestLibrary::MakeCaster(Still[1]));
    Scene.FinishChanges();
    Scene.Set(2, nullptr, TArrayView<const MInstanceScene::FMeshSection>(&Section, 1),
        FShadowCascadeTestLibrary::MakeCaster(Before));
    Scene.FinishChanges();
    CHECK(Scene.GetChangedRegions(FShadowCascadeTestLibrary::MakeKept(Scene, Cached), Cached, View.Eye, 1.0f)
        == OldRegions);

    // Left put for longer than the moving window, its next move is a still change
    for (uint64 Frame = 0; Frame < MInstanceScene::MovingWindow; ++Frame)
    {
        Scene.FinishChanges();
    }
    Scene.Set(2, nullptr, TArrayView<const MInstanceScene::FMeshSection>(&Section, 1),
        FShadowCascadeTestLibrary::MakeCaster(After));
    Scene.FinishChanges();
    CHECK(Scene.GetChangedRegions(FShadowCascadeTestLibrary::MakeKept(Scene, Cached), Cached, View.Eye, 1.0f)
        == (OldRegions | NewRegions));
    Scene.Remove(2);
    Scene.FinishChanges();
    CHECK(Scene.GetChangedRegions(FShadowCascadeTestLibrary::MakeKept(Scene, Cached), Cached, View.Eye, 1.0f)
        == NewRegions);
    Scene.FinishChanges();
    CHECK(Scene.GetChangedRegions(FShadowCascadeTestLibrary::MakeKept(Scene, Cached), Cached, View.Eye, 1.0f) == 0);
}

TEST_CASE("A kept map is drawn again whole when it missed a change, was drawn for another scene, or its allowed error "
          "or key changed")
{
    const FSceneView View = FShadowCascadeTestLibrary::MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    const FShadowCascade Cached = FShadowCascades::Build(View, 16.0f / 9.0f, true).Last();
    MInstanceScene Scene(1);
    const MInstanceScene::FMeshSection Section;
    const FShadowRegionTestCaster Caster{{8000.0f, -3000.0f, 0.0f}, 300.0f};
    Scene.Set(0, nullptr, TArrayView<const MInstanceScene::FMeshSection>(&Section, 1),
        FShadowCascadeTestLibrary::MakeCaster(Caster));
    Scene.FinishChanges();
    const MInstanceScene::FKeptMap Kept = FShadowCascadeTestLibrary::MakeKept(Scene, Cached);
    const uint64 Regions = FShadowCascades::GetRegions(Cached, Caster.Place - View.Eye, Caster.Radius);
    REQUIRE(Regions != 0);
    REQUIRE(Regions != ~0ull);
    CHECK(Scene.GetChangedRegions(Kept, Cached, View.Eye, 1.0f) == Regions);

    // A change the map did not hear
    MInstanceScene::FKeptMap Missed = Kept;
    --Missed.Changes;
    CHECK(Scene.GetChangedRegions(Missed, Cached, View.Eye, 1.0f) == ~0ull);

    // Drawn for another scene
    MInstanceScene::FKeptMap Other = Kept;
    Other.Scene = 2;
    CHECK(Scene.GetChangedRegions(Other, Cached, View.Eye, 1.0f) == ~0ull);

    // Another allowed level-of-detail error
    CHECK(Scene.GetChangedRegions(Kept, Cached, View.Eye, 2.0f) == ~0ull);

    // Another key, from an eye far away
    const FSceneView Far = FShadowCascadeTestLibrary::MakeShadowView({500000.0f, 0.0f, 180.0f}, 0.0f);
    const FShadowCascade Moved = FShadowCascades::Build(Far, 16.0f / 9.0f, true).Last();
    REQUIRE_FALSE(FShadowCascades::HasSameKey(Cached, Moved));
    CHECK(Scene.GetChangedRegions(Kept, Moved, Far.Eye, 1.0f) == ~0ull);
}

TEST_CASE("A cascade's caster slice starts where the cascade two before it ends, and the first two start together")
{
    const FSceneView View = FShadowCascadeTestLibrary::MakeShadowView({0.0f, 0.0f, 200.0f}, 30.0f);
    const TArray<FShadowCascade> Cascades = FShadowCascades::Build(View, 1.5f, false);
    REQUIRE(Cascades.Num() >= 3);
    FVector Slices[4][8];
    for (int32 Index = 0; Index < FMath::Min(Cascades.Num(), 4); ++Index)
    {
        FShadowCascades::GetCasterSlice(View, 1.5f, Cascades, Index, Slices[Index]);
    }

    // Bit 2 of a corner's index is far: a slice's near face is the far face of the slice two before it
    for (int32 Corner = 0; Corner < 4; ++Corner)
    {
        CHECK(Slices[0][Corner].Equals(Slices[1][Corner], 0.01f));
        CHECK(Slices[2][Corner].Equals(Slices[0][4 + Corner], 0.01f));
    }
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
    CHECK(FShadowCascades::GetRegions(Cascade, {-700.0f, -700.0f, 0.0f}, 99.5f)
        == ((1ull << 0) | (1ull << 1) | (1ull << 8) | (1ull << 9)));

    // Off the map's edge: no region
    CHECK(FShadowCascades::GetRegions(Cascade, {900.0f, 0.0f, 0.0f}, 50.0f) == 0);
    CHECK(FShadowCascades::GetRegions(Cascade, {0.0f, -2000.0f, 0.0f}, 100.0f) == 0);
}

TEST_CASE("While the farthest map is cached, every cascade uses the same snapped sun")
{
    // Yaw and pitch 0.04 degrees off a tenth of a degree, so snapping moves the sun
    FSceneView View = FShadowCascadeTestLibrary::MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    const float Yaw = FMath::DegreesToRadians(36.94f);
    const float Pitch = FMath::DegreesToRadians(-53.14f);
    View.SunDirection = {FMath::Cos(Pitch) * FMath::Cos(Yaw), FMath::Cos(Pitch) * FMath::Sin(Yaw), FMath::Sin(Pitch)};
    const FVector Snapped = FShadowCascades::GetSunDirection(View, true);
    REQUIRE((Snapped - FShadowCascades::GetSunDirection(View, false)).Length() > 5.0e-4f);

    // The light's axis along its depth, read from the projection, which scales it by minus one over the depth range
    const auto GetLightForward = [](const FShadowCascade& Cascade)
    {
        return FVector{Cascade.ViewProjection.M[0][2], Cascade.ViewProjection.M[1][2], Cascade.ViewProjection.M[2][2]}
        * -Cascade.DepthRange;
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

TEST_CASE("FShadowCascades::GetRegionArea gives the texels of the smallest run of regions that holds every changed "
          "one, and those regions")
{
    // 1000 texels across is not a multiple of 8: region edges fall on 125, 250, ... 875, and the last column reaches
    // 1000
    uint64 Drawn = 0;
    const FShadowMapArea None = FShadowCascades::GetRegionArea(0, 1000, Drawn);
    CHECK(Drawn == 0);
    CHECK(None.Width == 0);
    CHECK(None.Height == 0);

    const FShadowMapArea First = FShadowCascades::GetRegionArea(1ull, 1000, Drawn);
    CHECK(Drawn == 1ull);
    CHECK((First.Left == 0 && First.Top == 0 && First.Width == 125 && First.Height == 125));

    // The top-right and bottom-left corners: the whole map
    const FShadowMapArea Corners = FShadowCascades::GetRegionArea((1ull << 7) | (1ull << 56), 1000, Drawn);
    CHECK(Drawn == ~0ull);
    CHECK((Corners.Left == 0 && Corners.Top == 0 && Corners.Width == 1000 && Corners.Height == 1000));

    // The last region alone, at the bottom-right corner, with 1001 texels: 875 to 1001
    const FShadowMapArea Last = FShadowCascades::GetRegionArea(1ull << 63, 1001, Drawn);
    CHECK(Drawn == 1ull << 63);
    CHECK((Last.Left == 875 && Last.Top == 875 && Last.Width == 126 && Last.Height == 126));

    // Two regions in one row, one apart: the run of three between them
    const FShadowMapArea Row = FShadowCascades::GetRegionArea((1ull << 10) | (1ull << 12), 2048, Drawn);
    CHECK(Drawn == ((1ull << 10) | (1ull << 11) | (1ull << 12)));
    CHECK((Row.Left == 512 && Row.Top == 256 && Row.Width == 768 && Row.Height == 256));

    uint64 All = 0;
    const FShadowMapArea Whole = FShadowCascades::GetRegionArea(~0ull, 2048, All);
    CHECK(FMath::CountBits(All) == FShadowCascades::RegionCount);
    CHECK((Whole.Left == 0 && Whole.Top == 0 && Whole.Width == 2048 && Whole.Height == 2048));
}

TEST_CASE("Culling with a part of a map keeps the casters of that part and drops the others")
{
    // A map 1600 cm across of 1600 texels, its top-left quarter of 800 texels: from -800 to 0 cm across and down
    FShadowCascade Cascade;
    Cascade.HalfWidth = 800.0f;
    Cascade.TexelSize = 1.0f;
    Cascade.ViewProjection = FMatrix44::Orthographic(1600.0f, 1600.0f, 0.0f, 10000.0f);
    const FShadowMapArea Quarter{.Left = 0, .Top = 0, .Width = 800, .Height = 800};
    const FMatrix44 Culling = FShadowCascades::GetAreaViewProjection(Cascade, Quarter, 1600);

    // The quarter's middle lands in the middle of clip space, and the map's middle on its far corner
    float Clip[4];
    Culling.TransformPoint({-400.0f, -400.0f, 5000.0f}, Clip);
    CHECK(Clip[0] == doctest::Approx(0.0f));
    CHECK(Clip[1] == doctest::Approx(0.0f));
    Culling.TransformPoint({0.0f, 0.0f, 5000.0f}, Clip);
    CHECK(Clip[0] == doctest::Approx(1.0f));
    CHECK(Clip[1] == doctest::Approx(1.0f));

    // Inside the quarter, or reaching into it: kept. In another quarter: dropped
    CHECK(FShadowCascadeTestLibrary::PassesCulling(Culling, {-400.0f, -400.0f, 5000.0f}, 10.0f));
    CHECK(FShadowCascadeTestLibrary::PassesCulling(Culling, {50.0f, -400.0f, 5000.0f}, 100.0f));
    CHECK_FALSE(FShadowCascadeTestLibrary::PassesCulling(Culling, {400.0f, -400.0f, 5000.0f}, 10.0f));
    CHECK_FALSE(FShadowCascadeTestLibrary::PassesCulling(Culling, {-400.0f, 400.0f, 5000.0f}, 10.0f));
    CHECK(FShadowCascadeTestLibrary::PassesCulling(Cascade.ViewProjection, {400.0f, 400.0f, 5000.0f}, 10.0f));
}

TEST_CASE("A sun near straight down keeps the cached cascade's key as it turns about the vertical")
{
    // Within a tenth of a degree of straight down, turning it about the vertical swings its yaw a long way
    FSceneView View = FShadowCascadeTestLibrary::MakeShadowView({0.0f, 0.0f, 180.0f}, 0.0f);
    const float Pitch = FMath::DegreesToRadians(-89.95f);
    View.SunDirection = {FMath::Cos(Pitch), 0.0f, FMath::Sin(Pitch)};
    const FShadowCascade Before = FShadowCascades::Build(View, 16.0f / 9.0f, true).Last();
    View.SunDirection = {0.0f, FMath::Cos(Pitch), FMath::Sin(Pitch)};
    const FShadowCascade Turned = FShadowCascades::Build(View, 16.0f / 9.0f, true).Last();
    CHECK(FShadowCascades::HasSameKey(Before, Turned));

    // The snapped sun stays within half a degree of the real one
    const FVector Snapped = FShadowCascades::GetSunDirection(View, true);
    CHECK(FVector::DotProduct(Snapped, View.SunDirection.GetSafeNormal()) > FMath::Cos(FMath::DegreesToRadians(0.5f)));
}

TEST_CASE(
    "A cascade's caster planes keep what lies toward the sun from its slice and drop what lies beside or behind it")
{
    const FSceneView View = FShadowCascadeTestLibrary::MakeShadowView({0.0f, 0.0f, 200.0f}, 30.0f);
    const FVector TowardSun = -View.SunDirection;
    FVector Corners[8];
    FShadowCascades::GetSliceCorners(View, 16.0f / 9.0f, 1000.0f, 3000.0f, Corners);
    float Planes[12][4];
    const int32 Count = FShadowCascades::GetCasterPlanes(Corners, TowardSun, 0.0f, Planes);
    REQUIRE(Count > 0);
    CHECK(Count <= 12);

    // Every corner of the slice is inside
    for (const FVector& Corner : Corners)
    {
        CHECK(FShadowCascadeTestLibrary::PassesPlanes(Planes, Count, Corner, 0.01f));
    }

    // Far toward the sun from the slice's middle: kept. Beside the slice, square to the light, and away from the sun
    // past it: dropped
    FVector Middle = FVector::Zero();
    for (const FVector& Corner : Corners)
    {
        Middle += Corner * 0.125f;
    }
    CHECK(FShadowCascadeTestLibrary::PassesPlanes(Planes, Count, Middle + TowardSun * 50000.0f, 10.0f));
    const FVector Side = FVector::CrossProduct(TowardSun, FVector::Up()).GetSafeNormal();
    CHECK_FALSE(FShadowCascadeTestLibrary::PassesPlanes(Planes, Count, Middle + Side * 20000.0f, 10.0f));
    CHECK_FALSE(FShadowCascadeTestLibrary::PassesPlanes(Planes, Count, Middle - TowardSun * 20000.0f, 10.0f));

    // Along the view past the slice's far end, which this sun lights from behind the eye: dropped
    const FVector Forward = View.Rotation.RotateVector(FVector::Forward());
    REQUIRE(FVector::DotProduct(Forward, TowardSun) < 0.0f);
    CHECK_FALSE(FShadowCascadeTestLibrary::PassesPlanes(Planes, Count, Forward * 4500.0f, 10.0f));

    // A margin moves every plane out
    float Grown[12][4];
    REQUIRE(FShadowCascades::GetCasterPlanes(Corners, TowardSun, 50.0f, Grown) == Count);
    CHECK(Grown[0][3] == doctest::Approx(Planes[0][3] + 50.0f));
}

TEST_CASE("A cascade's caster planes stay at 12 or fewer and hold the slice from every side the sun can be on")
{
    const FSceneView View = FShadowCascadeTestLibrary::MakeShadowView({0.0f, 0.0f, 200.0f}, -70.0f);
    FVector Corners[8];
    FShadowCascades::GetSliceCorners(View, 1.5f, 10.0f, 800.0f, Corners);
    for (int32 Yaw = 0; Yaw < 360; Yaw += 15)
    {
        for (int32 Pitch = -90; Pitch <= 90; Pitch += 15)
        {
            const FVector TowardSun =
                FRotator{static_cast<float>(Pitch), static_cast<float>(Yaw), 0.0f}.ToQuat().RotateVector(
                    FVector::Forward());
            float Planes[12][4];
            const int32 Count = FShadowCascades::GetCasterPlanes(Corners, TowardSun, 0.0f, Planes);
            CHECK(Count >= 5);
            CHECK(Count <= 12);
            for (const FVector& Corner : Corners)
            {
                CHECK(FShadowCascadeTestLibrary::PassesPlanes(Planes, Count, Corner + TowardSun * 100000.0f, 0.5f));
            }
        }
    }
}
