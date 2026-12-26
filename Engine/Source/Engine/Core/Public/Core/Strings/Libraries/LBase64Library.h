#pragma once

#include "Core/Containers/Types/TArray.h"
#include "Core/Containers/Types/TArrayView.h"
#include "Core/Strings/Types/FString.h"

// Writes bytes as letters and digits, for formats that hold only text
class LBase64Library final
{
public: // Functions
    LBase64Library() = delete;

    /** Bytes in the standard Base64 alphabet, filled up with '=' */
    [[nodiscard]] static FString Encode(TArrayView<const uint8> Bytes);
};
