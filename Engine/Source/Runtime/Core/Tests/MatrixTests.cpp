#include "Math/FMatrix44.h"
#include "Math/Library/FMath.h"

#include <doctest/doctest.h>

TEST_CASE("A transform's matrix moves points as the transform does")
{
    FTransform Transform;
    Transform.Location = {100.0f, -20.0f, 5.0f};
    Transform.Rotation = FQuat::FromAxisAngle({0.0f, 0.0f, 1.0f}, FMath::Pi * 0.5f);
    Transform.Scale = {2.0f, 2.0f, 2.0f};
    const FVector Point{3.0f, 4.0f, 1.0f};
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
    const FVector Ahead = View.TransformPoint({500.0f, 0.0f, 0.0f});
    CHECK(Ahead.Z == doctest::Approx(500.0f));
    CHECK(View.TransformPoint({0.0f, 10.0f, 0.0f}).X == doctest::Approx(10.0f));
    CHECK(View.TransformPoint({0.0f, 0.0f, 10.0f}).Y == doctest::Approx(-10.0f));

    // Moving the eye moves the world the other way
    const FMatrix44 Moved = FMatrix44::View({100.0f, 0.0f, 0.0f}, FQuat::Identity());
    CHECK(Moved.TransformPoint({500.0f, 0.0f, 0.0f}).Z == doctest::Approx(400.0f));
}

TEST_CASE("Perspective depth is 1 at the near plane and falls toward 0 far away")
{
    const FMatrix44 Projection = FMatrix44::Perspective(FMath::Pi * 0.5f, 16.0f / 9.0f, 10.0f);
    CHECK(Projection.TransformPoint({0.0f, 0.0f, 10.0f}).Z == doctest::Approx(1.0f));
    CHECK(Projection.TransformPoint({0.0f, 0.0f, 100.0f}).Z == doctest::Approx(0.1f));
    CHECK(Projection.TransformPoint({0.0f, 0.0f, 1.0e9f}).Z < 1.0e-6f);

    // At 90 degrees, a point as far up as it is ahead lands on the top edge
    CHECK(Projection.TransformPoint({0.0f, -50.0f, 50.0f}).Y == doctest::Approx(-1.0f));
}

TEST_CASE("Orthographic depth runs from 1 at the near plane to 0 at the far one")
{
    const FMatrix44 Projection = FMatrix44::Orthographic(200.0f, 100.0f, 0.0f, 1000.0f);
    CHECK(Projection.TransformPoint({0.0f, 0.0f, 0.0f}).Z == doctest::Approx(1.0f));
    CHECK(Projection.TransformPoint({0.0f, 0.0f, 1000.0f}).Z == doctest::Approx(0.0f));
    CHECK(Projection.TransformPoint({100.0f, 50.0f, 500.0f}).X == doctest::Approx(1.0f));
    CHECK(Projection.TransformPoint({100.0f, 50.0f, 500.0f}).Y == doctest::Approx(1.0f));
}

TEST_CASE("Matrices chain: the right one applies first")
{
    FTransform Move;
    Move.Location = {10.0f, 0.0f, 0.0f};
    FTransform Turn;
    Turn.Rotation = FQuat::FromAxisAngle({0.0f, 0.0f, 1.0f}, FMath::Pi * 0.5f);
    const FVector Point = (FMatrix44::FromTransform(Turn) * FMatrix44::FromTransform(Move)).TransformPoint(FVector::Zero());
    CHECK(Point.X == doctest::Approx(0.0f).epsilon(0.0001));
    CHECK(Point.Y == doctest::Approx(10.0f));
}

TEST_CASE("The view planes keep what the camera sees and drop what is behind it or to its side")
{
    // An eye at the origin looking along +X, with a 90 degree view
    const FMatrix44 ViewProjection = FMatrix44::Perspective(90.0f, 1.0f, 10.0f) * FMatrix44::View(FVector::Zero(), FQuat::Identity());
    float Planes[6][4];
    ViewProjection.GetViewPlanes(Planes);
    const auto IsInside = [&Planes](const FVector& Point, float Radius)
    {
        for (const float (&Plane)[4] : Planes)
        {
            if (Plane[0] * Point.X + Plane[1] * Point.Y + Plane[2] * Point.Z + Plane[3] < -Radius)
            {
                return false;
            }
        }
        return true;
    };
    CHECK(IsInside({1000.0f, 0.0f, 0.0f}, 1.0f));
    CHECK(IsInside({1.0e7f, 0.0f, 0.0f}, 1.0f));
    CHECK_FALSE(IsInside({-1000.0f, 0.0f, 0.0f}, 1.0f));
    CHECK_FALSE(IsInside({1000.0f, 3000.0f, 0.0f}, 1.0f));
    CHECK_FALSE(IsInside({1000.0f, 0.0f, -3000.0f}, 1.0f));
    CHECK(IsInside({1000.0f, 1100.0f, 0.0f}, 200.0f));
    CHECK_FALSE(IsInside({5.0f, 0.0f, 0.0f}, 1.0f));
}

TEST_CASE("The inverse of a transform's matrix undoes it, and a part at rest draws where its mesh does")
{
    // A part that rests turned, shrunk and moved inside its mesh
    FTransform Rest;
    Rest.Location = {40.0f, -10.0f, 120.0f};
    Rest.Rotation = FQuat::FromAxisAngle(FVector{0.3f, 1.0f, 0.2f}.GetSafeNormal(), 0.7f);
    Rest.Scale = {0.5f, 2.0f, 1.5f};
    const FVector Point{3.0f, -4.0f, 7.0f};
    const FVector Back = FMatrix44::FromInverseTransform(Rest).TransformPoint(FMatrix44::FromTransform(Rest).TransformPoint(Point));
    CHECK(Back.X == doctest::Approx(Point.X).epsilon(1.0e-4));
    CHECK(Back.Y == doctest::Approx(Point.Y).epsilon(1.0e-4));
    CHECK(Back.Z == doctest::Approx(Point.Z).epsilon(1.0e-4));

    // An entity at the part's rest place in a placed mesh draws the part's corners exactly where the mesh would
    FTransform Mesh;
    Mesh.Location = {1000.0f, 250.0f, -30.0f};
    Mesh.Rotation = FQuat::FromAxisAngle({0.0f, 0.0f, 1.0f}, 1.2f);
    Mesh.Scale = {2.0f, 2.0f, 2.0f};
    FTransform EvenRest = Rest;
    EvenRest.Scale = {1.5f, 1.5f, 1.5f};
    const FTransform PartAtRest = EvenRest * Mesh;
    const FVector Corner{12.0f, 5.0f, -8.0f};
    const FVector AsPart = (FMatrix44::FromTransform(PartAtRest) * FMatrix44::FromInverseTransform(EvenRest)).TransformPoint(Corner);
    const FVector AsMesh = FMatrix44::FromTransform(Mesh).TransformPoint(Corner);
    CHECK(AsPart.X == doctest::Approx(AsMesh.X).epsilon(1.0e-4));
    CHECK(AsPart.Y == doctest::Approx(AsMesh.Y).epsilon(1.0e-4));
    CHECK(AsPart.Z == doctest::Approx(AsMesh.Z).epsilon(1.0e-4));
}
