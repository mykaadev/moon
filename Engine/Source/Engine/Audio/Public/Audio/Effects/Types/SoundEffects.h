#pragma once

#include "Audio/Effects/Types/FSoundEffect.h"

// The effects of the engine

// Says it again, softer each time
struct MSTRUCT(DisplayName("Echo"), Tooltip("Says it again after a while, softer each time")) FEchoEffect final : public FSoundEffect
{
    MPROPERTY(EditAnywhere, ClampMin(0.01f), ClampMax(2), Units("s"), Tooltip("How long after the sound the first echo comes"))
    float Delay = 0.35f;

    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1), Tooltip("How loud the first echo is"))
    float Amount = 0.4f;

    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(0.95f), Tooltip("How much of an echo is left in the next one: 0 for a single one"))
    float Repeats = 0.4f;

    MPROPERTY(EditAnywhere, ClampMin(100), ClampMax(20000), Units("Hz"), Tooltip("Higher tones than this are lost at each wall"))
    float Muffle = 4000.0f;

    [[nodiscard]] int32 GetMemorySize(float Rate) const override;
    void Process(const FSoundBlock& Block, TArrayView<float> Memory) const override;
};

// The ringing of a room
struct MSTRUCT(DisplayName("Reverb"), Tooltip("Rings on, as in a hall")) FReverbEffect final : public FSoundEffect
{
    MPROPERTY(EditAnywhere, ClampMin(0.1f), ClampMax(20), Units("s"), Tooltip("How long it rings: 0.5 is a room, 2 a hall, 6 a cathedral"))
    float Decay = 1.5f;

    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1), Tooltip("How loud it is"))
    float Amount = 0.3f;

    MPROPERTY(EditAnywhere, ClampMin(0.05f), ClampMax(1), Tooltip("How much of that time high tones ring: 1 is tiles, 0.3 is carpet"))
    float Brightness = 0.5f;

    [[nodiscard]] int32 GetMemorySize(float Rate) const override;
    void Process(const FSoundBlock& Block, TArrayView<float> Memory) const override;
};

// Takes the high tones away
struct MSTRUCT(DisplayName("Muffle"), Tooltip("Takes the high tones away, as under water or behind a wall")) FMuffleEffect final : public FSoundEffect
{
    MPROPERTY(EditAnywhere, ClampMin(50), ClampMax(20000), Units("Hz"), Tooltip("Higher tones than this are lost"))
    float Above = 700.0f;

    [[nodiscard]] int32 GetMemorySize(float) const override { return 4; }
    void Process(const FSoundBlock& Block, TArrayView<float> Memory) const override;
};

// The sound of a small speaker
struct MSTRUCT(DisplayName("Radio"), Tooltip("Sounds like a radio or a phone")) FRadioEffect final : public FSoundEffect
{
    MPROPERTY(EditAnywhere, ClampMin(20), ClampMax(5000), Units("Hz"), Tooltip("Deeper tones than this are lost"))
    float Below = 500.0f;

    MPROPERTY(EditAnywhere, ClampMin(500), ClampMax(20000), Units("Hz"), Tooltip("Higher tones than this are lost"))
    float Above = 3000.0f;

    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1), Tooltip("How much it crackles when it is loud"))
    float Drive = 0.3f;

    [[nodiscard]] int32 GetMemorySize(float) const override { return 8; }
    void Process(const FSoundBlock& Block, TArrayView<float> Memory) const override;
};
