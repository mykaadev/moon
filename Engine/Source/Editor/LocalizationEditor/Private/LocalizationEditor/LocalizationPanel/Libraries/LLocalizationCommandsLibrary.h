#pragma once

#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/CoreMinimal.h"
#include "LocalizationEditor/LocalizationPanel/Types/FLocalizationPanelData.h"

class FCommandArguments;
class IEditorContext;
class MEditorTool;
class MTranslations;

// The commands of the Localization window, for the palette and for editor scripts. Each waits until the texts are found and saves what it changed
class LLocalizationCommandsLibrary final
{
public: // Functions
    LLocalizationCommandsLibrary() = delete;

    /** Registers text.show, text.translate, text.note, text.open, text.preview and text.addLanguage with Tool */
    static void Register(MEditorTool& Tool, FLocalizationPanelData& Data, MTranslations& Translations, IEditorContext& Editor);

private: // Functions
    /** Shows the texts that the arguments name in the window */
    static TResult<FCommandResult> Show(const FCommandArguments& Arguments, FLocalizationPanelData& Data, MTranslations& Translations, IEditorContext& Editor);

    /** Translates one text */
    static TResult<FCommandResult> Translate(const FCommandArguments& Arguments, MTranslations& Translations);

    /** Sets the note of one text */
    static TResult<FCommandResult> SetNote(const FCommandArguments& Arguments, MTranslations& Translations);

    /** Goes to a place of one text */
    static TResult<FCommandResult> Open(const FCommandArguments& Arguments, FLocalizationPanelData& Data, MTranslations& Translations, IEditorContext& Editor);

    /** Shows the game in a language */
    static TResult<FCommandResult> Preview(const FCommandArguments& Arguments, IEditorContext& Editor);

    /** Makes the file of a language */
    static TResult<FCommandResult> AddLanguage(const FCommandArguments& Arguments, MTranslations& Translations);

    /** The text whose id or whose words are Named */
    [[nodiscard]] static TResult<const struct FProjectText*> FindText(const MTranslations& Translations, const FString& Named);
};
