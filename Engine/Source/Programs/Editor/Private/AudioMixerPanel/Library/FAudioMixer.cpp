#include "AudioMixerPanel/Library/FAudioMixer.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Audio/MAudio.h"
#include "Common/Library/FEditorText.h"
#include "MEditor.h"
#include "Settings/SettingsTypes.h"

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

FAudioMixerView FAudioMixer::GetView(FAudioMixerData& Data, MEditor& Editor, float Seconds)
{
    const MAudio& Audio = Editor.GetApplication().GetSubsystem<MAudio>();
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TArray<FPlayingSound> Playing = Audio.GetPlaying();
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
        if (!Row.Name.Contains(Data.Search, ECaseSensitivity::Insensitive) && !Sound.Bus.Contains(Data.Search, ECaseSensitivity::Insensitive))
        {
            continue;
        }
        Row.Bus = Sound.Bus;
        Row.Volume = FString::Format("{:.2f}", Sound.Volume);
        Row.Distance = Sound.Distance.IsSet() ? FEditorText::FormatLength(Sound.Distance.GetValue()) : FString("\xE2\x80\x94");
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
        Peak.X = FMath::Max(Level.X, GetVolume(FMath::Max(GetPlace(Peak.X) - PeakFall * Seconds, 0.0f)));
        Peak.Y = FMath::Max(Level.Y, GetVolume(FMath::Max(GetPlace(Peak.Y) - PeakFall * Seconds, 0.0f)));
        View.Strips[Index].Peak = Peak;
    }
    Data.Most = FMath::Max(Data.Most, Playing.Num());
    View.Summary = FString::Format("{} playing, at most {}", Playing.Num(), Data.Most);
    return View;
}

void FAudioMixer::HearVolume(MEditor& Editor, int32 Index, float Volume)
{
    MAudio& Audio = Editor.GetApplication().GetSubsystem<MAudio>();
    if (Index == 0)
    {
        Audio.SetMasterVolume(Volume);
        return;
    }
    Audio.SetBusVolume(Strips[Index].Name, Volume);
}

TResult<FString> FAudioMixer::SaveVolume(MEditor& Editor, int32 Index, float Volume)
{
    ENGINE_RETURN_IF_ERROR(Editor.GetApplication().SetSetting(Strips[Index].Setting, FString::Format("{:.3f}", Volume), ESettingLayer::Project));
    return FString();
}

void FAudioMixer::ToggleMute(MEditor& Editor, int32 Index)
{
    MAudio& Audio = Editor.GetApplication().GetSubsystem<MAudio>();
    if (Index == 0)
    {
        Audio.SetMuted(!Audio.IsMuted());
        return;
    }
    Audio.SetBusMuted(Strips[Index].Name, !Audio.IsBusMuted(Strips[Index].Name));
}

TResult<FString> FAudioMixer::Reset(FAudioMixerData& Data, MEditor& Editor)
{
    MAudio& Audio = Editor.GetApplication().GetSubsystem<MAudio>();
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

float FAudioMixer::GetPlace(float Volume)
{
    // The ear hears steps, not amounts: a half as loud is most of the way up
    return FMath::Pow(FMath::Clamp(Volume, 0.0f, 1.0f), 1.0f / 3.0f);
}

float FAudioMixer::GetVolume(float Place)
{
    const float Clamped = FMath::Clamp(Place, 0.0f, 1.0f);
    return Clamped * Clamped * Clamped;
}

FString FAudioMixer::FormatDecibels(float Volume)
{
    return Volume > 0.0f ? FString::Format("{:.1f} dB", 20.0 * FMath::Log10(static_cast<double>(Volume)) + 0.0) : FString("silent");
}

FString FAudioMixer::FormatSide(const TOptional<float>& Pan)
{
    if (!Pan.IsSet())
    {
        return "\xE2\x80\x94";
    }
    const int32 Percent = static_cast<int32>(FMath::Round(FMath::Abs(Pan.GetValue()) * 100.0f));
    return Percent == 0 ? FString("middle") : FString::Format("{} {}%", Pan.GetValue() < 0.0f ? "left" : "right", Percent);
}