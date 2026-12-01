#include "UI/FUIStyle.h"

FUIMetrics FUIMetrics::ForDensity(EUIDensity Density)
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

FUIStyle FUIStyle::Make(EUIDensity Density, float Scale)
{
    ENGINE_CHECKF(Scale > 0.0f, "The UI scale must be positive.");

    FUIStyle Style;
    Style.Metrics = FUIMetrics::ForDensity(Density);
    Style.Density = Density;
    Style.Scale = Scale;
    return Style;
}

FUIChipColors FUIStyle::GetChipColors(EUITone Tone) const
{
    switch (Tone)
    {
    case EUITone::Normal:  return {Colors.ChipNeutral, Colors.ChipNeutralText};
    case EUITone::Muted:   return {Colors.ChipMuted, Colors.ChipMutedText};
    case EUITone::Faint:   return {Colors.ChipMuted, Colors.ChipMutedText};
    case EUITone::Quiet:   return {Colors.ChipMuted, Colors.ChipMutedText};
    case EUITone::Dim:     return {Colors.ChipMuted, Colors.ChipMutedText};
    case EUITone::Accent:  return {Colors.ChipAccent, Colors.ChipAccentText};
    case EUITone::Ok:      return {Colors.ChipOk, Colors.ChipOkText};
    case EUITone::Warning: return {Colors.ChipWarning, Colors.ChipWarningText};
    case EUITone::Error:   return {Colors.ChipError, Colors.ChipErrorText};
    case EUITone::Agent:   return {Colors.ChipAgent, Colors.ChipAgentText};
    case EUITone::Prefab:  return {Colors.ChipPrefab, Colors.ChipPrefabText};
    }
    return {Colors.ChipNeutral, Colors.ChipNeutralText};
}

FColor FUIStyle::GetToneColor(EUITone Tone) const
{
    switch (Tone)
    {
    case EUITone::Normal:  return Colors.Text;
    case EUITone::Muted:   return Colors.TextMuted;
    case EUITone::Faint:   return Colors.TextFaint;
    case EUITone::Quiet:   return Colors.TextQuiet;
    case EUITone::Dim:     return Colors.TextDim;
    case EUITone::Accent:  return Colors.Accent;
    case EUITone::Ok:      return Colors.Ok;
    case EUITone::Warning: return Colors.Warning;
    case EUITone::Error:   return Colors.Error;
    case EUITone::Agent:   return Colors.Agent;
    case EUITone::Prefab:  return Colors.Prefab;
    }
    return Colors.Text;
}
