#pragma once

#include "Core/Containers/Types/TArray.h"
#include "Core/Strings/Types/FString.h"
#include "Core/Strings/Types/FTextPiece.h"
#include "Core/Strings/Types/FTextValue.h"
#include "Core/Templates/Types/TFunction.h"
#include "Core/Templates/Types/TOptional.h"

// Puts values into texts for players: {Name} by its name, and {Count|one:coin|other:coins} by the number, the word or the form that Count has
class LTextFormatLibrary final
{
public: // Functions
    LTextFormatLibrary() = delete;

    /**
     * Text with its placeholders filled in. FindValue gives the value of a name; without one, the braces stay as they are. A choice
     * goes by the form of the value, or by its words when it has no form: it takes the option of that name, such as 0 or female, then
     * the plural group of a number in Language, then other
     */
    [[nodiscard]] static FString Format(FStringView Text, FStringView Language, const TFunction<TOptional<FTextValue>(FStringView)>& FindValue);

    /** The parts of Text, in order; braces that do not close are plain words */
    [[nodiscard]] static TArray<FTextPiece> Split(FStringView Text);

    /** The names in the braces of Text, each once, in order */
    [[nodiscard]] static TArray<FString> GetPlaceholders(FStringView Text);

    /** What is wrong with the braces of Text, a sentence for each mistake; empty for a good text */
    [[nodiscard]] static TArray<FString> FindMistakes(FStringView Text);

    /**
     * What is wrong with Translation, the words of Source in Language, a sentence for each mistake: mistakes in braces that Source does
     * not have, placeholders that are missing or unknown, and a choice by number without an option for a plural group of Language
     */
    [[nodiscard]] static TArray<FString> FindTranslationMistakes(FStringView Source, FStringView Translation, FStringView Language);

    /** False for a text that needs no translation, as it has no letter outside of its placeholders and no choice, such as "{Score} / 10" */
    [[nodiscard]] static bool HasWords(FStringView Text);

private: // Types
    /** One option of a choice */
    struct FOption final
    {
        /** What it is for, such as "one"; empty when the option has no colon */
        FStringView Name;

        /** Its words */
        FStringView Words;
    };

private: // Functions
    /** The options in Options, as a piece gives them */
    [[nodiscard]] static TArray<FOption> ReadOptions(FStringView Options);

    /** The words of Options that fit Value in Language; unset when none do */
    [[nodiscard]] static TOptional<FStringView> Choose(FStringView Options, FStringView Value, FStringView Language);

    /** Adds the names in Text that have an option for a plural group to Names, each once */
    static void AddPluralNames(FStringView Text, TArray<FString>& Names);

    /** Adds the plural groups of Language that the choice Piece has no option for to Mistakes */
    static void AddMissingGroups(const FTextPiece& Piece, FStringView Language, TArray<FString>& Mistakes);

    /** Adds what is wrong with the choice Piece to Mistakes */
    static void AddChoiceMistakes(const FTextPiece& Piece, TArray<FString>& Mistakes);
};
