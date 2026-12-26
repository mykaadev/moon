#pragma once

#include "Authoring/Texts/Types/FCodeToken.h"
#include "Authoring/Texts/Types/FFoundTexts.h"
#include "Core/CoreMinimal.h"

// Finds the texts for players in C++ code: MTEXT with its two string literals. Runs on any thread
class LCodeTextsLibrary final
{
public: // Functions
    LCodeTextsLibrary() = delete;

    /** The texts of Code, the text of a .h or .cpp file, and each MTEXT that cannot be read */
    [[nodiscard]] static FFoundTexts Find(FStringView Code);

private: // Functions
    /** Reads the string literals that stand next to each other from Token on into OutText, up to a piece that is none, which Token becomes; false when they are not plain */
    [[nodiscard]] static bool ReadLiterals(class MCodeReader& Reader, FCodeToken& Token, FString& OutText);
};
