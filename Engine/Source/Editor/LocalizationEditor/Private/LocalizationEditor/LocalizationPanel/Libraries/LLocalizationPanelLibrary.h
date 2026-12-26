#pragma once

#include "Core/CoreMinimal.h"
#include "LocalizationEditor/LocalizationPanel/Types/FLocalizationPanelData.h"

class IEditorContext;
class MTranslations;
struct FLanguageInfo;
struct FTranslationFile;

// What people do in the Localization window
class LLocalizationPanelLibrary final
{
public: // Functions
    LLocalizationPanelLibrary() = delete;

    /** Keeps the language and the picked text ones that exist, and makes the list again when it has to; call before the window is drawn */
    static void Update(FLocalizationPanelData& Data, const MTranslations& Translations);

    /** The language that the window shows, or would show in Texts; null when the project has none */
    [[nodiscard]] static const FTranslationFile* FindShown(const FLocalizationPanelData& Data, const MTranslations& Translations);

    /** Shows the texts of Query and picks the first one */
    static void ShowTexts(FLocalizationPanelData& Data, FTextQuery Query);

    /** Picks the text Id and scrolls to it; with bType the translation field takes the keyboard */
    static void Pick(FLocalizationPanelData& Data, const FString& Id, bool bType);

    /** Picks the next text of the list that is left to do, and says so when none is */
    static void PickNextLeft(FLocalizationPanelData& Data, const MTranslations& Translations);

    /** Takes the last change of a translation back, or makes it again, and shows its text */
    static void MoveStep(FLocalizationPanelData& Data, MTranslations& Translations, bool bBack);

    /** Tells a person why something failed; nothing for a success */
    static void Tell(const TResult<void>& Result);

    /** The name of the language Info, also when it has no file that says one */
    [[nodiscard]] static FString GetName(const FLanguageInfo& Info);

    /** The name of the language that the game shows now */
    [[nodiscard]] static FString GetShownLanguage(IEditorContext& Editor);

    /** True while the editor shows the game in a language of its own and not in the one that the settings say */
    [[nodiscard]] static bool IsPreviewing(IEditorContext& Editor);

    /** Shows the game and the scene in the language Code until the editor closes, without saving a setting; an empty one ends that */
    static TResult<void> Preview(IEditorContext& Editor, FStringView Code);
};
