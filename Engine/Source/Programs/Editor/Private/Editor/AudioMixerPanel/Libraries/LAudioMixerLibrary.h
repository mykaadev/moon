#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/AudioMixerPanel/Types/AudioMixerPanelTypes.h"
#include "Editor/AudioMixerPanel/Types/FAudioMixerData.h"

// The library of the Audio Mixer: the volume of each group of sounds, and the sounds that play
class LAudioMixerLibrary final
{
public: // Functions
    LAudioMixerLibrary() = delete;

    /** What the mixer shows now; Seconds is how long the last frame took */
    [[nodiscard]] static FAudioMixerView GetView(FAudioMixerData& Data, class MEditor& Editor, float Seconds);

    /** Makes the strip Index play at Volume, without saving it yet */
    static void HearVolume(class MEditor& Editor, int32 Index, float Volume);

    /** Saves the volume of the strip Index in the project's settings */
    [[nodiscard]] static TResult<FString> SaveVolume(class MEditor& Editor, int32 Index, float Volume);

    /** Mutes the strip Index, or lets it be heard again; never saved */
    static void ToggleMute(class MEditor& Editor, int32 Index);

    /** Every volume back to its default, nothing muted */
    [[nodiscard]] static TResult<FString> Reset(FAudioMixerData& Data, class MEditor& Editor);

    /** Where on a fader Volume is, from 0 at the bottom to 1 at the top */
    [[nodiscard]] static float GetPlace(float Volume);

    /** The volume at Place of a fader */
    [[nodiscard]] static float GetVolume(float Place);

    /** Volume in decibels, such as "-6.0 dB" */
    [[nodiscard]] static FString FormatDecibels(float Volume);

    /** The side a sound comes from, such as "left 40%"; a dash without a place */
    [[nodiscard]] static FString FormatSide(const TOptional<float>& Pan);
};
