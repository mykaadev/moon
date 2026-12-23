#pragma once

#include "CoreMinimal.h"
#include "Localization/Data/FLanguageText.h"

// The contents of a language file
struct FLanguage final
{
    /** The code of the language, such as "fr" or "pt-BR" */
    MPROPERTY()
    FString Code;

    /** The name of the language in its own words, such as "Français" */
    MPROPERTY()
    FString Name;

    /** Its texts, each id once */
    TArray<FLanguageText> Texts;
};
