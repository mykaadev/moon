#pragma once

#include "Core/Containers/Types/TArrayView.h"
#include "Core/Types/CoreTypes.h"

// Hashes runs of values with a seed; Bytes is XXH64, and numbers read little-endian
class LHashLibrary final
{
public: // Functions
    LHashLibrary() = delete;

    /** A hash of Values by their bits, continuing Seed */
    [[nodiscard]] static uint64 Floats(uint64 Seed, TArrayView<const float> Values);

    /** A hash of Bytes and their count, continuing Seed; equal inputs give equal hashes */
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
