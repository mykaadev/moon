#pragma once

#include "Core/Strings/Types/FStringView.h"

// Says which form of a word goes with a number in a language, after the cardinal rules of the Unicode CLDR
class LPluralRulesLibrary final
{
public: // Functions
    LPluralRulesLibrary() = delete;

    /**
     * The plural group of Number in Language, such as "pt-BR": zero, one, two, few, many or other. Digits after the point count, so
     * "1.0" can differ from "1". A language whose rules are not here counts like English. Empty when Number is not a number
     * such as "3" or "-2.5"
     */
    [[nodiscard]] static FStringView GetGroup(FStringView Language, FStringView Number);

private: // Functions
    /** The group of the number Whole with the digits Fraction after its point; its sign makes no difference */
    [[nodiscard]] static FStringView FindGroup(FStringView Language, int64 Whole, FStringView Fraction);

    /** The group of a whole number in Russian and Ukrainian */
    [[nodiscard]] static FStringView FindEastSlavicGroup(int64 Whole);

    /** The group of a whole number in Polish */
    [[nodiscard]] static FStringView FindPolishGroup(int64 Whole);

    /** The group in Croatian, Serbian and Bosnian, where the digits after the point count alone when there are some */
    [[nodiscard]] static FStringView FindSouthSlavicGroup(int64 Counted);

    /** The group of a whole number in Slovenian */
    [[nodiscard]] static FStringView FindSlovenianGroup(int64 Whole);

    /** The group in Lithuanian, with the number Decimals after the point */
    [[nodiscard]] static FStringView FindLithuanianGroup(int64 Whole, int64 Decimals);

    /** The group in Latvian, with the digits Fraction after the point */
    [[nodiscard]] static FStringView FindLatvianGroup(int64 Whole, FStringView Fraction);

    /** True for a number that ends in 11 to 19 */
    [[nodiscard]] static bool EndsInElevenToNineteen(int64 Whole);

    /** True for a number that ends in 2, 3 or 4, but not in 12, 13 or 14 */
    [[nodiscard]] static bool EndsInTwoToFour(int64 Whole);
};
