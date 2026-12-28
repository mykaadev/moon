#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"

// One strip of the mixer: a group of sounds with its volume
struct FAudioStripView final
{
    /** The group, such as "Music"; "Master" for every sound */
    FStringView Name;

    /** The setting that holds its volume, such as "audio.MusicVolume" */
    FStringView Setting;

    /** Its volume, from 0 to 1 */
    float Volume = 1.0f;

    /** True while it is silent */
    bool bMuted = false;

    /** How loud it is now, left and right, from 0 to 1 */
    FVector2 Level;

    /** The loudest it was lately, left and right */
    FVector2 Peak;
};

// One sound that plays, as the mixer lists it
struct FAudioSoundView final
{
    /** The sound's name */
    FString Name;

    /** The group it plays in */
    FString Bus;

    /** How loud it plays with every volume in it, such as "0.45" */
    FString Volume;

    /** How far it is from the listener, or a dash without a place */
    FString Distance;

    /** Its side, from -1 on the left to 1 on the right; unset without a place */
    TOptional<float> Pan;

    /** True while it repeats */
    bool bLoop = false;

    /** True while nothing of it is heard */
    bool bSilent = false;
};

// What the mixer shows
struct FAudioMixerView final
{
    /** The strips, Master first */
    TArray<FAudioStripView> Strips;

    /** The sounds that play and match the search */
    TArray<FAudioSoundView> Sounds;

    /** How many sounds play, such as "3 playing, at most 9", or empty while none has played */
    FString Summary;

    /** True when a volume is changed or a group is muted, so there is something to reset */
    bool bCanReset = false;
};
