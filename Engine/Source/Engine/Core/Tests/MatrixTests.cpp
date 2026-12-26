#include "Core/Math/Libraries/LMathLibrary.h"
#include "Core/Math/Types/FMatrix44.h"

#include <doctest/doctest.h>

TEST_CASE("A transform's matrix moves points as the transform does")
{
    FTransform Transform;
    Transform.Location = FVector(100.0f, -20.0f, 5.0f);
    Transform.Rotation = FQuat::FromAxisAngle(FVector(0.0f, 0.0f, 1.0f), LMathLibrary::Pi * 0.5f);
    Transform.Scale = FVector(2.0f, 2.0f, 2.0f);
    const FVector Point = FVector(3.0f, 4.0f, 1.0f);
    const FVector Moved = FMatrix44::FromTransform(Transform).TransformPoint(Point);
    const FVector Expected = Transform.TransformPosition(Point);
    CHECK(Moved.X == doctest::Approx(Expected.X));
    CHECK(Moved.Y == doctest::Approx(Expected.Y));
    CHECK(Moved.Z == doctest::Approx(Expected.Z));
}

TEST_CASE("The view puts what the eye looks at ahead, right on +X and up on -Y")
{
    // An eye at the origin looking along the world's X axis
    const FMatrix44 View = FMatrix44::View(FVector::Zero(), FQuat::Identity());
    const FVector Ahead = View.TransformPoint(FVector(500.0f, 0.0f, 0.0f));
    CHECK(Ahead.Z == doctest::Approx(500.0f));
    CHECK(View.TransformPoint(FVector(0.0f, 10.0f, 0.0f)).X == doctest::Approx(10.0f));
    CHECK(View.TransformPoint(FVector(0.0f, 0.0f, 10.0f)).Y == doctest::Approx(-10.0f));

    // Moving the eye moves the world the other way
    const FMatrix44 Moved = FMatrix44::View(FVector(100.0f, 0.0f, 0.0f), FQuat::Identity());
    CHECK(Moved.TransformPoint(FVector(500.0f, 0.0f, 0.0f)).Z == doctest::Approx(400.0f));
}

TEST_CASE("Perspective depth is 1 at the near plane and falls toward 0 far away")
{
    const FMatrix44 Projection = FMatrix44::Perspective(LMathLibrary::Pi * 0.5f, 16.0f / 9.0f, 10.0f);
    CHECK(Projection.TransformPoint(FVector(0.0f, 0.0f, 10.0f)).Z == doctest::Approx(1.0f));
    CHECK(Projection.TransformPoint(FVector(0.0f, 0.0f, 100.0f)).Z == doctest::Approx(0.1f));
    CHECK(Projection.TransformPoint(FVector(0.0f, 0.0f, 1.0e9f)).Z < 1.0e-6f);

    // At 90 degrees, a point as far up as it is ahead lands on the top edge
    CHECK(Projection.TransformPoint(FVector(0.0f, -50.0f, 50.0f)).Y == doctest::Approx(-1.0f));
}

TEST_CASE("Orthographic depth runs from 1 at the near plane to 0 at the far one")
{
    const FMatrix44 Projection = FMatrix44::Orthographic(200.0f, 100.0f, 0.0f, 1000.0f);
    CHECK(Projection.TransformPoint(FVector(0.0f, 0.0f, 0.0f)).Z == doctest::Approx(1.0f));
    CHECK(Projection.TransformPoint(FVector(0.0f, 0.0f, 1000.0f)).Z == doctest::Approx(0.0f));
    CHECK(Projection.TransformPoint(FVector(100.0f, 50.0f, 500.0f)).X == doctest::Approx(1.0f));
    CHECK(Projection.TransformPoint(FVector(100.0f, 50.0f, 500.0f)).Y == doctest::Approx(1.0f));
}

TEST_CASE("Matrices chain: the right one applies first")
{
    FTransform Move;
    Move.Location = FVector(10.0f, 0.0f, 0.0f);
    FTransform Turn;
    Turn.Rotation = FQuat::FromAxisAngle(FVector(0.0f, 0.0f, 1.0f), LMathLibrary::Pi * 0.5f);
    const FVector Point = (FMatrix44::FromTransform(Turn) * FMatrix44::FromTransform(Move)).TransformPoint(FVector::Zero());
    CHECK(Point.X == doctest::Approx(0.0f).epsilon(0.0001));
    CHECK(Point.Y == doctest::Approx(10.0f));
}

TEST_CASE("The view planes keep what the camera sees and drop what is behind it or to its side")
{
    // An eye at the origin looking along +X, with a 90 degree view
    const FMatrix44 ViewProjection = FMatrix44::Perspective(90.0f, 1.0f, 10.0f) * FMatrix44::View(FVector::Zero(), FQuat::Identity());
    const TStaticArray<FPlane, 6> Planes = ViewProjection.GetViewPlanes();
    const auto IsInside = [&Planes](const FVector& Point, float Radius)
    {
        for (const FPlane& Plane : Planes)
        {
            if (Plane.GetDistance(Point) < -Radius)
            {
                return false;
            }
        }
        return true;
    };
    CHECK(IsInside(FVector(1000.0f, 0.0f, 0.0f), 1.0f));
    CHECK(IsInside(FVector(1.0e7f, 0.0f, 0.0f), 1.0f));
    CHECK_FALSE(IsInside(FVector(-1000.0f, 0.0f, 0.0f), 1.0f));
    CHECK_FALSE(IsInside(FVector(1000.0f, 3000.0f, 0.0f), 1.0f));
    CHECK_FALSE(IsInside(FVector(1000.0f, 0.0f, -3000.0f), 1.0f));
    CHECK(IsInside(FVector(1000.0f, 1100.0f, 0.0f), 200.0f));
    CHECK_FALSE(IsInside(FVector(5.0f, 0.0f, 0.0f), 1.0f));
}

TEST_CASE("A plane's distance is signed by the side its normal faces")
{
    const FPlane Plane = FPlane(FVector::Up(), -100.0f);
    CHECK(Plane.GetDistance(FVector(5.0f, 7.0f, 150.0f)) == doctest::Approx(50.0f));
    CHECK(Plane.GetDistance(FVector(0.0f, 0.0f, 100.0f)) == doctest::Approx(0.0f));
    CHECK(Plane.GetDistance(FVector(0.0f, 0.0f, 40.0f)) == doctest::Approx(-60.0f));
}
