#include "Math/FCurve.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"

#include <doctest/doctest.h>

// A type with a curve, as a component or a data asset holds one
struct FCurveHolder final
{
    MPROPERTY(EditAnywhere)
    FCurve Falloff = FCurve::MakeLine(0.0f, 1.0f, 100.0f, 0.5f);
};

TEST_CASE("A curve holds its ends beyond its keys, and follows each segment's mode between them")
{
    FCurve Curve = FCurve::MakeLine(0.0f, 1.0f, 100.0f, 0.5f);
    CHECK(Curve.Evaluate(-10.0f) == 1.0f);
    CHECK(Curve.Evaluate(50.0f) == doctest::Approx(0.75f));
    CHECK(Curve.Evaluate(500.0f) == 0.5f);
    CHECK(FCurve().Evaluate(3.0f) == 0.0f);

    Curve.Keys[0].Mode = ECurveMode::Constant;
    CHECK(Curve.Evaluate(99.0f) == 1.0f);

    // A cubic segment with flat ends eases: half way it is half way, and near the start it barely moves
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

TEST_CASE("Keys stay sorted by time as they are added, moved and removed")
{
    FCurve Curve;
    CHECK(Curve.AddKey(10.0f, 1.0f) == 0);
    CHECK(Curve.AddKey(0.0f, 0.0f) == 0);
    CHECK(Curve.AddKey(5.0f, 2.0f) == 1);
    CHECK(Curve.Keys[1].ArriveTangent == doctest::Approx(0.1f));
    CHECK(Curve.MoveKey(0, 20.0f, 3.0f) == 2);
    CHECK(Curve.Keys[0].Time == 5.0f);
    Curve.RemoveKey(0);
    CHECK(Curve.Keys.Num() == 2);
    CHECK(Curve.Keys[0].Time == 10.0f);
}

TEST_CASE("A curve saves as one line of text and reads back the same")
{
    FCurve Curve = FCurve::MakeLine(0.0f, 1.0f, 800.0f, 0.25f);
    Curve.AddKey(400.0f, 0.9f, ECurveMode::Cubic);
    const TOptional<FCurve> Read = FCurve::FromText(Curve.ToText());
    REQUIRE(Read.IsSet());
    CHECK(Read.GetValue() == Curve);
    CHECK(FCurve::FromText("").IsSet());
    CHECK_FALSE(FCurve::FromText("0 1 0 0 bouncy").IsSet());
    CHECK_FALSE(FCurve::FromText("5 1 0 0 linear; 1 0 0 0 linear").IsSet());

    // As a property, it is a quoted string in a table
    FCurveHolder Holder;
    Holder.Falloff.Keys[1].Value = 0.1f;
    const FString Text = FPropertyText::Write(FReflection::GetStruct<FCurveHolder>(), &Holder);
    CHECK(Text.Contains("Falloff = \"0 1"));
    FCurveHolder Back;
    REQUIRE(FPropertyText::Read(FReflection::GetStruct<FCurveHolder>(), &Back, Text).IsOk());
    CHECK(Back.Falloff == Holder.Falloff);
    CHECK(FPropertyText::Read(FReflection::GetStruct<FCurveHolder>(), &Back, "Falloff = 3").IsError());
}
