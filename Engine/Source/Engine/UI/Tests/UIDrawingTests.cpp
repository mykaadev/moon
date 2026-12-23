#include "CoreMinimal.h"
#include "UI/Library/FUIDrawings.h"

#include <doctest/doctest.h>

TEST_CASE("UI drawings: lines, curves and circles become places on the square")
{
    const TResult<TArray<TArray<FVector2>>> Lines = FUIDrawings::Read("M 2 3 L 10 3 L 10 9 Z M 0 0 C 0 8 8 8 8 0 O 12 12 4");
    REQUIRE(Lines.IsOk());
    REQUIRE(Lines->Num() == 3);
    CHECK((*Lines)[0].Num() == 4);
    CHECK((*Lines)[0].Last() == FVector2(2.0f, 3.0f));
    CHECK((*Lines)[1][5].X == doctest::Approx(4.0f));
    CHECK((*Lines)[1][5].Y == doctest::Approx(6.0f));
    CHECK((*Lines)[1].Last() == FVector2(8.0f, 0.0f));
    CHECK((*Lines)[2][0] == FVector2(16.0f, 12.0f));
}

TEST_CASE("UI drawings: what cannot be read says so")
{
    CHECK(FUIDrawings::Read("L 2 3").IsError());
    CHECK(FUIDrawings::Read("M 2").IsError());
    CHECK(FUIDrawings::Read("M 2 3 Q 4").IsError());
    CHECK(FUIDrawings::Read("").IsOk());
}
