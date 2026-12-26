#include "ProceduralContent/Points/Libraries/LScatterLibrary.h"

#include <doctest/doctest.h>

namespace
{
}

TEST_CASE("A jittered grid gives the same points wherever two areas overlap")
{
    const TArray<FProceduralPoint> Left = LScatterLibrary::JitteredGrid(FVector2(0.0f, 0.0f), FVector2(2000.0f, 2000.0f), 200.0f, 0.8f, 5);
    const TArray<FProceduralPoint> Right = LScatterLibrary::JitteredGrid(FVector2(1000.0f, 0.0f), FVector2(3000.0f, 2000.0f), 200.0f, 0.8f, 5);
    CHECK(Left.Num() > 90);
    int32 Shared = 0;
    int32 Missing = 0;
    for (const FProceduralPoint& Point : Left)
    {
        if (Point.Location.X >= 1000.0f)
        {
            const bool bFound = Right.FindByPredicate([&Point](const FProceduralPoint& Other)
            {
                return Other.Location == Point.Location && Other.Seed == Point.Seed;
            }) != nullptr;
            Shared += bFound ? 1 : 0;
            Missing += bFound ? 0 : 1;
        }
    }
    CHECK(Shared > 40);
    CHECK(Missing == 0);
}
