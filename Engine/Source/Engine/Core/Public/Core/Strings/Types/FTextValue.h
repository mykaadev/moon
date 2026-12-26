#pragma once

#include "Core/Strings/Types/FString.h"

// The value of a placeholder while a text is put together
struct FTextValue final
{
    /** What {Name} shows */
    FString Words;

    /** What {Name|female:...|other:...} chooses by; empty when that is Words */
    FString Form;
};
