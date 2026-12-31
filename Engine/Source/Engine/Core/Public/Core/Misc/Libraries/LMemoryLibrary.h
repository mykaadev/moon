#pragma once

#include "Core/Types/CoreTypes.h"

#include <cstring>

// Copies and compares raw bytes, for packed data such as files and GPU buffers
class LMemoryLibrary final
{
public: // Functions
    LMemoryLibrary() = delete;

    /** Copies Count bytes from Source to Destination; the two ranges must not overlap */
    static void Copy(void* Destination, const void* Source, size_t Count) { std::memcpy(Destination, Source, Count); }

    /** Sets Count bytes at Destination to 0 */
    static void Zero(void* Destination, size_t Count) { std::memset(Destination, 0, Count); }

    /** Compares Count bytes of A and B: 0 when equal, below 0 when A sorts first, above 0 when B does */
    [[nodiscard]] static int32 Compare(const void* A, const void* B, size_t Count) { return std::memcmp(A, B, Count); }
};
