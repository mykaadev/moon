#pragma once

#include "Core/CoreMinimal.h"

// The engine's font files compiled into the program
class LUIFontFilesLibrary final
{
public: // Functions
    LUIFontFilesLibrary() = delete;

    /** Inter, the font of text */
    [[nodiscard]] static TArrayView<const uint8> GetText();

    /** Inter SemiBold, the font of titles and buttons */
    [[nodiscard]] static TArrayView<const uint8> GetStrong();

    /** JetBrains Mono, the font of code and numbers */
    [[nodiscard]] static TArrayView<const uint8> GetMono();

    /** The three of them */
    [[nodiscard]] static TArray<TArrayView<const uint8>> GetAll();
};
