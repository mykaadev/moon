#pragma once

#include "Audio/Types/AudioTypes.h"
#include "Core/CoreMinimal.h"

// Where a placed sound is heard: how loud for its distance, and how far to one side
class LAudioSpaceLibrary final
{
public: // Functions
    LAudioSpaceLibrary() = delete;

    /** The volume of a sound at Position for a listener, from 1 within Near to 0 beyond Far */
    [[nodiscard]] static float GetAttenuation(FVector2 Listener, FVector2 Position, const FAudioHearing& Hearing);

    /** The side of a sound at Position: -1 on the left, 0 ahead, 1 on the right */
    [[nodiscard]] static float GetPan(FVector2 Listener, FVector2 Position, const FAudioHearing& Hearing);

    /** The left and the right speaker's gains for Pan, keeping the loudness the same as it moves */
    static void GetSpeakerGains(float Pan, float& OutLeft, float& OutRight);
};
