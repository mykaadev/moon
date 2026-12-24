#pragma once

#include "Commands/AuthoringCommandsTypes.h"
#include "Commands/MCommands.h"
#include "CoreMinimal.h"
#include "Localization/Data/FLanguage.h"
#include "Texts/TextsTypes.h"

// The command that checks the translations of a project where nobody watches, such as on a build server
class FTextCommands final
{
public: // Functions
    FTextCommands() = delete;

    /** Registers text.check in Commands */
    static void Register(MCommands& Commands, const FAuthoringCommandContext& Context);

private: // Functions
    /** Finds the texts of the project and tells what is not translated in each language */
    [[nodiscard]] static TResult<FCommandResult> Check(const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The languages of the project without SourceLanguage */
    [[nodiscard]] static TResult<TArray<FLanguage>> LoadLanguages(const FAuthoringCommandContext& Context, FStringView SourceLanguage);

    /** Adds what is wrong with the texts themselves, and what nobody can check, to Lines; true when something is */
    static bool AddProblems(const FProjectTexts& Texts, TArray<FString>& Lines);

    /** Adds how much of Language, one of Languages, players see translated and what they do not to Lines; true when something is left to do */
    static bool AddLanguage(const FProjectTexts& Texts, const FLanguage& Language, const TArray<FLanguage>& Languages, FStringView SourceLanguage, TArray<FString>& Lines);

    /** The code of the language that the project's texts are written in */
    [[nodiscard]] static TResult<FString> GetSourceLanguage(const FAuthoringCommandContext& Context);
};
