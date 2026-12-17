#pragma once

#include "CoreMinimal.h"
#include "Reflection/PropertyMarkers.h"

// The audio volumes: audio.Volume and one setting per standard bus
struct FAudioSettings final
{
    /** The area of these settings */
    static constexpr FStringView Prefix = "audio";

    /** The section of the settings panels that shows them */
    static constexpr FStringView Section = "Audio";

    /** How loud every sound plays, on top of each sound's own volume */
    MPROPERTY(Setting, Tooltip("How loud every sound plays, from 0 (silent) to 1"))
    float Volume = 1.0f;

    /** How loud the sounds of the Music bus play */
    MPROPERTY(Setting, Tooltip("How loud the sounds of the Music bus play, from 0 (silent) to 1"))
    float MusicVolume = 1.0f;

    /** How loud the sounds of the Effects bus play */
    MPROPERTY(Setting, Tooltip("How loud the sounds of the Effects bus play, from 0 (silent) to 1"))
    float EffectsVolume = 1.0f;

    /** How loud the sounds of the UI bus play */
    MPROPERTY(Setting, Tooltip("How loud the sounds of the UI bus play, from 0 (silent) to 1"))
    float UIVolume = 1.0f;
};
