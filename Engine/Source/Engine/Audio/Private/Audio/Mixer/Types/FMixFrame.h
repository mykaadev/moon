#pragma once

#include "Audio/Effects/Types/FSoundEffect.h"
#include "Core/CoreMinimal.h"

// One way on which a sound comes to the ears
struct FMixPath final
{
    /** How much later than the sound itself, in seconds */
    float Delay = 0.0f;

    /** How loud on each side */
    float Left = 0.0f;
    float Right = 0.0f;

    /** Higher tones than this are lost on the way, in Hz */
    float Cutoff = 20000.0f;
};

// A sound as the mixer should play it from now on
struct FMixVoice final
{
    /** The most walls that one sound bounces off */
    static constexpr int32 MostBounces = 4;

    /** The number of its start or its last jump; 0 for a place without a sound */
    uint32 Serial = 0;

    /** The samples, which Keeper keeps, each channel beside the other */
    const int16* Samples = nullptr;
    int64 Frames = 0;
    int32 Channels = 1;
    float Rate = 48000.0f;
    TSharedPtr<class ASoundAsset> Keeper;

    /** Where it begins, or jumped to, in seconds of the sound. bRises then lets it come softly, as from its middle */
    float Start = 0.0f;
    bool bRises = false;

    /** How fast it plays, 1 as recorded */
    float Pitch = 1.0f;

    bool bLoop = false;

    /** True while it is held where it is, without a sound */
    bool bPaused = false;

    /** True to fall silent at once and be over */
    bool bEnds = false;

    /** False for one without a place, which plays as it was recorded, as loud as Ears says */
    bool bPlaced = false;

    /** The bus that it goes through */
    int32 Bus = 0;

    /** What the left and the right ear hear of it directly */
    FMixPath Ears[2];

    /** What comes back from walls */
    FMixPath Bounces[MostBounces];

    /** How loud the room rings with it */
    float Room = 0.0f;
};

// The effects of a bus and what they remember
struct FMixChain final
{
    /** The effects, in their order */
    TArray<TAnyOf<FSoundEffect>> Effects;

    /** The memory of each */
    TArray<TSharedPtr<TArray<float>>> Memories;
};

// Where sounds of a kind come together
struct FMixBus final
{
    /** The effects; null for none */
    TSharedPtr<FMixChain> Chain;

    /** How loud it is */
    float Volume = 1.0f;
};

// Everything that the mixer should play from now on. The game writes one after each frame, and the mixer takes the newest
struct FMixFrame final
{
    /** The most echoes from far away */
    static constexpr int32 MostEchoes = 4;

    /** The sounds, each at the same place as long as it plays */
    TArray<FMixVoice> Voices;

    /** The buses, whose place the voices tell */
    TArray<FMixBus> Buses;

    /** How the room around the listener rings: how long, how much of that the high tones, and how loud */
    float Decay = 1.0f;
    float Brightness = 0.5f;
    float RoomVolume = 0.0f;

    /** What comes back from far away, as from a mountain */
    FMixPath Echoes[MostEchoes];

    /** How loud everything is */
    float Volume = 1.0f;
};
