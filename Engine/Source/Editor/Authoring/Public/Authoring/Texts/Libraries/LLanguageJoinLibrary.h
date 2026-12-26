#pragma once

#include "Authoring/Texts/Types/FLanguageStatus.h"
#include "Authoring/Texts/Types/TextsTypes.h"
#include "Core/CoreMinimal.h"
#include "Localization/Types/FLanguage.h"

// Joins the texts of a project with the translations of a language. It never takes a translation away
class LLanguageJoinLibrary final
{
public: // Functions
    LLanguageJoinLibrary() = delete;

    /**
     * Gives the texts of Texts that have no translation in Language the one they had before their id changed: of the same words
     * whose old id nothing uses, or, for a text without a key, of the words that stood in the same place. Those keep the source
     * text that they were made from, so the text counts as Changed. When several translations fit as well and say different things,
     * the text gets none. While a file cannot be read, the old ids stay too. It also brings the places in Language up to date
     */
    static TArray<FMovedTranslation> MoveAlong(const FProjectTexts& Texts, FLanguage& Language);

    /**
     * How the translations of Language, one of the project's Languages, fit Texts, which are in the language SourceLanguage. As in a
     * game, a text that Language does not translate has the words of a parent, such as pt for pt-BR, or en for en-GB
     */
    [[nodiscard]] static FLanguageStatus Check(const FProjectTexts& Texts, const FLanguage& Language, const TArray<FLanguage>& Languages, FStringView SourceLanguage);

    /** How Translation, the entry of Text in the language with the code Code, is; null for none */
    [[nodiscard]] static FTextStatus CheckText(const FProjectText& Text, const FLanguageText* Translation, FStringView Code);

private: // Types
    /** The entries of a language by what they fit, as indices */
    struct FEntries
    {
        /** By their source text */
        TMap<FString, TArray<int32>> Sources;

        /** By their place */
        TMap<FString, TArray<int32>> Places;

        /** The entries that went to another text already, and whose own id is gone */
        TSet<int32> Taken;
    };

    /** What nobody can read now, and so can hold any text */
    struct FUnread
    {
        /** The names of the assets with a damaged file */
        TSet<FString> Assets;

        /** The words of types that no module has */
        TSet<FString> Words;

        /** The places of those words */
        TSet<FString> Places;

        /** True when some code cannot be read, which can have any key */
        bool bCode = false;
    };

private: // Functions
    /** The index in From, the entries of a language, of the one with the words of Text that GetFit gives the most, at least LeastFit; also of Entries.Taken with bTaken. IndexNone for none, or when nobody can tell which */
    [[nodiscard]] static int32 FindSameWords(const FProjectTexts& Texts, const FProjectText& Text, const TArray<FLanguageText>& From, const FEntries& Entries, int32 LeastFit, bool bTaken);

    /** The index in From of the entry whose words stood where Text is now; IndexNone for none */
    [[nodiscard]] static int32 FindSamePlace(const FProjectTexts& Texts, const FProjectText& Text, const TArray<FLanguageText>& From, const FEntries& Entries);

    /** How well Old fits Text, which has the same words: by its name after the category, then by its category, then by its place */
    [[nodiscard]] static int32 GetFit(const FProjectText& Text, const FLanguageText& Old);

    /** True when Old, which stood at Place, is used elsewhere in the same list, so that it only has another index now */
    [[nodiscard]] static bool IsInList(const FProjectTexts& Texts, const FLanguageText& Old, const FString& Place);

    /** What nobody can read in the project of Texts */
    [[nodiscard]] static FUnread FindUnread(const FProjectTexts& Texts);

    /** True when Entry may belong to something in Unread: a damaged file, or a type that no module has */
    [[nodiscard]] static bool IsUnsure(const FProjectTexts& Texts, const FUnread& Unread, const FLanguageText& Entry);

    /** True for the id of a key, false for one of a category and its words */
    [[nodiscard]] static bool IsKey(FStringView Id) { return !Id.Contains("#"); }

    /** Place without the numbers of list elements, which is the same for a whole list */
    [[nodiscard]] static FString GetList(FStringView Place);

    /** Counts each of Texts with its status for the whole project and every category around it */
    [[nodiscard]] static TArray<FTextCoverage> Count(const FProjectTexts& Texts, const TArray<FTextStatus>& Status);
};
