#include "UI/Library/FUIStyles.h"

FUIStyle FUIStyles::Make(float Scale)
{
    ENGINE_CHECKF(Scale > 0.0f, "The UI scale must be positive.");

    FUIStyle Style;
    Style.Scale = Scale;
    return Style;
}

FUIChipColors FUIStyles::GetChipColors(const FUIStyle& Style, EUITone Tone)
{
    switch (Tone)
    {
    case EUITone::Normal:  return FUIChipColors(Style.Colors.ChipNeutral, Style.Colors.ChipNeutralText);
    case EUITone::Muted:   return FUIChipColors(Style.Colors.ChipMuted, Style.Colors.ChipMutedText);
    case EUITone::Faint:   return FUIChipColors(Style.Colors.ChipMuted, Style.Colors.ChipMutedText);
    case EUITone::Quiet:   return FUIChipColors(Style.Colors.ChipMuted, Style.Colors.ChipMutedText);
    case EUITone::Dim:     return FUIChipColors(Style.Colors.ChipMuted, Style.Colors.ChipMutedText);
    case EUITone::Accent:  return FUIChipColors(Style.Colors.ChipAccent, Style.Colors.ChipAccentText);
    case EUITone::Ok:      return FUIChipColors(Style.Colors.ChipOk, Style.Colors.ChipOkText);
    case EUITone::Warning: return FUIChipColors(Style.Colors.ChipWarning, Style.Colors.ChipWarningText);
    case EUITone::Error:   return FUIChipColors(Style.Colors.ChipError, Style.Colors.ChipErrorText);
    case EUITone::Special: return FUIChipColors(Style.Colors.ChipSpecial, Style.Colors.ChipSpecialText);
    case EUITone::Code:    return FUIChipColors(Style.Colors.ChipCode, Style.Colors.ChipCodeText);
    }
    return FUIChipColors(Style.Colors.ChipNeutral, Style.Colors.ChipNeutralText);
}

FColor FUIStyles::GetToneColor(const FUIStyle& Style, EUITone Tone)
{
    switch (Tone)
    {
    case EUITone::Normal:  return Style.Colors.Text;
    case EUITone::Muted:   return Style.Colors.TextMuted;
    case EUITone::Faint:   return Style.Colors.TextFaint;
    case EUITone::Quiet:   return Style.Colors.TextQuiet;
    case EUITone::Dim:     return Style.Colors.TextDim;
    case EUITone::Accent:  return Style.Colors.Accent;
    case EUITone::Ok:      return Style.Colors.Ok;
    case EUITone::Warning: return Style.Colors.Warning;
    case EUITone::Error:   return Style.Colors.Error;
    case EUITone::Special: return Style.Colors.Special;
    case EUITone::Code:    return Style.Colors.Code;
    }
    return Style.Colors.Text;
}

TArrayView<const float> FUIStyles::GetScales()
{
    return Scales;
}

FColor FUIStyles::GetSurfaceColor(const FUIStyle& Style, EUISurface Surface)
{
    const FUIColors& Colors = Style.Colors;
    switch (Surface)
    {
    case EUISurface::Chrome: return Colors.Chrome;
    case EUISurface::Base:   return Colors.Base;
    case EUISurface::Panel:  return Colors.Panel;
    case EUISurface::Raised: return Colors.Raised;
    case EUISurface::Field:  return Colors.Field;
    }
    return Colors.Panel;
}

FUIButtonColors FUIStyles::GetButtonColors(const FUIStyle& Style, EUIButton Type)
{
    const FUIColors& Colors = Style.Colors;
    FColor Fill = Colors.Control;
    FColor Hovered = FColor::Lerp(Colors.Control, FColor::White(), 0.06f);
    FColor Pressed = Colors.ControlActive;
    FColor Border = Colors.ControlLine;
    FColor TextColor = Colors.Text;
    switch (Type)
    {
    case EUIButton::Primary:
        Fill = Colors.Accent;
        Hovered = FColor::Lerp(Colors.Accent, FColor::White(), 0.12f);
        Pressed = FColor::Lerp(Colors.Accent, FColor::Black(), 0.12f);
        Border = Colors.Accent;
        TextColor = Colors.OnAccent;
        break;
    case EUIButton::Secondary:
        break;
    case EUIButton::Ghost:
        Fill = FColor::Transparent();
        Hovered = Colors.Hover;
        Border = FColor::Transparent();
        TextColor = Colors.TextCode;
        break;
    case EUIButton::Outline:
        Fill = FColor::Transparent();
        Hovered = Colors.Hover;
        Border = Colors.Line;
        TextColor = Colors.TextCode;
        break;
    case EUIButton::Alert:
        Fill = FColor::Transparent();
        Hovered = Colors.ChipError;
        Border = Colors.DangerLine;
        TextColor = Colors.ChipErrorText;
        break;
    case EUIButton::Danger:
        Fill = Colors.ChipError;
        Hovered = FColor::Lerp(Colors.ChipError, FColor::White(), 0.06f);
        Pressed = FColor::Lerp(Colors.ChipError, FColor::Black(), 0.12f);
        Border = Colors.DangerLine;
        TextColor = Colors.ChipErrorText;
        break;
    }
    FUIButtonColors Result;
    Result.Fill = Fill;
    Result.Hovered = Hovered;
    Result.Pressed = Pressed;
    Result.Border = Border;
    Result.Text = TextColor;
    return Result;
}

FColor FUIStyles::GetHueColor(const FUIStyle& Style, EUIHue Hue)
{
    switch (Hue)
    {
    case EUIHue::Gray:   return Style.Colors.HueGray;
    case EUIHue::Blue:   return Style.Colors.HueBlue;
    case EUIHue::Steel:  return Style.Colors.HueSteel;
    case EUIHue::Cyan:   return Style.Colors.HueCyan;
    case EUIHue::Teal:   return Style.Colors.HueTeal;
    case EUIHue::Mint:   return Style.Colors.HueMint;
    case EUIHue::Green:  return Style.Colors.HueGreen;
    case EUIHue::Sand:   return Style.Colors.HueSand;
    case EUIHue::Gold:   return Style.Colors.HueGold;
    case EUIHue::Amber:  return Style.Colors.HueAmber;
    case EUIHue::Orange: return Style.Colors.HueOrange;
    case EUIHue::Pink:   return Style.Colors.HuePink;
    case EUIHue::Violet: return Style.Colors.HueViolet;
    }
    return Style.Colors.HueGray;
}

uint32 FUIStyles::GetIconGlyph(EUIIcon Icon)
{
    static_assert(GetArrayCount(IconGlyphs) == static_cast<int32>(EUIIcon::Count), "Every EUIIcon needs a character, in its order.");
    const uint8 Index = static_cast<uint8>(Icon);
    return Index < static_cast<uint8>(EUIIcon::Count) ? IconGlyphs[Index] : 0;
}

EUIIcon FUIStyles::GetMessageIcon(EUITone Tone)
{
    switch (Tone)
    {
    case EUITone::Error:   return EUIIcon::CircleAlert;
    case EUITone::Warning: return EUIIcon::TriangleAlert;
    case EUITone::Ok:      return EUIIcon::CircleCheck;
    default:               return EUIIcon::Info;
    }
}

EUITone FUIStyles::GetNotifyTone(EUINotify Type)
{
    switch (Type)
    {
    case EUINotify::Info:    return EUITone::Accent;
    case EUINotify::Success: return EUITone::Ok;
    case EUINotify::Warning: return EUITone::Warning;
    case EUINotify::Error:   return EUITone::Error;
    }
    return EUITone::Accent;
}
