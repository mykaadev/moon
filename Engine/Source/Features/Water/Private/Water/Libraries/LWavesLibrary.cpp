#include "Water/Libraries/LWavesLibrary.h"

/** After so many seconds the time starts again, and every wave turned a whole number of times */
static constexpr double TimeAround = 4096.0;

/** How many sizes of waves the shaders have, how many of the longest count here, and how much shorter and lower each is than the one before */
static constexpr int32 AllWaves = 14;
static constexpr int32 LongWaves = 7;
static constexpr float WaveShorter = 0.79f;
static constexpr float WaveLower = 0.80f;

/** How far apart the ways of two waves are, in radians */
static constexpr float WaveTurn = 2.399963f;

/** The pull of the Earth, in centimeters per second squared, which says how fast waves go */
static constexpr float Gravity = 981.0f;

float LWavesLibrary::GetTime(double Seconds)
{
    return static_cast<float>(Seconds - LMathLibrary::Floor(Seconds / TimeAround) * TimeAround);
}

float LWavesLibrary::GetHeight(const FWaterLook& Look, FVector2 Along, float Time)
{
    if (Look.WaveHeight <= 0.0f || Look.WaveLength <= 0.0f)
    {
        return 0.0f;
    }
    static constexpr float Circle = 2.0f * LMathLibrary::Pi;
    float Length = Look.WaveLength;
    float High = 1.0f;
    float Height = 0.0f;
    float Highest = 0.0f;
    for (int32 Index = 0; Index < AllWaves; ++Index)
    {
        Highest += High;
        if (Index < LongWaves)
        {
            const float Turn = static_cast<float>(Index) * WaveTurn + 0.4f;
            const FVector2 Way = FVector2(LMathLibrary::Cos(Turn), LMathLibrary::Sin(Turn));
            const float Often = Circle / Length;
            const float Speed = LMathLibrary::Sqrt(Gravity * Often) + Often * Way.Y * Look.Flow;
            const float Turns = LMathLibrary::Round(Speed * static_cast<float>(TimeAround) / Circle) * (Circle / static_cast<float>(TimeAround));
            const float Phase = FVector2::DotProduct(Way, Along) * Often - Turns * Time + static_cast<float>(Index) * 1.7f;
            Height += (LMathLibrary::Exp(LMathLibrary::Sin(Phase) - 1.0f) * 2.0f - 1.0f) * High;
        }
        Length *= WaveShorter;
        High *= WaveLower;
    }
    return Height / Highest * Look.WaveHeight;
}
