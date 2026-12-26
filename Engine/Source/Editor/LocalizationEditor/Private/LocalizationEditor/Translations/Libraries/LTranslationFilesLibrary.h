#pragma once

#include "Authoring/Texts/Types/TextsTypes.h"
#include "Core/CoreMinimal.h"
#include "LocalizationEditor/Translations/Types/FTranslationChange.h"
#include "LocalizationEditor/Translations/Types/FTranslationFile.h"
#include "LocalizationEditor/Translations/Types/FTranslationJoin.h"

// Reads language files and joins them with the texts of the project and with changes that are not saved. Works on any thread
class LTranslationFilesLibrary final
{
public: // Functions
    LTranslationFilesLibrary() = delete;

    /**
     * Reads File, one of Join, again when others wrote to it, and fits it to the texts of Join. Changes that are not saved stay;
     * where the file has another translation than before for the same text, the change goes to Both with the one of the file as
     * Before. A file that cannot be read gets a Problem and keeps what is known of it
     */
    static void Refresh(FTranslationFile& File, FTranslationJoin& Join);

    /** Gives each of Changes the id that its text has now, by the Moves of a join */
    static void Follow(TArray<FTranslationChange>& Changes, const TMap<FAssetId, TMap<FString, FString>>& Moves);

    /** Counts how the translations of each language in Files fit Texts, which are in the language SourceLanguage */
    static void Check(TArray<FTranslationFile>& Files, const FProjectTexts& Texts, FStringView SourceLanguage);

    /** Counts again for the text Id alone, in each language of Files, as one can have the words of another */
    static void CheckText(TArray<FTranslationFile>& Files, const FProjectTexts& Texts, const FString& Id, FStringView SourceLanguage);

    /** Makes Changes in File, or takes them back with bBack; what no text of Texts uses goes to its unused translations */
    static void SetEntries(FTranslationFile& File, const TArray<FTranslationChange>& Changes, bool bBack, const FProjectTexts& Texts);

    /** The entry of the text Id; unset for none */
    [[nodiscard]] static TOptional<FLanguageText> GetEntry(const FTranslationFile& File, const FString& Id);

    /** What Language has other than Saved */
    [[nodiscard]] static TArray<FTranslationChange> FindEdits(const FTranslationFile& File);

    /** True when both have the same translation of the same source text, and the same note */
    [[nodiscard]] static bool IsSame(const TOptional<FLanguageText>& A, const TOptional<FLanguageText>& B);

    /** Keeps Written, the text Data, as what the file of File has now */
    static void SetSaved(FTranslationFile& File, FLanguage Written, FString Data);

    /** The lines of Data above its first table, which people wrote */
    [[nodiscard]] static FStringView GetComment(FStringView Data);

private: // Functions
    /** Makes Data, whose contents are Parsed, what File has, with the changes that are not saved on top */
    static void TakeData(FTranslationFile& File, FString Data, FLanguage Parsed, FTranslationJoin& Join);

    /** Lets the translations of File go along with their texts, and tells Join their new ids */
    static void MoveAlong(FTranslationFile& File, FTranslationJoin& Join);

    /** Puts Entry into the language of File without counting */
    static void PutEntry(FTranslationFile& File, const FString& Id, const TOptional<FLanguageText>& Entry);

    /** Fills Indices */
    static void Index(FTranslationFile& File);

    /** Counts the translations whose id the file does not have */
    static void CountMoved(FTranslationFile& File);

    /** Adds By to the number of texts in State, for each category that holds Category */
    static void Count(FLanguageStatus& Status, FStringView Category, ETextState State, int32 By);
};
