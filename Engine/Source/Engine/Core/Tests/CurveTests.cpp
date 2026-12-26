#include "Core/Math/Types/FCurve.h"
#include "CurveTestTypes.h"

#include <doctest/doctest.h>

TEST_CASE("A curve holds its ends beyond its keys, and follows each segment's mode between them")
{
    FCurve Curve = FCurve::MakeLine(0.0f, 1.0f, 100.0f, 0.5f);
    CHECK(Curve.Evaluate(-10.0f) == 1.0f);
    CHECK(Curve.Evaluate(50.0f) == doctest::Approx(0.75f));
    CHECK(Curve.Evaluate(500.0f) == 0.5f);
    CHECK(FCurve().Evaluate(3.0f) == 0.0f);

    Curve.Keys[0].Mode = ECurveMode::Constant;
    CHECK(Curve.Evaluate(99.0f) == 1.0f);

    // A cubic segment with flat ends eases: half way it is half way
    FCurveKey Start;
    Start.Time = 0.0f;
    Start.Value = 0.0f;
    FCurveKey End;
    End.Time = 1.0f;
    End.Value = 1.0f;
    Curve.Keys = {Start, End};
    CHECK(Curve.Evaluate(0.5f) == doctest::Approx(0.5f));
    CHECK(Curve.Evaluate(0.1f) < 0.1f);
}
