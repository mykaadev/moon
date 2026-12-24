#pragma once

#include "Commands/CommandsTypes.h"
#include "CoreMinimal.h"
#include "LocalizationPanel/Data/FLocalizationPanelData.h"

class MCommandArguments;
class MEditorContext;
class MEditorTool;
class MTranslations;

// The commands of the Localization window, for the palette and for editor scripts. Each waits until the texts are found and saves what it changed
class FLocalizationCommands final
{
public: // Functions
    FLocalizationCommands() = delete;

    /** Registers text.show, text.translate, text.note, text.open, text.preview and text.addLanguage with Tool */
    static void Register(MEditorTool& Tool, FLocalizationPanelData& Data, MTranslations& Translations, MEditorContext& Editor);

private: // Functions
    /** Shows the texts that the arguments name in the window */
    static TResult<FCommandResult> Show(const MCommandArguments& Arguments, FLocalizationPanelData& Data, MTranslations& Translations, MEditorContext& Editor);

    /** Translates one text */
    static TResult<FCommandResult> Translate(const MCommandArguments& Arguments, MTranslations& Translations);

    /** Sets the note of one text */
    static TResult<FCommandResult> SetNote(const MCommandArguments& Arguments, MTranslations& Translations);

    /** Goes to a place of one text */
    static TResult<FCommandResult> Open(const MCommandArguments& Arguments, FLocalizationPanelData& Data, MTranslations& Translations, MEditorContext& Editor);

    /** Shows the game in a language */
    static TResult<FCommandResult> Preview(const MCommandArguments& Arguments, MEditorContext& Editor);

    /** Makes the file of a language */
    static TResult<FCommandResult> AddLanguage(const MCommandArguments& Arguments, MTranslations& Translations);

    /** The text whose id or whose words are Named */
    [[nodiscard]] static TResult<const struct FProjectText*> FindText(const MTranslations& Translations, const FString& Named);
};
