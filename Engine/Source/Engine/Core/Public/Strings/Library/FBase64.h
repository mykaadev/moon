#pragma once

#include "Containers/TArray.h"
#include "Containers/TArrayView.h"
#include "Strings/FString.h"

// Writes bytes as letters and digits, for formats that hold only text
class FBase64 final
{
public: // Functions
    FBase64() = delete;

    /** Bytes in the standard Base64 alphabet, filled up with '=' */
    [[nodiscard]] static FString Encode(TArrayView<const uint8> Bytes);
};
