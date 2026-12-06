#include "Math/Library/FEasing.h"

#include <doctest/doctest.h>

TEST_CASE("Every easing starts at 0 and ends at 1, and the shapes bend as their names say")
{
    for (int32 Value = 0; Value <= static_cast<int32>(EEase::OutBounce); ++Value)
    {
        const EEase Ease = static_cast<EEase>(Value);
        CAPTURE(Value);
        CHECK(FEasing::Apply(Ease, 0.0f) == doctest::Approx(0.0f).epsilon(0.001));
        CHECK(FEasing::Apply(Ease, 1.0f) == doctest::Approx(1.0f).epsilon(0.001));
    }
    CHECK(FEasing::Apply(EEase::Linear, 0.25f) == 0.25f);
    CHECK(FEasing::Apply(EEase::InQuad, 0.5f) == doctest::Approx(0.25f));
    CHECK(FEasing::Apply(EEase::OutQuad, 0.5f) == doctest::Approx(0.75f));
    CHECK(FEasing::Apply(EEase::InOutCubic, 0.5f) == doctest::Approx(0.5f));
    CHECK(FEasing::Apply(EEase::OutBack, 0.6f) > 1.0f);
    CHECK(FEasing::Apply(EEase::InBack, 0.2f) < 0.0f);
    CHECK(FEasing::Apply(EEase::Linear, 3.0f) == 1.0f);
}
