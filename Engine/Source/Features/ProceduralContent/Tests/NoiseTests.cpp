#include "ProceduralContent/Noise/Libraries/LNoiseLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("Noise gives the same value for the same seed and point, and another for another seed")
{
    const FNoiseSettings Settings;
    const FVector2 Point = FVector2(12345.0f, -6789.0f);
    CHECK(LNoiseLibrary::Sample(Settings, 7, Point) == LNoiseLibrary::Sample(Settings, 7, Point));
    CHECK(LNoiseLibrary::Sample(Settings, 7, Point) != LNoiseLibrary::Sample(Settings, 8, Point));
    CHECK(LNoiseLibrary::Gradient(3, FVector(1.5f, 2.25f, -0.75f)) == LNoiseLibrary::Gradient(3, FVector(1.5f, 2.25f, -0.75f)));

    // Gradient noise is 0 at whole points and changes smoothly between them
    CHECK(LNoiseLibrary::Gradient(3, FVector2(4.0f, -2.0f)) == 0.0f);
    CHECK(LMathLibrary::Abs(LNoiseLibrary::Gradient(3, FVector2(4.5f, 0.5f)) - LNoiseLibrary::Gradient(3, FVector2(4.501f, 0.5f))) < 0.01f);
}
