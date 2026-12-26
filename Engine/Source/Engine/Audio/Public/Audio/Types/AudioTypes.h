#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// A handle to a playing sound; it stays safe after the sound ends, and calls do nothing
struct FSoundHandle final
{
    /** The playing sound's number; 0 for none */
    uint32 Id = 0;

    /** False for a handle that names no sound */
    [[nodiscard]] bool IsValid() const { return Id != 0; }
};

// How a sound plays
struct FSoundParams final
{
    /** How loud, from 0 (silent) to 1 (as recorded) */
    float Volume = 1.0f;

    /** True to play the sound again and again until it is stopped */
    bool bLoop = false;

    /** The bus it plays on, whose volume it follows, such as "Effects", "Music" or "UI" */
    FString Bus = "Effects";

    /** Where it sounds, in centimeters on the scene's plane; unset for music or a click */
    TOptional<FVector2> Position;
};

// How far sounds carry: full volume within Near, silent beyond Far, panning over PanWidth
struct FAudioHearing final
{
    /** The distance within which a sound plays at its full volume, in centimeters */
    float Near = 800.0f;

    /** The distance beyond which it is silent */
    float Far = 4000.0f;

    /** The distance to the side at which it plays from one speaker only */
    float PanWidth = 1600.0f;
};

// A sound that plays now, as a tool lists it
struct FPlayingSound final
{
    /** The playing sound */
    FSoundHandle Handle;

    /** The sound's asset; invalid for a sound that code made */
    FAssetId Asset;

    /** The bus it plays on */
    FString Bus;

    /** How loud it plays with every volume, mute and distance in it */
    float Volume = 1.0f;

    /** How loud its samples are now, left and right, after its volume */
    FVector2 Level;

    /** How far it is from the listener, in centimeters; unset without a place */
    TOptional<float> Distance;

    /** Its side, from -1 on the left to 1 on the right; unset without a place */
    TOptional<float> Pan;

    /** True while it loops */
    bool bLoop = false;
};
