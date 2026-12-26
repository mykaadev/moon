#pragma once

#include "Authoring/Texts/Types/TextsTypes.h"
#include "Core/CoreMinimal.h"
#include "LocalizationEditor/Translations/Types/FTranslationChange.h"
#include "LocalizationEditor/Translations/Types/FTranslationFile.h"

// The texts and the languages as a worker thread puts them together, before they are shown
struct FTranslationJoin final
{
    /** The texts, with the notes of the source language */
    FProjectTexts Texts;

    /** The language files */
    TArray<FTranslationFile> Files;

    /** The changes of texts that others changed in the file too, with what the file has as Before */
    TArray<FTranslationChange> Both;

    /** For each language file, the new id of each translation that went along with its text, by the id before */
    TMap<FAssetId, TMap<FString, FString>> Moves;

    /** The code of the source language */
    FString SourceLanguage;

    /** The change count of the search that Texts are from */
    uint64 TextsCount = 0;

    /** True when the texts, or the language that they are in, are not the ones shown now */
    bool bTextsChanged = false;

    /** True when anything is different from what is shown now */
    bool bChanged = false;
};
