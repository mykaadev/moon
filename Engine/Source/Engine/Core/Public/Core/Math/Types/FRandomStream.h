#pragma once

#include "Core/Types/CoreTypes.h"

// A seeded pseudo-random source giving the same sequence on every run and platform
class FRandomStream final
{
public: // Functions
    /** Constructor */
    explicit FRandomStream(uint64 InSeed);

    /** The next 64 random bits */
    [[nodiscard]] uint64 NextUInt64();

    /** A number from 0 up to, but not including, 1 */
    [[nodiscard]] float Fraction();

    /** A number from Min up to, but not including, Max */
    [[nodiscard]] float FloatInRange(float Min, float Max);

    /** A whole number from Min to Max, both included. Checks that Min is not above Max */
    [[nodiscard]] int32 IntInRange(int32 Min, int32 Max);

    /** True with the given probability, from 0 to 1 */
    [[nodiscard]] bool Chance(float Probability);

    /** The seed that the stream started with */
    [[nodiscard]] uint64 GetSeed() const { return Seed; }

    /** Starts the sequence again from the seed */
    void Reset();

private: // Variables
    /** The seed that the stream started with */
    uint64 Seed = 0;

    /** The generator state, advanced by each number */
    uint64 State = 0;
};
