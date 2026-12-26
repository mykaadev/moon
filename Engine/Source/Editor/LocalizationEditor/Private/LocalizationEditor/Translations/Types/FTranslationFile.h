#pragma once

#include "Assets/Types/FAssetId.h"
#include "Authoring/Texts/Types/FLanguageStatus.h"
#include "Core/CoreMinimal.h"
#include "Localization/Types/FLanguage.h"

// One language file of the project, with the changes that it does not have yet
struct FTranslationFile final
{
public: // Functions
    /** True while there are changes that the file does not have */
    [[nodiscard]] bool HasEdits() const { return EditCount != SavedEditCount; }

    /** True when it can be shown as a language: somebody could read it once, and no other file has the same one */
    [[nodiscard]] bool IsLanguage() const { return !Language.Code.IsEmpty() && Twin.IsEmpty(); }

    /** The name of the language for people: its own name, its code, or that of the file while nobody can read it */
    [[nodiscard]] FString GetName() const;

    /** The entry of the text Id, or null */
    [[nodiscard]] const FLanguageText* Find(const FString& Id) const;

public: // Variables
    /** The asset */
    FAssetId Asset;

    /** Its file on the disk */
    FString Path;

    /** The path that people see, such as "Content/Languages/French" */
    FString Title;

    /** True once the file was read; false again while it cannot be read, and then nothing is ever written to it */
    bool bRead = false;

    /** Why the file cannot be read or written; empty when all is well */
    FString Problem;

    /** The title of another file of the same language, which the game uses instead of this one; empty for none */
    FString Twin;

    /** The text of its data when it was last read or written, which tells the writes of others from the own ones */
    FString Data;

    /** The ids that the file has */
    TSet<FString> Ids;

    /** What the file has, where translations went along with their texts */
    FLanguage Saved;

    /** What people see here: Saved with the changes since then */
    FLanguage Language;

    /** The index in Language.Texts of each id */
    TMap<FString, int32> Indices;

    /** How the translations fit the texts of the project; empty for the source language */
    FLanguageStatus Status;

    /** How many translations went to another id than the file has. The game finds them once the file is saved */
    int32 MovedCount = 0;

    /** How often Language was changed, and how often when the file was last written */
    uint64 EditCount = 0;
    uint64 SavedEditCount = 0;

    /** The seconds until the changes are written */
    float SecondsToSave = 0.0f;
};
