#pragma once

#include "Core/CoreMinimal.h"

// What a piece of C++ is, as far as finding texts needs it
enum class ECodeToken : uint8
{
    End,   // The end of the file
    Name,  // A name or a keyword
    Text,  // A string literal
    Other, // A number, a character literal or a sign
};

// A piece of C++ code
struct FCodeToken final
{
    /** What it is */
    ECodeToken Type = ECodeToken::End;

    /** The name, the sign, or what the string literal holds, without its quotes and escapes */
    FString Text;

    /** The line where it starts, counted from 1 */
    int32 Line = 1;

    /** False for a string literal that MTEXT does not take, such as one of wide characters or without an end */
    bool bPlain = true;
};
