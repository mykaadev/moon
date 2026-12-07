#pragma once

#include "CoreMinimal.h"

// A sound that plays, to change or stop it. It stays safe after the sound ends: the calls that
// take it then do nothing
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

    /** Where it sounds, in centimeters on the scene's plane; unset for a sound with no place, such as music or a
     *  click */
    TOptional<FVector2> Position{};
};

// How far sounds carry from the listener: a placed sound is at full volume within Near,
// silent beyond Far, and pans fully to one side PanWidth to the left or right
struct FAudioHearing final
{
    /** The distance within which a sound plays at its full volume, in centimeters */
    float Near = 800.0f;

    /** The distance beyond which it is silent */
    float Far = 4000.0f;

    /** The distance to the side at which it plays from one speaker only */
    float PanWidth = 1600.0f;
};
