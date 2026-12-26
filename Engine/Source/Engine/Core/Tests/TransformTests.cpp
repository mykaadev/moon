#include "Core/Math/Types/FTransform.h"

#include <doctest/doctest.h>

TEST_CASE("Rotators survive a trip through quaternions, and angles normalize to -180..180")
{
    const FRotator Rotation = FRotator(30.0f, -120.0f, 45.0f);
    CHECK(Rotation.ToQuat().ToRotator().Equals(Rotation, 1.0e-3f));
    CHECK(FRotator::NormalizeAxis(270.0f) == doctest::Approx(-90.0f));
    CHECK(FRotator::NormalizeAxis(-180.0f) == doctest::Approx(180.0f));
    CHECK(FRotator(0.0f, 350.0f, 0.0f).Equals(FRotator(0.0f, -10.0f, 0.0f)));

    // Straight up, yaw and roll turn about the same axis
    const FQuat StraightUp = FRotator(90.0f, 40.0f, 0.0f).ToQuat();
    const FRotator Angles = StraightUp.ToRotator();
    CHECK(Angles.Pitch == doctest::Approx(90.0f));
    CHECK(Angles.ToQuat().Equals(StraightUp, 1.0e-3f));
}

TEST_CASE("A child's local transform times its parent's world transform gives its world transform")
{
    const FTransform Parent = FTransform(FVector(100.0f, 0.0f, 0.0f), FRotator(0.0f, 90.0f, 0.0f).ToQuat(), FVector(2.0f, 2.0f, 2.0f));
    const FTransform Local = FTransform(FVector(10.0f, 0.0f, 0.0f), FQuat::Identity(), FVector::One());

    // Ten forward in the parent: scaled to 20, turned to the right, moved to the parent
    const FTransform World = Local * Parent;
    CHECK(World.Location.Equals(FVector(100.0f, 20.0f, 0.0f)));
    CHECK(World.Scale.Equals(FVector(2.0f, 2.0f, 2.0f)));
    CHECK(World.GetRelativeTo(Parent).Equals(Local));
    CHECK(Parent.TransformPosition(FVector(10.0f, 0.0f, 0.0f)).Equals(World.Location));

    const FTransform Halfway = FTransform::Blend(FTransform::Identity(), World, 0.5f);
    CHECK(Halfway.Location.Equals(FVector(50.0f, 10.0f, 0.0f)));
    CHECK(Halfway.Rotation.Equals(FRotator(0.0f, 45.0f, 0.0f).ToQuat()));
}
