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
};
