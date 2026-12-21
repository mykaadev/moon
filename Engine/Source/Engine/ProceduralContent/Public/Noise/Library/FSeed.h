#pragma once

#include "CoreMinimal.h"

// Random numbers that depend only on what you ask about: a seed and a place, a name or a number. Unlike a random
// stream they have no order, so any part of a world can be made first, and is the same each time
class FSeed final
{
public: // Functions
    FSeed() = delete;

    /** Value with its bits stirred so that near values give unrelated results */
    [[nodiscard]] static uint64 Mix(uint64 Value);

    /** A seed for one use of Seed, such as a field or a kind of structure, set apart by Salt */
    [[nodiscard]] static uint64 Combine(uint64 Seed, uint64 Salt);

    /** A seed for one use of Seed, set apart by a name, such as "Rivers" */
    [[nodiscard]] static uint64 Combine(uint64 Seed, FStringView Name);

    /** A random number for the whole-numbered place (X, Y) */
    [[nodiscard]] static uint64 Hash(uint64 Seed, int32 X, int32 Y);

    /** A random number for the whole-numbered place (X, Y, Z) */
    [[nodiscard]] static uint64 Hash(uint64 Seed, int32 X, int32 Y, int32 Z);

    /** Hash as a number from 0 up to, but not including, 1 */
    [[nodiscard]] static float ToFraction(uint64 Hash);

    /** Hash as a number from Min up to, but not including, Max */
    [[nodiscard]] static float ToRange(uint64 Hash, float Min, float Max);

    /** An index into Weights, each picked as often as its weight against the sum; IndexNone when all are 0 */
    [[nodiscard]] static int32 PickWeighted(uint64 Hash, TArrayView<const float> Weights);
};
