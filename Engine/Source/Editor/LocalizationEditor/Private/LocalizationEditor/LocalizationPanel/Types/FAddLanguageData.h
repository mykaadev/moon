#pragma once

#include "Core/CoreMinimal.h"

// What stands in the dialog that adds a language
struct FAddLanguageData final
{
    /** The words to look for in the list */
    FString Search;

    /** The code of the language, picked from the list or typed */
    FString Code;

    /** Its name in its own words */
    FString Name;

    /** True from the press of Add Language until the dialog opens */
    bool bOpen = false;

    /** Why it could not be added; empty for nothing */
    FString Problem;
};
