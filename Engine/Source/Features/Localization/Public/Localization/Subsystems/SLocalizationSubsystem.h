#pragma once

#include "Core/CoreMinimal.h"
#include "Localization/Types/FLanguageInfo.h"
#include "Localization/Types/FLanguageText.h"
#include "Localization/Types/FTranslation.h"
#include "World/Subsystems/SSubsystem.h"

// Turns the texts for players into words, in the language that text.Language says, from the language files of the project
class SLocalizationSubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the localization with Types as a subsystem of the session, run before each frame draws */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the languages of the session's assets and loads the one of the player */
    void Initialize(class MSession& Session) override;

    /** Changes the language when a setting of FTextSettings changed */
    void OnSettingsChanged(const struct FStructInfo& Struct) override;

    /** Reads the languages again when the file of one changed */
    void OnFrame(float DeltaTime) override;

    /** The finished words of Text in the language of the player */
    [[nodiscard]] FString GetText(const FText& Text) const;

    /** The words of Text in the language of the player, before its values go in: its translation when that was made from the same source text, or else its source text */
    [[nodiscard]] FTranslation Translate(const FText& Text) const;

    /** The languages that a player can choose: each file of the project, and the source language, whose name also comes from a file */
    [[nodiscard]] const TArray<FLanguageInfo>& GetLanguages() const { return Languages; }

    /** The code of the language of the player */
    [[nodiscard]] const FString& GetLanguage() const { return Language; }

    /** Shows the language Code in place of the one of the player until the program ends, without a setting; an empty one ends that */
    void SetPreview(FStringView Code);

    /** The language that SetPreview set; empty for none */
    [[nodiscard]] const FString& GetPreview() const { return Preview; }

    /** The code of the language that the source texts are written in */
    [[nodiscard]] const FString& GetSourceLanguage() const { return SourceLanguage; }

    /** The code of the language around Code, where players see what Code does not translate, such as pt for pt-BR; empty for none */
    [[nodiscard]] static FStringView GetParent(FStringView Code);

    /** A number that grows each time words can have changed; whoever keeps words makes them again then */
    [[nodiscard]] uint64 GetRevision() const { return Revision; }

private: // Types
    /** The translations of one file */
    struct FTable final
    {
        /** The code of its language */
        FString Code;

        /** Its translated texts, by id */
        TMap<FString, FLanguageText> Texts;
    };

private: // Functions
    /** Finds the languages, picks the one of the player and loads its texts */
    void Reload();

    /** Reads the head of each language file into Languages */
    void FindLanguages();

    /** The code of the language that players see now */
    [[nodiscard]] FString PickLanguage() const;

    /** The language that the game has for Code: the same, or its parent, such as pt for pt-BR; null for none */
    [[nodiscard]] const FLanguageInfo* FindClosest(FStringView Code) const;

    /** The language of exactly Code, compared without regard to case; null for none */
    [[nodiscard]] const FLanguageInfo* FindLanguage(FStringView Code) const;

    /** Loads the texts of Info into Tables; a file that cannot be read is told once and left out */
    void LoadTable(const FLanguageInfo& Info);

private: // Variables
    /** Holds the language files; null in a session without assets */
    const class MAssetRegistry* Assets = nullptr;

    /** Holds FTextSettings; null in a session without settings */
    const class MSettingRegistry* Settings = nullptr;

    /** The languages that a player can choose */
    TArray<FLanguageInfo> Languages;

    /** The language of the player */
    FString Language;

    /** The language to show in its place; empty for none */
    FString Preview;

    /** The language of the source texts */
    FString SourceLanguage;

    /** The translations: those of the language of the player, then those of its parents; none for the source language, which the texts are in already */
    TArray<FTable> Tables;

    /** How often the words can have changed */
    uint64 Revision = 0;
};
