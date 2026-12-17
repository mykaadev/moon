#include "Math/FColor.h"
#include "Math/FLinearColor.h"

#include <doctest/doctest.h>

TEST_CASE("FColor::FromHex reads colors as design documents write them")
{
    CHECK(FColor::FromHex(0x86A9F4) == FColor(134, 169, 244, 255));
    CHECK(FColor::FromHex(0x181B21, 56) == FColor(24, 27, 33, 56));
}

// Reference values: WCAG 2 defines black on white as 21:1, and the WebAIM contrast checker
// gives 4.54:1 for #767676 on white, the darkest grey that passes for text on white
TEST_CASE("FColor::GetContrastRatio matches the WCAG reference values")
{
    CHECK(FColor::GetContrastRatio(FColor::Black(), FColor::White()) == doctest::Approx(21.0f));
    CHECK(FColor::GetContrastRatio(FColor::FromHex(0x767676), FColor::White()) == doctest::Approx(4.54f).epsilon(0.005));
    CHECK(FColor::GetContrastRatio(FColor::White(), FColor::FromHex(0x767676)) == doctest::Approx(4.54f).epsilon(0.005));
    CHECK(FColor::GetContrastRatio(FColor::Red(), FColor::Red()) == doctest::Approx(1.0f));
}

TEST_CASE("Colors come from a hue, a saturation and a value")
{
    CHECK(FColor::FromHsv(0.0f, 1.0f, 1.0f) == FColor(255, 0, 0, 255));
    CHECK(FColor::FromHsv(120.0f, 1.0f, 1.0f) == FColor(0, 255, 0, 255));
    CHECK(FColor::FromHsv(240.0f, 1.0f, 1.0f) == FColor(0, 0, 255, 255));
    CHECK(FColor::FromHsv(60.0f, 1.0f, 1.0f) == FColor(255, 255, 0, 255));
    CHECK(FColor::FromHsv(360.0f, 1.0f, 1.0f) == FColor(255, 0, 0, 255));
    CHECK(FColor::FromHsv(0.0f, 0.0f, 0.5f, 10) == FColor(128, 128, 128, 10));
}

TEST_CASE("FColor reads and writes its hex text")
{
    CHECK(FColor(0x12, 0xAB, 0x00, 0xFF).ToText() == FString("#12AB00FF"));
    CHECK(FColor::FromText("#12AB00FF") == FColor(0x12, 0xAB, 0x00, 0xFF));
    CHECK(FColor::FromText("#12ab00") == FColor(0x12, 0xAB, 0x00, 0xFF));
    CHECK_FALSE(FColor::FromText("#12AB0G").IsSet());
    CHECK_FALSE(FColor::FromText("12AB00").IsSet());
}

TEST_CASE("Display colors become linear light")
{
    CHECK(FLinearColor::FromColor(FColor::White()).R == doctest::Approx(1.0f));
    CHECK(FLinearColor::FromColor(FColor::Black()).G == doctest::Approx(0.0f));
    CHECK(FLinearColor::FromColor(FColor(128, 128, 128, 255)).B == doctest::Approx(0.2158f).epsilon(0.001));
    CHECK((FLinearColor::FromColor(FColor::White()) * 1000.0f).R == doctest::Approx(1000.0f));
}
