#pragma once

#include "Containers/TArrayView.h"
#include "CoreTypes.h"

// Hashes runs of values, continuing a seed, for data whose content names it
//
//     const uint64 Shape = FHash::Bytes(FHash::Floats(0, {Size.X, Size.Y}), Pixels);
class FHash final
{
public: // Functions
    FHash() = delete;

    /** A hash of Values by their bits, continuing Seed */
    [[nodiscard]] static uint64 Floats(uint64 Seed, TArrayView<const float> Values);

    /** A hash of Bytes and their count, continuing Seed */
    [[nodiscard]] static uint64 Bytes(uint64 Seed, TArrayView<const uint8> Bytes);
};
