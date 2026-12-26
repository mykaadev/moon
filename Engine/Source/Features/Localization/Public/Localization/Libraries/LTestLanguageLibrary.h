#pragma once

#include "Core/CoreMinimal.h"

// Makes a language from the source texts that shows which words are not translated or have too little room
class LTestLanguageLibrary final
{
public: // Functions
    LTestLanguageLibrary() = delete;

    /** Source with accents on its letters, about a third longer and in brackets; what is in braces stays as it is, and so does an empty text */
    [[nodiscard]] static FString Translate(FStringView Source);

public: // Variables
    /** Its code in text.Language */
    static constexpr FStringView Code = "test";
};
