#include "Noise/Library/FSeed.h"

uint64 FSeed::Mix(uint64 Value)
{
    // The finalizer of SplitMix64: each bit of the input reaches every bit of the output
    Value = (Value ^ (Value >> 30)) * 0xBF58476D1CE4E5B9ull;
    Value = (Value ^ (Value >> 27)) * 0x94D049BB133111EBull;
    return Value ^ (Value >> 31);
}

uint64 FSeed::Combine(uint64 Seed, uint64 Salt)
{
    return Mix(Seed + 0x9E3779B97F4A7C15ull * (Salt + 1));
}

uint64 FSeed::Combine(uint64 Seed, FStringView Name)
{
    // FNV-1a over the bytes of the name, so the same name gives the same seed on every computer
    uint64 Hash = 0xCBF29CE484222325ull;
    for (const char Character : Name)
    {
        Hash = (Hash ^ static_cast<uint8>(Character)) * 0x100000001B3ull;
    }
    return Combine(Seed, Hash);
}

uint64 FSeed::Hash(uint64 Seed, int32 X, int32 Y)
{
    const uint64 Place = static_cast<uint64>(static_cast<uint32>(X)) * 0x9E3779B97F4A7C15ull
                         ^ static_cast<uint64>(static_cast<uint32>(Y)) * 0xC2B2AE3D27D4EB4Full;
    return Mix(Seed ^ Mix(Place));
}

uint64 FSeed::Hash(uint64 Seed, int32 X, int32 Y, int32 Z)
{
    const uint64 Place = static_cast<uint64>(static_cast<uint32>(X)) * 0x9E3779B97F4A7C15ull
                         ^ static_cast<uint64>(static_cast<uint32>(Y)) * 0xC2B2AE3D27D4EB4Full
                         ^ static_cast<uint64>(static_cast<uint32>(Z)) * 0x165667B19E3779F9ull;
    return Mix(Seed ^ Mix(Place));
}

float FSeed::ToFraction(uint64 Hash)
{
    // The top 24 bits fill the mantissa of a float exactly
    return static_cast<float>(Hash >> 40) * (1.0f / 16777216.0f);
}

float FSeed::ToRange(uint64 Hash, float Min, float Max)
{
    return Min + (Max - Min) * ToFraction(Hash);
}

int32 FSeed::PickWeighted(uint64 Hash, TArrayView<const float> Weights)
{
    float Total = 0.0f;
    for (const float Weight : Weights)
    {
        Total += FMath::Max(Weight, 0.0f);
    }
    if (Total <= 0.0f)
    {
        return IndexNone;
    }
    float Left = ToFraction(Hash) * Total;
    int32 Last = IndexNone;
    for (int32 Index = 0; Index < Weights.Num(); ++Index)
    {
        if (Weights[Index] <= 0.0f)
        {
            continue;
        }
        Last = Index;
        Left -= Weights[Index];
        if (Left < 0.0f)
        {
            return Index;
        }
    }
    return Last;
}
