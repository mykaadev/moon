#pragma once

#include "Strings/FStringView.h"

#include <initializer_list>

// What a typed search finds, the same in every list with a search field
class FTextSearch final
{
public: // Functions
    FTextSearch() = delete;

    /** True when each word of Search is in one of Texts, in any letter case; an empty search finds everything */
    [[nodiscard]] static bool Matches(FStringView Search, std::initializer_list<FStringView> Texts);

private: // Functions
    /** True when Word is in one of Texts */
    [[nodiscard]] static bool HasWord(FStringView Word, std::initializer_list<FStringView> Texts);
};
