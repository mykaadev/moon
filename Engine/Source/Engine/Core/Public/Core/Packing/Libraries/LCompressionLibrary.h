#pragma once

#include "Core/CoreMinimal.h"

// Makes bytes smaller, in the block format of LZ4: slow to make, and very fast to read
class LCompressionLibrary final
{
public: // Functions
    LCompressionLibrary() = delete;

    /** The most bytes that Compress takes at once */
    static constexpr int32 MostBytes = 65536;

    /** Bytes made smaller; bytes without anything that repeats can get a little larger */
    [[nodiscard]] static TArray<uint8> Compress(TArrayView<const uint8> Bytes);

    /** Fills Out with what Compress was given; false when Bytes are not what it made from as many bytes */
    [[nodiscard]] static bool Decompress(TArrayView<const uint8> Bytes, TArrayView<uint8> Out);

private: // Functions
    /** Adds the bytes of Literals as they are, and after them Length bytes that are Offset bytes back; 0 for none */
    static void AddRun(TArray<uint8>& Out, TArrayView<const uint8> Literals, int32 Offset, int32 Length);

    /** Adds what of Count did not fit into four bits */
    static void AddCount(TArray<uint8>& Out, int32 Count);

    /** Adds to Count what AddCount wrote at At; false when the bytes end first */
    [[nodiscard]] static bool ReadCount(TArrayView<const uint8> Bytes, int32& At, int32& Count);
};
