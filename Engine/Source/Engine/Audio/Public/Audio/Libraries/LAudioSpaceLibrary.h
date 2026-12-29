#pragma once

#include "Audio/Types/AudioTypes.h"
#include "Core/CoreMinimal.h"

// What an ear hears of a sound, for the side that it comes from
struct FEarHearing final
{
    /** How loud */
    float Volume = 1.0f;

    /** How much later than the other ear, in seconds */
    float Delay = 0.0f;

    /** Higher tones than this are lost at the head, in Hz */
    float Cutoff = 20000.0f;
};

// Where a placed sound is heard: how loud for its distance, and on which side. The same for 2D and 3D scenes
class LAudioSpaceLibrary final
{
public: // Functions
    LAudioSpaceLibrary() = delete;

    /** How far From is from Listener, in centimeters: on the plane of a 2D scene, in the world of a 3D scene */
    [[nodiscard]] static float GetDistance(const FSoundListener& Listener, const FVector& From);

    /** The way to From as the ears of Listener know it, of length 1: X ahead, Y right and Z up */
    [[nodiscard]] static FVector GetWay(const FSoundListener& Listener, const FVector& From);

    /** The volume of a sound Distance away, from 1 within the near distance of Reach to 0 beyond the far one */
    [[nodiscard]] static float GetAttenuation(float Distance, const FSoundReach& Reach);

    /** What the left and the right ear hear of a sound that comes on Way, with headphones or from two speakers */
    static void GetEars(const FVector& Way, bool bHeadphones, FEarHearing& OutLeft, FEarHearing& OutRight);

public: // Variables
    /** How fast sound goes through the air, in centimeters per second */
    static constexpr float SoundSpeed = 34300.0f;

    /** How far in front of the picture of a 2D scene the ears are, in centimeters: a sound that far to the side is halfway to it */
    static constexpr float EarsBefore = 800.0f;
};
