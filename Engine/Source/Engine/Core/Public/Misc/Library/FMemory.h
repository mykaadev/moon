#pragma once

#include "CoreTypes.h"

#include <cstring>

// Copies and compares raw bytes, for reading and writing packed data such as files and GPU buffers
//
//     float Value = 0.0f;
//     FMemory::Copy(&Value, Bytes.GetData() + Offset, sizeof(Value));
class FMemory final
{
public: // Functions
    FMemory() = delete;

    /** Copies Count bytes from Source to Destination; the two ranges must not overlap */
    static void Copy(void* Destination, const void* Source, size_t Count) { std::memcpy(Destination, Source, Count); }

    /** Compares Count bytes of A and B: 0 when equal, below 0 when A sorts first, above 0 when B does */
    [[nodiscard]] static int32 Compare(const void* A, const void* B, size_t Count) { return std::memcmp(A, B, Count); }
};
