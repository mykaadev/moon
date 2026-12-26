#pragma once

#include "Core/Strings/Types/FStringView.h"

// A part of a text with placeholders: plain words, or one pair of braces
struct FTextPiece final
{
    /** The part as it was written, with its braces */
    FStringView Text;

    /** True for a pair of braces */
    bool bPlaceholder = false;

    /** The name in the braces, such as "Count" */
    FStringView Name;

    /** What the braces choose from, with the bar before each option, such as "|one:coin|other:coins"; empty for a value alone */
    FStringView Options;
};
