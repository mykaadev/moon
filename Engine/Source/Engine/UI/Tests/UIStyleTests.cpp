#include "UI/Data/FUIStyle.h"
#include "UI/Library/FUIStyles.h"

#include <doctest/doctest.h>

// The expected colors are the tokens of the approved design, "Moon UI language", in
// Engine/Docs/Private/Planning/UI/Canvas/StyleGuide.dc.html
TEST_CASE("The default style uses the colors of the approved design")
{
    const FUIColors Colors = FUIStyles::Make().Colors;
    CHECK(Colors.Chrome == FColor::FromHex(0x0C0E11));
    CHECK(Colors.Base == FColor::FromHex(0x111317));
    CHECK(Colors.Panel == FColor::FromHex(0x181B21));
    CHECK(Colors.RowAlt == FColor::FromHex(0x1C1F26));
    CHECK(Colors.Raised == FColor::FromHex(0x1D2027));
    CHECK(Colors.Section == FColor::FromHex(0x20242C));
    CHECK(Colors.Field == FColor::FromHex(0x0F1115));
    CHECK(Colors.Hover == FColor::FromHex(0x262A33));
    CHECK(Colors.Line == FColor::FromHex(0x2B303A));
    CHECK(Colors.Text == FColor::FromHex(0xE4E7EC));
    CHECK(Colors.TextMuted == FColor::FromHex(0xA0A7B4));
    CHECK(Colors.TextFaint == FColor::FromHex(0x858D9B));
    CHECK(Colors.Accent == FColor::FromHex(0x86A9F4));
    CHECK(Colors.Ok == FColor::FromHex(0x7DCB9A));
    CHECK(Colors.Warning == FColor::FromHex(0xE6B061));
    CHECK(Colors.Error == FColor::FromHex(0xEE7D86));
    CHECK(Colors.Special == FColor::FromHex(0xC2B0F4));
    CHECK(Colors.Code == FColor::FromHex(0x8FD3E0));
    CHECK(Colors.AxisX == FColor::FromHex(0xEE6B6B));
    CHECK(Colors.AxisY == FColor::FromHex(0x7DCB7A));
    CHECK(Colors.AxisZ == FColor::FromHex(0x6E9BF5));
}

// The design requires 4.5:1 for text (WCAG AA). Text sits on panels, striped rows, section
// headers, popups and fields, so every text color must pass on each of them
TEST_CASE("Every text color is readable on every surface that holds text")
{
    const FUIStyle Style = FUIStyles::Make();
    const FUIColors& Colors = Style.Colors;
    const FColor Surfaces[] = {Colors.Panel, Colors.RowAlt, Colors.Section, Colors.Raised, Colors.Field};
    const EUITone Tones[] = {EUITone::Normal, EUITone::Muted, EUITone::Faint, EUITone::Accent, EUITone::Ok, EUITone::Warning, EUITone::Error, EUITone::Special, EUITone::Code};
    for (const FColor Surface : Surfaces)
    {
        for (const EUITone Tone : Tones)
        {
            CAPTURE(static_cast<int32>(Tone));
            CHECK(FColor::GetContrastRatio(FUIStyles::GetToneColor(Style, Tone), Surface) >= 4.5f);
        }
    }
    CHECK(FColor::GetContrastRatio(Colors.OnAccent, Colors.Accent) >= 4.5f);
}

TEST_CASE("Hues and icons map to the theme's colors and the icon font's characters")
{
    const FUIStyle Style = FUIStyles::Make();
    CHECK(FUIStyles::GetHueColor(Style, EUIHue::Blue) == Style.Colors.HueBlue);
    CHECK(FUIStyles::GetHueColor(Style, EUIHue::Violet) == Style.Colors.HueViolet);
    CHECK(FUIStyles::GetIconGlyph(EUIIcon::None) == 0);
    CHECK(FUIStyles::GetIconGlyph(EUIIcon::Play) == 0xE13C);
    CHECK(FUIStyles::GetIconGlyph(EUIIcon::LayoutPanelTop) == 0xE471);
    CHECK(FUIStyles::GetIconGlyph(EUIIcon::Count) == 0);
}
