#pragma once

#include "Core/CoreMinimal.h"

// The secret that packed files are encrypted with
struct FPackKey final
{
public: // Functions
    /** A new one that nobody can guess */
    [[nodiscard]] static TResult<FPackKey> MakeNew();

    /** The key that ToText wrote, or nothing for other text */
    [[nodiscard]] static TOptional<FPackKey> FromText(FStringView Text);

    /** The key as 64 letters and digits */
    [[nodiscard]] FString ToText() const;

    /** A number that tells keys apart and does not give the key away */
    [[nodiscard]] uint64 GetId() const;

public: // Variables
    /** How many bytes a key has */
    static constexpr int32 ByteCount = 32;

    /** The bytes */
    TStaticArray<uint8, ByteCount> Bytes;
};
