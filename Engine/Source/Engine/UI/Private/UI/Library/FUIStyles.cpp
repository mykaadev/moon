#include "UI/Library/FUIStyles.h"

FUIMetrics FUIStyles::GetMetrics(EUIDensity Density)
{
    FUIMetrics Metrics;
    if (Density == EUIDensity::Comfortable)
    {
        Metrics.WindowPadding = {10.0f, 8.0f};
        Metrics.FramePadding = {8.0f, 5.0f};
        Metrics.ItemSpacing = {8.0f, 6.0f};
        Metrics.CellPadding = {6.0f, 3.0f};
        Metrics.GroupSpacing = 12.0f;
        Metrics.Rounding = 4.0f;
        Metrics.ScrollbarSize = 12.0f;
        Metrics.RowHeight = 26.0f;
        Metrics.TextSize = 13.0f;
        Metrics.MonoSize = 12.0f;
        Metrics.TitleSize = 17.0f;
        Metrics.SectionSize = 10.5f;
        Metrics.SmallSize = 11.5f;
        Metrics.MonoSmallSize = 11.0f;
    }
    return Metrics;
}

FUIStyle FUIStyles::Make(EUIDensity Density, float Scale)
{
    ENGINE_CHECKF(Scale > 0.0f, "The UI scale must be positive.");

    FUIStyle Style;
    Style.Metrics = GetMetrics(Density);
    Style.Density = Density;
    Style.Scale = Scale;
    return Style;
}

FUIChipColors FUIStyles::GetChipColors(const FUIStyle& Style, EUITone Tone)
{
    switch (Tone)
    {
    case EUITone::Normal:  return {Style.Colors.ChipNeutral, Style.Colors.ChipNeutralText};
    case EUITone::Muted:   return {Style.Colors.ChipMuted, Style.Colors.ChipMutedText};
    case EUITone::Faint:   return {Style.Colors.ChipMuted, Style.Colors.ChipMutedText};
    case EUITone::Quiet:   return {Style.Colors.ChipMuted, Style.Colors.ChipMutedText};
    case EUITone::Dim:     return {Style.Colors.ChipMuted, Style.Colors.ChipMutedText};
    case EUITone::Accent:  return {Style.Colors.ChipAccent, Style.Colors.ChipAccentText};
    case EUITone::Ok:      return {Style.Colors.ChipOk, Style.Colors.ChipOkText};
    case EUITone::Warning: return {Style.Colors.ChipWarning, Style.Colors.ChipWarningText};
    case EUITone::Error:   return {Style.Colors.ChipError, Style.Colors.ChipErrorText};
    case EUITone::Agent:   return {Style.Colors.ChipAgent, Style.Colors.ChipAgentText};
    case EUITone::Prefab:  return {Style.Colors.ChipPrefab, Style.Colors.ChipPrefabText};
    }
    return {Style.Colors.ChipNeutral, Style.Colors.ChipNeutralText};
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
    case EUITone::Agent:   return Style.Colors.Agent;
    case EUITone::Prefab:  return Style.Colors.Prefab;
    }
    return Style.Colors.Text;
}

TArrayView<const EUIDensity> FUIStyles::GetDensities()
{
    return Densities;
}

FStringView FUIStyles::GetDensityName(EUIDensity Density)
{
    switch (Density)
    {
    case EUIDensity::Compact:     return "Compact";
    case EUIDensity::Comfortable: return "Comfortable";
    }
    return "Compact";
}

TOptional<EUIDensity> FUIStyles::FindDensity(FStringView Name)
{
    for (const EUIDensity Density : Densities)
    {
        if (Name.Equals(GetDensityName(Density), ECaseSensitivity::Insensitive))
        {
            return Density;
        }
    }
    return {};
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

FUIButtonColors FUIStyles::GetButtonColors(const FUIStyle& Style, EUIButton Kind)
{
    const FUIColors& Colors = Style.Colors;
    FColor Fill = Colors.Control;
    FColor Hovered = FColor::Lerp(Colors.Control, FColor::White(), 0.06f);
    FColor Pressed = Colors.ControlActive;
    FColor Border = Colors.ControlLine;
    FColor TextColor = Colors.Text;
    switch (Kind)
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
    return {.Fill = Fill, .Hovered = Hovered, .Pressed = Pressed, .Border = Border, .Text = TextColor};
}

EUIIcon FUIStyles::GetMessageIcon(EUITone Tone)
{
    switch (Tone)
    {
    case EUITone::Error:   return EUIIcon::Error;
    case EUITone::Warning: return EUIIcon::Warning;
    case EUITone::Ok:      return EUIIcon::Success;
    default:               return EUIIcon::Info;
    }
}

EUITone FUIStyles::GetNotifyTone(EUINotify Kind)
{
    switch (Kind)
    {
    case EUINotify::Info:    return EUITone::Accent;
    case EUINotify::Success: return EUITone::Ok;
    case EUINotify::Warning: return EUITone::Warning;
    case EUINotify::Error:   return EUITone::Error;
    }
    return EUITone::Accent;
}
