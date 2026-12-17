#pragma once

#include "CoreMinimal.h"

// The files of the engine's fonts, compiled into the program, so every application has them. The UI draws with
// them, and so does what shows before the UI is there, such as a splash
//
//     Desc.Fonts = FUIFontFiles::GetAll();
class FUIFontFiles final
{
public: // Functions
    FUIFontFiles() = delete;

    /** Inter, the font of text */
    [[nodiscard]] static TArrayView<const uint8> GetText();

    /** Inter SemiBold, the font of titles and buttons */
    [[nodiscard]] static TArrayView<const uint8> GetStrong();

    /** JetBrains Mono, the font of code and numbers */
    [[nodiscard]] static TArrayView<const uint8> GetMono();

    /** The three of them */
    [[nodiscard]] static TArray<TArrayView<const uint8>> GetAll();
};
