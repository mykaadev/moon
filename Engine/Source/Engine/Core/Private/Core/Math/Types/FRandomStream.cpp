#include "Core/Math/Types/FRandomStream.h"

#include <cmath>

#include "Core/Misc/Libraries/LCheckLibrary.h"

FRandomStream::FRandomStream(uint64 InSeed)
    : Seed(InSeed), State(InSeed)
{
}

uint64 FRandomStream::NextUInt64()
{
    // SplitMix64: fast, fine for games, and integer-only so sequences match everywhere
    State += 0x9E3779B97F4A7C15ull;
    uint64 Mixed = State;
    Mixed = (Mixed ^ (Mixed >> 30)) * 0xBF58476D1CE4E5B9ull;
    Mixed = (Mixed ^ (Mixed >> 27)) * 0x94D049BB133111EBull;
    return Mixed ^ (Mixed >> 31);
}

float FRandomStream::Fraction()
{
    // The top 24 bits fill the mantissa of a float exactly
    return static_cast<float>(NextUInt64() >> 40) * (1.0f / 16777216.0f);
}

float FRandomStream::FloatInRange(float Min, float Max)
{
    // Rounding can land on Max itself; the value nearest below it keeps the range open at Max
    const float Value = Min + (Max - Min) * Fraction();
    return Value < Max || Max <= Min ? Value : std::nextafter(Max, Min);
}

int32 FRandomStream::IntInRange(int32 Min, int32 Max)
{
    ENGINE_CHECKF(Min <= Max, "IntInRange needs Min ({}) to be at most Max ({}).", Min, Max);
    const uint64 Range = static_cast<uint64>(static_cast<int64>(Max) - static_cast<int64>(Min)) + 1;

    // Multiply-shift maps 32 random bits onto the range without a slow division
    const uint64 Bits = NextUInt64() >> 32;
    return static_cast<int32>(static_cast<int64>(Min) + static_cast<int64>((Bits * Range) >> 32));
}

bool FRandomStream::Chance(float Probability)
{
    return Fraction() < Probability;
}

void FRandomStream::Reset()
{
    State = Seed;
}
