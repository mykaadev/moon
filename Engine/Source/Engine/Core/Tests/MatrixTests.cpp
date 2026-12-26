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
