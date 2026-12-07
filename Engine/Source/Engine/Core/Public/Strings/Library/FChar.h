#pragma once

#include "CoreTypes.h"

// Classification and case conversion of ASCII characters. Bytes outside the ASCII range
// (parts of multi-byte UTF-8 characters) never match and are not changed
class FChar final
{
public: // Functions
    FChar() = delete;

    /** True for '0' to '9' */
    [[nodiscard]] static constexpr bool IsDigit(char Character) { return Character >= '0' && Character <= '9'; }

    /** True for 'a' to 'z' */
    [[nodiscard]] static constexpr bool IsLower(char Character) { return Character >= 'a' && Character <= 'z'; }

    /** True for 'A' to 'Z' */
    [[nodiscard]] static constexpr bool IsUpper(char Character) { return Character >= 'A' && Character <= 'Z'; }

    /** True for an ASCII letter */
    [[nodiscard]] static constexpr bool IsAlpha(char Character) { return IsLower(Character) || IsUpper(Character); }

    /** True for an ASCII letter or digit */
    [[nodiscard]] static constexpr bool IsAlphaNumeric(char Character) { return IsAlpha(Character) || IsDigit(Character); }

    /** The value of a hex digit, 0 to 15, for '0' to '9', 'a' to 'f' and 'A' to 'F'; -1 for anything else */
    [[nodiscard]] static constexpr int32 GetHexValue(char Character)
    {
        return IsDigit(Character)                  ? Character - '0'
            : Character >= 'a' && Character <= 'f' ? Character - 'a' + 10
            : Character >= 'A' && Character <= 'F' ? Character - 'A' + 10
                                                   : -1;
    }

    /** True for a space, a tab, a line break, a form feed or a vertical tab */
    [[nodiscard]] static constexpr bool IsWhitespace(char Character)
    {
        return Character == ' ' || Character == '\t' || Character == '\n' || Character == '\r'
            || Character == '\f' || Character == '\v';
    }

    /** The lowercase form of an uppercase ASCII letter; any other character unchanged */
    [[nodiscard]] static constexpr char ToLower(char Character)
    {
        return IsUpper(Character) ? static_cast<char>(Character - 'A' + 'a') : Character;
    }

    /** The uppercase form of a lowercase ASCII letter; any other character unchanged */
    [[nodiscard]] static constexpr char ToUpper(char Character)
    {
        return IsLower(Character) ? static_cast<char>(Character - 'a' + 'A') : Character;
    }
};
