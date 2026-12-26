#pragma once

#include "Authoring/Texts/Types/TextsTypes.h"
#include "Core/CoreMinimal.h"
#include "LocalizationEditor/TextLists/Types/FTextExample.h"
#include "LocalizationEditor/TextLists/Types/FTextList.h"

struct FTranslationFile;

// Finds texts for lists, and what helps to translate one
class LTextListsLibrary final
{
public: // Functions
    LTextListsLibrary() = delete;

    /** Makes List again when Query or the project changed since. Keep, the text that is worked on, stays in it when only the project did. True when it was made */
    static bool Update(FTextList& List, const FTextQuery& Query, const class MTranslations& Translations, const FString& Keep);

    /** The text after Id in List, or before it with a Step of -1; Id itself at the end, and the first text when Id is not in it */
    [[nodiscard]] static FString FindBeside(const FTextList& List, const FString& Id, int32 Step);

    /** The next text after Id in List that is not translated well, from its start again after its end; empty when there is none */
    [[nodiscard]] static FString FindNextLeft(const FTextList& List, const FString& Id, const MTranslations& Translations);

    /** How many of the texts of Coverage are left to translate or to look at */
    [[nodiscard]] static int32 CountLeft(const FTextCoverage& Coverage) { return Coverage.Changed + Coverage.Wrong + Coverage.Missing; }

    /** The placeholders that a translation of Source can use, and the choices that fit them in Language, such as "{Count|one:|other:}" */
    [[nodiscard]] static TArray<FString> GetParts(FStringView Source, FStringView Language);

    /**
     * How Translation, of the text Source, reads with 1, with 5 and with a number of each other plural group of Language in each
     * placeholder that has a choice by number, or when none has, in each without a choice; empty when there is no such placeholder
     */
    [[nodiscard]] static TArray<FTextExample> GetExamples(FStringView Source, FStringView Translation, FStringView Language);

private: // Functions
    /** True when the text with Status fits Query */
    [[nodiscard]] static bool Fits(const FTextQuery& Query, const FProjectText& Text, const FTextStatus& Status);

    /** The names of the options in Options, as a piece gives them */
    [[nodiscard]] static TArray<FString> GetOptionNames(FStringView Options);

    /** True when Name is a plural group or a number */
    [[nodiscard]] static bool IsForNumbers(const FString& Name);

    /** The smallest number of each plural group of Language, from 1 up, then one of other when no small number is */
    [[nodiscard]] static TMap<FString, int32> FindGroups(FStringView Language);
};
