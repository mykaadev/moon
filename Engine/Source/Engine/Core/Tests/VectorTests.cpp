#include "Core/Math/Types/FVector.h"
#include "Core/Math/Types/FVector2.h"

#include <doctest/doctest.h>

TEST_CASE("FVector axes: CrossProduct(Forward, Right) is Up")
{
    CHECK(FVector::CrossProduct(FVector::Forward(), FVector::Right()) == FVector::Up());
    CHECK(FVector::CrossProduct(FVector::Right(), FVector::Up()) == FVector::Forward());
    CHECK(FVector::CrossProduct(FVector::Up(), FVector::Forward()) == FVector::Right());
}

TEST_CASE("FVector arithmetic")
{
    const FVector A = FVector(1.0f, 2.0f, 3.0f);
    const FVector B = FVector(4.0f, 5.0f, 6.0f);

    CHECK(A + B == FVector(5.0f, 7.0f, 9.0f));
    CHECK(B - A == FVector(3.0f, 3.0f, 3.0f));
    CHECK(A * 2.0f == FVector(2.0f, 4.0f, 6.0f));
    CHECK(2.0f * A == A * 2.0f);
    CHECK(-A == FVector(-1.0f, -2.0f, -3.0f));
    CHECK(FVector::DotProduct(A, B) == doctest::Approx(32.0f));
}

TEST_CASE("FVector components: smaller and larger of each, and by axis number")
{
    const FVector A = FVector(1.0f, 8.0f, -3.0f);
    const FVector B = FVector(4.0f, 5.0f, 6.0f);
    CHECK(FVector::Min(A, B) == FVector(1.0f, 5.0f, -3.0f));
    CHECK(FVector::Max(A, B) == FVector(4.0f, 8.0f, 6.0f));
    CHECK(A[0] == 1.0f);
    CHECK(A[2] == -3.0f);
    FVector C = A;
    C[1] = 2.0f;
    CHECK(C == FVector(1.0f, 2.0f, -3.0f));
    CHECK(A * B == FVector(4.0f, 40.0f, -18.0f));
    CHECK(A.GetAbs() == FVector(1.0f, 8.0f, 3.0f));
    CHECK(A.GetMin() == -3.0f);
    CHECK(A.GetMax() == 8.0f);
}

TEST_CASE("FVector box corners: bit 0 picks +X, bit 1 +Y and bit 2 +Z")
{
    const FVector Half = FVector(1.0f, 2.0f, 3.0f);
    CHECK(Half.GetBoxCorner(0) == -Half);
    CHECK(Half.GetBoxCorner(7) == Half);
    CHECK(Half.GetBoxCorner(5) == FVector(1.0f, -2.0f, 3.0f));
}

TEST_CASE("FVector length and normalization")
{
    const FVector V = FVector(3.0f, 4.0f, 0.0f);
    CHECK(V.Length() == doctest::Approx(5.0f));
    CHECK(V.GetSafeNormal().Equals(FVector(0.6f, 0.8f, 0.0f)));
    CHECK(V.GetSafeNormal().Length() == doctest::Approx(1.0f));

    // A zero vector has no direction; GetSafeNormal returns zero instead of dividing by zero
    CHECK(FVector::Zero().GetSafeNormal() == FVector::Zero());
}

TEST_CASE("FVector2 arithmetic and normalization")
{
    FVector2 Position = FVector2(10.0f, 20.0f);
    Position += FVector2(1.0f, 2.0f);
    CHECK(Position == FVector2(11.0f, 22.0f));

    // Moving diagonally must not be faster than moving straight
    const FVector2 Diagonal = FVector2(1.0f, 1.0f).GetSafeNormal();
    CHECK(Diagonal.Length() == doctest::Approx(1.0f));
    CHECK(FVector2::Zero().GetSafeNormal() == FVector2::Zero());
}

TEST_CASE("FVector2 angles turn counterclockwise when Y points up")
{
    CHECK(FVector2::FromAngle(0.0f).Equals(FVector2(1.0f, 0.0f)));
    CHECK(FVector2::FromAngle(LMathLibrary::Pi / 2.0f).Equals(FVector2(0.0f, 1.0f)));
    CHECK(FVector2(1.0f, 0.0f).Rotated(LMathLibrary::Pi / 2.0f).Equals(FVector2(0.0f, 1.0f)));
    CHECK(FVector2(0.0f, 1.0f).GetAngle() == doctest::Approx(LMathLibrary::Pi / 2.0f));
    CHECK(FVector2(-1.0f, 0.0f).GetAngle() == doctest::Approx(LMathLibrary::Pi));
    CHECK(FVector2::Distance(FVector2(1.0f, 1.0f), FVector2(4.0f, 5.0f)) == doctest::Approx(5.0f));
}
