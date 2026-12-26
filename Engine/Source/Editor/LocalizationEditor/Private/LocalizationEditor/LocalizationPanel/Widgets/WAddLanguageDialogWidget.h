#pragma once

#include "Core/CoreMinimal.h"
#include "LocalizationEditor/LocalizationPanel/Types/FLocalizationPanelData.h"

class MTranslations;

// The dialog that adds a language to translate into
class WAddLanguageDialogWidget final
{
public: // Functions
    WAddLanguageDialogWidget() = delete;

    /** Opens the dialog, empty */
    static void Open(FLocalizationPanelData& Data);

    /** Draws the dialog while it is open */
    static void Draw(FLocalizationPanelData& Data, MTranslations& Translations);

private: // Functions
    /** Draws the common languages that the project does not have */
    static void DrawList(FAddLanguageData& Adding, const MTranslations& Translations);
};
