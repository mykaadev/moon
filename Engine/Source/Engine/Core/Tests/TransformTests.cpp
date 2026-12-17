#include "Math/FTransform.h"

#include <doctest/doctest.h>

TEST_CASE("Yaw turns forward toward right, pitch turns it up, roll turns right toward down")
{
    CHECK(FRotator(0.0f, 90.0f, 0.0f).ToQuat().RotateVector(FVector::Forward()).Equals(FVector::Right()));
    CHECK(FRotator(90.0f, 0.0f, 0.0f).ToQuat().RotateVector(FVector::Forward()).Equals(FVector::Up()));
    CHECK(FRotator(0.0f, 0.0f, 90.0f).ToQuat().RotateVector(FVector::Right()).Equals(-FVector::Up()));
    CHECK(FQuat::FromAxisAngle(FVector::Up(), FMath::Pi * 0.5f).Equals(FRotator(0.0f, 90.0f, 0.0f).ToQuat()));
}

TEST_CASE("Rotators survive a trip through quaternions, and angles normalize to -180..180")
{
    const FRotator Rotation = FRotator(30.0f, -120.0f, 45.0f);
    CHECK(Rotation.ToQuat().ToRotator().Equals(Rotation, 1.0e-3f));
    CHECK(FRotator::NormalizeAxis(270.0f) == doctest::Approx(-90.0f));
    CHECK(FRotator::NormalizeAxis(-180.0f) == doctest::Approx(180.0f));
    CHECK(FRotator(0.0f, 350.0f, 0.0f).Equals(FRotator(0.0f, -10.0f, 0.0f)));

    // Straight up, yaw and roll turn about the same axis, so the angles may differ but the rotation is the same
    const FQuat StraightUp = FRotator(90.0f, 40.0f, 0.0f).ToQuat();
    const FRotator Angles = StraightUp.ToRotator();
    CHECK(Angles.Pitch == doctest::Approx(90.0f));
    CHECK(Angles.ToQuat().Equals(StraightUp, 1.0e-3f));
}

TEST_CASE("Quaternions compose right to left, and the inverse undoes a rotation")
{
    const FQuat Yaw = FRotator(0.0f, 90.0f, 0.0f).ToQuat();
    const FQuat Pitch = FRotator(90.0f, 0.0f, 0.0f).ToQuat();
    const FVector Forward = FVector::Forward();
    CHECK((Yaw * Pitch).RotateVector(Forward).Equals(Yaw.RotateVector(Pitch.RotateVector(Forward))));
    CHECK((Yaw.Inverse() * Yaw).Equals(FQuat::Identity()));
    CHECK(FQuat::Slerp(FQuat::Identity(), Yaw, 0.5f).Equals(FRotator(0.0f, 45.0f, 0.0f).ToQuat()));
}

TEST_CASE("Keeping only the yaw drops the pitch and the roll")
{
    const FQuat Tilted = FRotator(20.0f, 70.0f, -15.0f).ToQuat();
    CHECK(Tilted.GetYawOnly().Equals(FRotator(0.0f, 70.0f, 0.0f).ToQuat(), 1.0e-3f));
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

TEST_CASE("FromTo turns one direction onto another, also onto its opposite")
{
    const FVector Tilted = FVector(1.0f, 0.0f, 1.0f).GetSafeNormal();
    CHECK(FQuat::FromTo(FVector::Up(), Tilted).RotateVector(FVector::Up()).Equals(Tilted));
    CHECK(FQuat::FromTo(FVector::Up(), FVector::Up()).Equals(FQuat::Identity()));
    CHECK(FQuat::FromTo(FVector::Up(), -FVector::Up()).RotateVector(FVector::Up()).Equals(-FVector::Up()));
    CHECK(FQuat::FromTo(FVector::Right(), -FVector::Right()).RotateVector(FVector::Right()).Equals(-FVector::Right()));
}

TEST_CASE("InverseTransformPosition undoes TransformPosition")
{
    const FTransform Transform = FTransform(FVector(100.0f, 0.0f, 0.0f), FRotator(0.0f, 90.0f, 0.0f).ToQuat(), FVector(2.0f, 2.0f, 2.0f));
    CHECK(Transform.InverseTransformPosition(FVector(100.0f, 20.0f, 0.0f)).Equals(FVector(10.0f, 0.0f, 0.0f)));
    CHECK(Transform.InverseTransformPosition(Transform.TransformPosition(FVector(3.0f, -4.0f, 5.0f))).Equals(FVector(3.0f, -4.0f, 5.0f)));
}

TEST_CASE("A box moved by a transform is wrapped by the box of its turned corners")
{
    const FTransform Transform = FTransform(FVector(100.0f, 0.0f, 0.0f),
        FQuat::FromAxisAngle(FVector::Up(), FMath::Pi * 0.5f), FVector(1.0f, 1.0f, 1.0f));
    FVector Min;
    FVector Max;
    Transform.TransformBox(FVector(-10.0f, -20.0f, 0.0f), FVector(10.0f, 20.0f, 5.0f), Min, Max);
    CHECK(Min.Equals(FVector(80.0f, -10.0f, 0.0f), 0.01f));
    CHECK(Max.Equals(FVector(120.0f, 10.0f, 5.0f), 0.01f));
}
