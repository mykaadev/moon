#pragma once

#include "Core/CoreMinimal.h"

// The audio volumes: audio.Volume and one setting per standard bus
struct FAudioSettings final
{
    /** The area of these settings */
    static constexpr FStringView Prefix = "audio";

    /** The section of the settings panels that shows them */
    static constexpr FStringView Section = "Audio";

    /** How loud every sound plays, on top of each sound's own volume */
    MPROPERTY(Setting, ClampMin(0.0f), ClampMax(1.0f), Tooltip("How loud every sound plays, from 0 (silent) to 1"))
    float Volume = 1.0f;

    /** How loud the sounds of the Music bus play */
    MPROPERTY(Setting, ClampMin(0.0f), ClampMax(1.0f), Tooltip("How loud the sounds of the Music bus play, from 0 (silent) to 1"))
    float MusicVolume = 1.0f;

    /** How loud the sounds of the Effects bus play */
    MPROPERTY(Setting, ClampMin(0.0f), ClampMax(1.0f), Tooltip("How loud the sounds of the Effects bus play, from 0 (silent) to 1"))
    float EffectsVolume = 1.0f;

    /** How loud the sounds of the UI bus play */
    MPROPERTY(Setting, ClampMin(0.0f), ClampMax(1.0f), Tooltip("How loud the sounds of the UI bus play, from 0 (silent) to 1"))
    float UIVolume = 1.0f;

    /** True for a player who wears headphones */
    MPROPERTY(Setting, Tooltip("For a player who wears headphones: each ear hears a sound at its own moment and in its own way, so one hears from where it comes"))
    bool bHeadphones = false;

    /** How many sounds are mixed at once */
    MPROPERTY(Setting, Advanced, ClampMin(1), ClampMax(512), Tooltip("How many sounds are heard at once. When more play, the loudest are. It counts from the next start on"))
    int32 MostVoices = 64;

    /** How many lines the sounds send through the scene in a frame */
    MPROPERTY(Setting, Advanced, ClampMin(4), ClampMax(1000), Tooltip("How many lines a frame looks for walls around the sounds with. More follow quick changes sooner and cost more"))
    int32 Rays = 40;
};
