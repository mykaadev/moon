#pragma once

#include "Core/CoreMinimal.h"

// How well the sounds of the test settings mix
enum class ETestQuality : uint8
{
    Low,
    High,
};

// Settings of a test module, one of each type a setting holds
struct FTestSoundSettings final
{
    /** The area of these settings */
    static constexpr FStringView Prefix = "audio";

    /** The section of the settings panels that shows them */
    static constexpr FStringView Section = "Audio";

    /** How loud every sound plays */
    MPROPERTY(Setting, ClampMin(0.0f), ClampMax(1.0f), Tooltip("How loud every sound plays"))
    float Volume = 1.0f;

    /** True to play sounds */
    MPROPERTY(Setting, Tooltip("True to play sounds"))
    bool bEnabled = true;

    /** The most sounds at once */
    MPROPERTY(Setting, ReadAtStart, ClampMin(1.0f), Tooltip("The most sounds at once"))
    int32 MaxVoices = 32;

    /** The output device */
    MPROPERTY(Setting, Cheat, Tooltip("The output device"))
    FString Device = "Default";

    /** How well sounds mix */
    MPROPERTY(Setting, Tooltip("How well sounds mix"))
    ETestQuality Quality = ETestQuality::High;

    /** Not a setting */
    MPROPERTY()
    float Hidden = 2.0f;
};

// What a person chose in a test program
struct FTestLookSettings final
{
    /** The area of these settings */
    static constexpr FStringView Prefix = "look";

    /** The section of the settings panels that shows them */
    static constexpr FStringView Section = "Look";

    /** How wide the list is */
    MPROPERTY(Setting, Preference, Tooltip("How wide the list is"))
    float ListWidth = 170.0f;
};
