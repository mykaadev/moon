#include "ProceduralContent/Picking/Libraries/LParameterPickLibrary.h"

#include <doctest/doctest.h>

namespace
{
    /** A choice with the stretches Ranges, as (Min, Max) pairs */
    FParameterChoice MakeChoice(std::initializer_list<FParameterRange> Ranges, float Offset = 0.0f)
    {
        FParameterChoice Choice;
        for (const FParameterRange& Range : Ranges)
        {
            Choice.Ranges.Add(Range);
        }
        Choice.Offset = Offset;
        return Choice;
    }

    /** The stretch from Min to Max */
    FParameterRange MakeRange(float Min, float Max)
    {
        FParameterRange Range;
        Range.Min = Min;
        Range.Max = Max;
        return Range;
    }
}

TEST_CASE("The nearest choice wins: inside its stretches it is 0 away, outside by the gaps")
{
    // Temperature, then wetness
    const FParameterChoice Choices[] = {
        MakeChoice({MakeRange(-1.0f, 0.0f), MakeRange(-1.0f, 1.0f)}),  // Cold
        MakeChoice({MakeRange(0.0f, 1.0f), MakeRange(-1.0f, 0.0f)}),   // Desert
        MakeChoice({MakeRange(0.0f, 1.0f), MakeRange(0.0f, 1.0f)}),    // Jungle
    };
    const float Cold[] = {-0.5f, 0.3f};
    const float Desert[] = {0.6f, -0.4f};
    const float Jungle[] = {0.6f, 0.7f};
    CHECK(LParameterPickLibrary::Pick(Choices, Cold) == 0);
    CHECK(LParameterPickLibrary::Pick(Choices, Desert) == 1);
    CHECK(LParameterPickLibrary::Pick(Choices, Jungle) == 2);

    const float Outside[] = {2.0f, 3.0f};
    CHECK(LParameterPickLibrary::GetDistance(Choices[2], Outside) == doctest::Approx(LMathLibrary::Sqrt(1.0f + 4.0f)));
    CHECK(LParameterPickLibrary::GetDistance(Choices[2], Jungle) == 0.0f);

    // A missing parameter takes any value, and an offset makes a choice farther everywhere
    const FParameterChoice Loose = MakeChoice({MakeRange(0.0f, 1.0f)}, 0.25f);
    CHECK(LParameterPickLibrary::GetDistance(Loose, Jungle) == doctest::Approx(0.25f));
    const TArray<FParameterChoice> None;
    CHECK(LParameterPickLibrary::Pick(None, Jungle) == IndexNone);
}

TEST_CASE("Blending shares a place among the choices near it, and the shares change smoothly across a border")
{
    const FParameterChoice Choices[] = {
        MakeChoice({MakeRange(-1.0f, 0.0f)}),
        MakeChoice({MakeRange(0.2f, 1.0f)}),
    };
    const float Middle[] = {0.1f};
    const TArray<FPickWeight> Even = LParameterPickLibrary::Blend(Choices, Middle, 0.5f);
    REQUIRE(Even.Num() == 2);
    CHECK(Even[0].Weight == doctest::Approx(0.5f));
    CHECK(Even[1].Weight == doctest::Approx(0.5f));

    const float NearFirst[] = {0.05f};
    const TArray<FPickWeight> Leaning = LParameterPickLibrary::Blend(Choices, NearFirst, 0.5f);
    REQUIRE(Leaning.Num() == 2);
    CHECK(Leaning[0].Index == 0);
    CHECK(Leaning[0].Weight > Leaning[1].Weight);
    CHECK(Leaning[0].Weight + Leaning[1].Weight == doctest::Approx(1.0f));

    const float Deep[] = {-0.9f};
    const TArray<FPickWeight> Alone = LParameterPickLibrary::Blend(Choices, Deep, 0.5f);
    REQUIRE(Alone.Num() == 1);
    CHECK(Alone[0].Index == 0);
    CHECK(Alone[0].Weight == 1.0f);
    CHECK(LParameterPickLibrary::Blend(Choices, Middle, 0.0f).Num() == 1);
}
