#pragma once

#include "Containers/TArrayView.h"
#include "CoreTypes.h"

// Hashes runs of values, continuing a seed, for data whose content names it. Bytes is the
// well-known 64-bit XXH64, fast on large buffers such as whole files; numbers are read
// little-endian, so it gives the same hash on every machine the engine runs on
//
//     const uint64 Shape = FHash::Bytes(FHash::Floats(0, {Size.X, Size.Y}), Pixels);
class FHash final
{
public: // Functions
    FHash() = delete;

    /** A hash of Values by their bits, continuing Seed */
    [[nodiscard]] static uint64 Floats(uint64 Seed, TArrayView<const float> Values);

    /** A hash of Bytes and their count, continuing Seed: equal bytes and seeds give equal hashes, and any changed byte gives another, with a 1 in 2^64 chance of a match */
    [[nodiscard]] static uint64 Bytes(uint64 Seed, TArrayView<const uint8> Bytes);

private: // Functions
    /** The eight bytes at At, as a number */
    [[nodiscard]] static uint64 Read64(const uint8* At);

    /** The four bytes at At, as a number */
    [[nodiscard]] static uint64 Read32(const uint8* At);

    /** Lane after it takes in Input */
    [[nodiscard]] static uint64 Round(uint64 Lane, uint64 Input);

    /** Hash after it takes in Lane, one of the four lanes */
    [[nodiscard]] static uint64 Merge(uint64 Hash, uint64 Lane);
};
