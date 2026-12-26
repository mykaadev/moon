#pragma once

#include "Core/CoreMinimal.h"

// A language that people often translate games into
struct FCommonLanguage final
{
    /** Its code, such as "pt-BR" */
    FStringView Code;

    /** Its name in its own words, such as "Português (Brasil)" */
    FStringView Name;

    /** Its English name, which its file gets, such as "Portuguese (Brazil)" */
    FStringView EnglishName;
};
