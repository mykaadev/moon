#pragma once

#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Authoring/Texts/Types/TextsTypes.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"
#include "Localization/Types/FLanguage.h"

// The command that checks the translations of a project where nobody watches, such as on a build server
class LTextCommandsLibrary final
{
public: // Functions
    LTextCommandsLibrary() = delete;

    /** Registers text.check in Commands */
    static void Register(MCommandRegistry& Commands, const FAuthoringCommandContext& Context);

private: // Functions
    /** Finds the texts of the project and tells what is not translated in each language */
    [[nodiscard]] static TResult<FCommandResult> Check(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The languages of the project without SourceLanguage */
    [[nodiscard]] static TResult<TArray<FLanguage>> LoadLanguages(const FAuthoringCommandContext& Context, FStringView SourceLanguage);

    /** Adds what is wrong with the texts themselves, and what nobody can check, to Lines; true when something is */
    static bool AddProblems(const FProjectTexts& Texts, TArray<FString>& Lines);

    /** Adds how much of Language, one of Languages, players see translated and what they do not to Lines; true when something is left to do */
    static bool AddLanguage(const FProjectTexts& Texts, const FLanguage& Language, const TArray<FLanguage>& Languages, FStringView SourceLanguage, TArray<FString>& Lines);

    /** The code of the language that the project's texts are written in */
    [[nodiscard]] static TResult<FString> GetSourceLanguage(const FAuthoringCommandContext& Context);
};
