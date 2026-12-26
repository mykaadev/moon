#pragma once

#include "Core/Strings/Types/FStringView.h"

// The key and the source text of MTEXT, literals that the compiler checks
class FTextLiteral final
{
public: // Functions
    /** InKey, such as "Hud.CoinsFound", and InSource, the words in the language that the project is written in */
    consteval FTextLiteral(const char* InKey, const char* InSource)
        : Key(InKey)
        , Source(InSource)
    {
        if (!IsKey(Key))
        {
            KeyMustBeCategoryDotName();
        }
        if (Source.IsEmpty())
        {
            SourceTextMustNotBeEmpty();
        }
    }

    /** True for names of letters, digits, '_' and '-', with a dot between each, and at least one dot */
    [[nodiscard]] static constexpr bool IsKey(FStringView Text)
    {
        int32 Dots = 0;
        char Before = '.';
        for (const char Character : Text)
        {
            const bool bDot = Character == '.';
            if (bDot ? Before == '.' : !LCharLibrary::IsAlphaNumeric(Character) && Character != '_' && Character != '-')
            {
                return false;
            }
            Dots += bDot ? 1 : 0;
            Before = Character;
        }
        return Dots > 0 && Before != '.';
    }

    /** The key */
    [[nodiscard]] constexpr FStringView GetKey() const { return Key; }

    /** The source text */
    [[nodiscard]] constexpr FStringView GetSource() const { return Source; }

private: // Functions
    /** Never runs: the compiler names it when a key is not like "Hud.CoinsFound" */
    static void KeyMustBeCategoryDotName();

    /** Never runs: the compiler names it when the source text is empty */
    static void SourceTextMustNotBeEmpty();

private: // Variables
    /** The key */
    FStringView Key;

    /** The source text */
    FStringView Source;
};
