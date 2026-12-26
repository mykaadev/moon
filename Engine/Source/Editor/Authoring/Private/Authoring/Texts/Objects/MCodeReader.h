#pragma once

#include "Authoring/Texts/Types/FCodeToken.h"
#include "Core/CoreMinimal.h"

// Reads C++ code piece by piece, without its comments. A copy goes on from the same place
class MCodeReader final
{
public: // Functions
    /** A reader at the start of InCode, which must outlive it */
    explicit MCodeReader(FStringView InCode);

    /** The next piece */
    [[nodiscard]] FCodeToken Next();

private: // Functions
    /** True after the last character */
    [[nodiscard]] bool IsAtEnd() const { return Position >= Code.Len(); }

    /** The character here, or the one Offset further; 0 after the end */
    [[nodiscard]] char Peek(int32 Offset = 0) const { return Position + Offset < Code.Len() ? Code[Position + Offset] : '\0'; }

    /** Goes to the next character and returns this one */
    char Take();

    /** Goes over the ends of lines after a backslash, which join two lines into one */
    void SkipJoinedLines();

    /** Goes over spaces and comments */
    void SkipBlank();

    /** Reads what is between here, a quote, and the same quote again into Token */
    void ReadQuoted(FCodeToken& Token);

    /** Reads a raw string, whose quote is here, into Token */
    void ReadRaw(FCodeToken& Token);

    /** Reads what stands after a backslash and adds the character that it means to Token */
    void ReadEscape(FCodeToken& Token);

    /** Reads at most MaxDigits digits of the number system Base, or all that stand in braces; not set when there is none */
    [[nodiscard]] TOptional<uint32> ReadNumber(uint32 Base, int32 MaxDigits);

    /** Adds the character with the Unicode number Number to Text; false when there is none */
    [[nodiscard]] static bool AddCharacter(FString& Text, uint32 Number);

private: // Variables
    /** The code */
    FStringView Code;

    /** The index of the character here */
    int32 Position = 0;

    /** The line here, counted from 1 */
    int32 Line = 1;
};
