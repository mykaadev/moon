#include "ProceduralContent/Carving/Libraries/LTubesLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("A walk runs its length in steps, stays level without a pitch, and narrows at its ends")
{
    FTubeSettings Settings;
    Settings.Length = 10000.0f;
    Settings.Step = 250.0f;
    const TArray<FTubePoint> Tube = LTubesLibrary::Walk(FVector(0.0f, 0.0f, 500.0f), FVector::Forward(), Settings, 3);
    REQUIRE(Tube.Num() == 41);
    float Walked = 0.0f;
    for (int32 Index = 0; Index < Tube.Num(); ++Index)
    {
        REQUIRE(Tube[Index].Location.Z == doctest::Approx(500.0f));
        if (Index > 0)
        {
            Walked += (Tube[Index].Location - Tube[Index - 1].Location).Length();
        }
    }
    CHECK(Walked == doctest::Approx(10000.0f).epsilon(0.001));
    CHECK(Tube[0].Radius == 0.0f);
    CHECK(Tube.Last().Radius == doctest::Approx(0.0f).epsilon(0.001));
    CHECK(Tube[20].Radius > 300.0f * 0.6f);

    // It wanders, but the same seed walks the same way
    CHECK(Tube.Last().Location.Y != 0.0f);
    const TArray<FTubePoint> Again = LTubesLibrary::Walk(FVector(0.0f, 0.0f, 500.0f), FVector::Forward(), Settings, 3);
    CHECK(Again.Last().Location == Tube.Last().Location);
}
