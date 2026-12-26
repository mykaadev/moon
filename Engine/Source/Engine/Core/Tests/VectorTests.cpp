#include "Core/Math/Types/FVector.h"

#include <doctest/doctest.h>

TEST_CASE("FVector axes: CrossProduct(Forward, Right) is Up")
{
    CHECK(FVector::CrossProduct(FVector::Forward(), FVector::Right()) == FVector::Up());
    CHECK(FVector::CrossProduct(FVector::Right(), FVector::Up()) == FVector::Forward());
    CHECK(FVector::CrossProduct(FVector::Up(), FVector::Forward()) == FVector::Right());
}
