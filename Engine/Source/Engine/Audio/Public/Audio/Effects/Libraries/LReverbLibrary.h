#pragma once

#include "Core/CoreMinimal.h"

// Lets sounds ring as between walls: eight delays of different lengths feed each other, so an echo becomes many
class LReverbLibrary final
{
public: // Functions
    LReverbLibrary() = delete;

    /** How many numbers it remembers at Rate samples a second */
    [[nodiscard]] static int32 GetMemorySize(float Rate);

    /** Adds to Block how In rings, whose samples are as many. A sound is gone after Decay seconds, and its high tones after Brightness
     * of that */
    static void Add(const float* In, float Decay, float Brightness, float Amount, const struct FSoundBlock& Block, TArrayView<float> Memory);
};
