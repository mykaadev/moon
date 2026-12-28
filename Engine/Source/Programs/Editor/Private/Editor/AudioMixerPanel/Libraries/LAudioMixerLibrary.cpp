#include "Editor/AudioMixerPanel/Libraries/LAudioMixerLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Audio/Subsystems/SAudioSubsystem.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Core/Settings/Types/SettingsTypes.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Editor/Common/Libraries/LEditorTextLibrary.h"
#include "Editor/Objects/MEditor.h"

// A strip's group and the setting that holds its volume
struct FAudioStrip final
{
    FStringView Name;
    FStringView Setting;
};

// The strips; the first is for every sound
static constexpr FAudioStrip Strips[] = {
    {"Master", "audio.Volume"},
    {"Music", "audio.MusicVolume"},
    {"Effects", "audio.EffectsVolume"},
    {"UI", "audio.UIVolume"},
};
static constexpr int32 StripCount = GetArrayCount(Strips);

// How much of the meter's height a peak falls in a second
static constexpr float PeakFall = 0.35f;

FAudioMixerView LAudioMixerLibrary::GetView(FAudioMixerData& Data, MEditor& Editor, float Seconds)
{
    const SAudioSubsystem& Audio = Editor.GetApplication().GetSubsystem<SAudioSubsystem>();
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TArray<FPlayingSound> Playing = Audio.GetPlaying();
    const MSettingRegistry& Settings = Editor.GetApplication().GetSubsystem<MSettingRegistry>();
    FAudioMixerView View;
    for (int32 Index = 0; Index < StripCount; ++Index)
    {
        const bool bMaster = Index == 0;
        FAudioStripView Strip;
        Strip.Name = Strips[Index].Name;
        Strip.Setting = Strips[Index].Setting;
        Strip.Volume = bMaster ? Audio.GetMasterVolume() : Audio.GetBusVolume(Strip.Name);
        Strip.bMuted = bMaster ? Audio.IsMuted() : Audio.IsBusMuted(Strip.Name);
        View.Strips.Add(Strip);

        const TOptional<FSettingInfo> Info = Settings.FindSetting(Strip.Setting);
        View.bCanReset = View.bCanReset || Strip.bMuted
            || (Info.IsSet() && Info.GetValue().LayerValues[static_cast<int32>(ESettingLayer::Project)].IsSet());
    }
    for (const FPlayingSound& Sound : Playing)
    {
        // The most its sounds can add up to; Master has those of every group
        for (FAudioStripView& Strip : View.Strips)
        {
            if (&Strip == &View.Strips[0] || Sound.Bus == Strip.Name)
            {
                Strip.Level = Strip.Level + Sound.Level;
            }
        }
        const FAssetEntry* const Entry = Assets.FindAsset(Sound.Asset);
        FAudioSoundView Row;
        Row.Name = Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : FString("Sound");
        if (!LTextSearchLibrary::Matches(Data.Search, {Row.Name, Sound.Bus}))
        {
            continue;
        }
        Row.Bus = Sound.Bus;
        Row.Volume = FString::Format("{:.2f}", Sound.Volume);
        Row.Distance = Sound.Distance.IsSet() ? LEditorTextLibrary::FormatLength(Sound.Distance.GetValue()) : FString("\xE2\x80\x94");
        Row.Pan = Sound.Pan;
        Row.bLoop = Sound.bLoop;
        Row.bSilent = Sound.Volume <= 0.0f;
        View.Sounds.Add(MoveTemp(Row));
    }

    // A peak stays a while and falls slowly, so a short sound can be read
    Data.Peaks.SetNum(StripCount);
    for (int32 Index = 0; Index < StripCount; ++Index)
    {
        FVector2& Peak = Data.Peaks[Index];
        const FVector2 Level = View.Strips[Index].Level;
        Peak.X = LMathLibrary::Max(Level.X, GetVolume(LMathLibrary::Max(GetPlace(Peak.X) - PeakFall * Seconds, 0.0f)));
        Peak.Y = LMathLibrary::Max(Level.Y, GetVolume(LMathLibrary::Max(GetPlace(Peak.Y) - PeakFall * Seconds, 0.0f)));
        View.Strips[Index].Peak = Peak;
    }
    Data.Most = LMathLibrary::Max(Data.Most, Playing.Num());
    if (Data.Most > 0)
    {
        View.Summary = FString::Format("{} playing, at most {}", Playing.Num(), Data.Most);
    }
    return View;
}

void LAudioMixerLibrary::HearVolume(MEditor& Editor, int32 Index, float Volume)
{
    SAudioSubsystem& Audio = Editor.GetApplication().GetSubsystem<SAudioSubsystem>();
    if (Index == 0)
    {
        Audio.SetMasterVolume(Volume);
        return;
    }
    Audio.SetBusVolume(Strips[Index].Name, Volume);
}

TResult<FString> LAudioMixerLibrary::SaveVolume(MEditor& Editor, int32 Index, float Volume)
{
    ENGINE_RETURN_IF_ERROR(Editor.GetApplication().SetSetting(Strips[Index].Setting, FString::Format("{:.3f}", Volume), ESettingLayer::Project));
    return FString();
}

void LAudioMixerLibrary::ToggleMute(MEditor& Editor, int32 Index)
{
    SAudioSubsystem& Audio = Editor.GetApplication().GetSubsystem<SAudioSubsystem>();
    if (Index == 0)
    {
        Audio.SetMuted(!Audio.IsMuted());
        return;
    }
    Audio.SetBusMuted(Strips[Index].Name, !Audio.IsBusMuted(Strips[Index].Name));
}

TResult<FString> LAudioMixerLibrary::Reset(FAudioMixerData& Data, MEditor& Editor)
{
    SAudioSubsystem& Audio = Editor.GetApplication().GetSubsystem<SAudioSubsystem>();
    Data.Most = 0;
    Audio.SetMuted(false);
    for (int32 Index = 0; Index < StripCount; ++Index)
    {
        if (Index > 0)
        {
            Audio.SetBusMuted(Strips[Index].Name, false);
        }
        ENGINE_RETURN_IF_ERROR(Editor.GetApplication().ResetSetting(Strips[Index].Setting, ESettingLayer::Project));
    }
    return FString();
}

float LAudioMixerLibrary::GetPlace(float Volume)
{
    // The ear hears steps, not amounts: a half as loud is most of the way up
    return LMathLibrary::Pow(LMathLibrary::Clamp(Volume, 0.0f, 1.0f), 1.0f / 3.0f);
}

float LAudioMixerLibrary::GetVolume(float Place)
{
    const float Clamped = LMathLibrary::Clamp(Place, 0.0f, 1.0f);
    return Clamped * Clamped * Clamped;
}

FString LAudioMixerLibrary::FormatDecibels(float Volume)
{
    return Volume > 0.0f ? FString::Format("{:.1f} dB", 20.0 * LMathLibrary::Log10(static_cast<double>(Volume)) + 0.0) : FString("silent");
}

FString LAudioMixerLibrary::FormatSide(const TOptional<float>& Pan)
{
    if (!Pan.IsSet())
    {
        return "\xE2\x80\x94";
    }
    const int32 Percent = static_cast<int32>(LMathLibrary::Round(LMathLibrary::Abs(Pan.GetValue()) * 100.0f));
    return Percent == 0 ? FString("middle") : FString::Format("{} {}%", Pan.GetValue() < 0.0f ? "left" : "right", Percent);
}