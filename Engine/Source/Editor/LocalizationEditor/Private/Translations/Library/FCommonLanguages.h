#pragma once

#include "CoreMinimal.h"
#include "Translations/Data/FCommonLanguage.h"

// The languages that people pick from a list; any other one is added by its code
class FCommonLanguages final
{
public: // Functions
    FCommonLanguages() = delete;

    /** The languages, by their English names */
    [[nodiscard]] static TArrayView<const FCommonLanguage> GetAll();

    /** The language with Code, or null */
    [[nodiscard]] static const FCommonLanguage* Find(FStringView Code);

    /** The name of the language Code in its own words; Code itself for one that is not in the list */
    [[nodiscard]] static FString GetName(FStringView Code);
};
