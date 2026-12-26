#pragma once

#include "Core/CoreMinimal.h"

// Random numbers that depend only on what you ask about: a seed and a place, a name or a number. Unlike a random
// stream they have no order, so any part of a world can be made first, and is the same each time. Noise draws many of
// them for each point, so they are inline
class LSeedLibrary final
{
public: // Functions
    LSeedLibrary() = delete;

    /** Value with its bits stirred so that near values give unrelated results */
    [[nodiscard]] static uint64 Mix(uint64 Value)
    {
        // The finalizer of SplitMix64: each bit of the input reaches every bit of the output
        Value = (Value ^ (Value >> 30)) * 0xBF58476D1CE4E5B9ull;
        Value = (Value ^ (Value >> 27)) * 0x94D049BB133111EBull;
        return Value ^ (Value >> 31);
    }

    /** A seed for one use of Seed, such as a field or a kind of structure, set apart by Salt */
    [[nodiscard]] static uint64 Combine(uint64 Seed, uint64 Salt) { return Mix(Seed + 0x9E3779B97F4A7C15ull * (Salt + 1)); }

    /** A seed for one use of Seed, set apart by a name, such as "Rivers" */
    [[nodiscard]] static uint64 Combine(uint64 Seed, FStringView Name);

    /** A random number for the whole-numbered place (X, Y) */
    [[nodiscard]] static uint64 Hash(uint64 Seed, int32 X, int32 Y)
    {
        const uint64 Place = static_cast<uint64>(static_cast<uint32>(X)) * 0x9E3779B97F4A7C15ull
                             ^ static_cast<uint64>(static_cast<uint32>(Y)) * 0xC2B2AE3D27D4EB4Full;
        return Mix(Seed ^ Mix(Place));
    }

    /** A random number for the whole-numbered place (X, Y, Z) */
    [[nodiscard]] static uint64 Hash(uint64 Seed, int32 X, int32 Y, int32 Z)
    {
        const uint64 Place = static_cast<uint64>(static_cast<uint32>(X)) * 0x9E3779B97F4A7C15ull
                             ^ static_cast<uint64>(static_cast<uint32>(Y)) * 0xC2B2AE3D27D4EB4Full
                             ^ static_cast<uint64>(static_cast<uint32>(Z)) * 0x165667B19E3779F9ull;
        return Mix(Seed ^ Mix(Place));
    }

    /** Hash as a number from 0 up to, but not including, 1 */
    [[nodiscard]] static float ToFraction(uint64 Hash)
    {
        // The top 24 bits fill the mantissa of a float exactly
        return static_cast<float>(Hash >> 40) * (1.0f / 16777216.0f);
    }

    /** Hash as a number from Min up to, but not including, Max */
    [[nodiscard]] static float ToRange(uint64 Hash, float Min, float Max) { return Min + (Max - Min) * ToFraction(Hash); }

    /** An index into Weights, each picked as often as its weight against the sum; IndexNone when all are 0 */
    [[nodiscard]] static int32 PickWeighted(uint64 Hash, TArrayView<const float> Weights);
};
