#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "World/Types/FScenePlane.h"

// A handle to a playing sound; it stays safe after the sound ends, and calls do nothing
struct FSoundHandle final
{
    /** The playing sound's number; 0 for none */
    uint32 Id = 0;

    /** False for a handle that names no sound */
    [[nodiscard]] bool IsValid() const { return Id != 0; }
};

// How far a sound with a place carries
struct FSoundReach final
{
    /** The distance within which it plays at its full volume, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0), Units("cm"), Tooltip("Up to this far away it is as loud as it can be"))
    float Near = 400.0f;

    /** The distance beyond which it is silent, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(1), Units("cm"), Tooltip("Farther away than this nobody hears it"))
    float Far = 4000.0f;

    [[nodiscard]] bool operator==(const FSoundReach& Other) const = default;
};

// How a sound plays
struct FSoundParams final
{
    /** How loud, from 0 (silent) to 1 (as recorded) */
    float Volume = 1.0f;

    /** How fast, and so how high: 1 as recorded, 2 twice as fast and an octave higher */
    float Pitch = 1.0f;

    /** True to play the sound again and again until it is stopped */
    bool bLoop = false;

    /** The bus it plays on, whose volume and effects it follows, such as "Effects", "Music" or "UI" */
    FString Bus = "Effects";

    /** Where it sounds, in centimeters in the world; unset for music or a click */
    TOptional<FVector> Place;

    /** How far it carries from there */
    FSoundReach Reach;
};

// Whose ears hear the world
struct FSoundListener final
{
    /** Where they are, and the way they face. In a 2D scene they are in front of this place of the picture and face it */
    FVector Place;
    FQuat Rotation;

    /** The plane of the scene */
    FScenePlane Plane;

    /** How much a sound that comes closer is higher and one that goes away is lower: 0 not at all, 1 as in the air */
    float Doppler = 1.0f;
};

// What comes back from a wall
struct FSoundBounce final
{
    /** Where it seems to come from: the sound behind the wall, as in a mirror */
    FVector From;

    /** How much of it the wall gives back, from 0 to 1 */
    float Strength = 0.0f;
};

// The way of a sound to the ears, for what is between and around them
struct FSoundPath final
{
    /** How much of it gets through, from 0 to 1 */
    float Open = 1.0f;

    /** Higher tones than this are lost on the way, in Hz */
    float Cutoff = 20000.0f;

    /** Where it comes from instead of its own place, such as an open door, and how long the way is. Unset for the straight way */
    TOptional<FVector> From;
    float Length = 0.0f;

    /** What walls give back, the loudest first; the first few are heard */
    TArray<FSoundBounce> Bounces;
};

// An echo from far away, as from a mountain
struct FSoundEcho final
{
    /** The wall that it comes from */
    FVector From;

    /** How loud, from 0 to 1 */
    float Strength = 0.0f;
};

// How the place around the listener rings
struct FSoundRoom final
{
    /** How long a sound rings, in seconds */
    float Decay = 1.0f;

    /** How much of that time high tones ring */
    float Brightness = 0.5f;

    /** How loud it rings, from 0 for the open air to 1 */
    float Amount = 0.0f;

    /** What comes back from far away; the first few are heard */
    TArray<FSoundEcho> Echoes;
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

    /** How loud it plays with every volume, mute, wall and distance in it */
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
