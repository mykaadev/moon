#pragma once

#include "CoreMinimal.h"

// What the system knows about the language of the current user
class FPlatformLocale final
{
public: // Functions
    FPlatformLocale() = delete;

    /** The languages that the user chose in the system, the best one first, such as "pt-BR" and "en"; empty when it does not tell */
    [[nodiscard]] static TArray<FString> GetPreferredLanguages();
};
