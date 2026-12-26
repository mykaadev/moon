#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "LocalizationEditor/LocalizationPanel/Types/FLanguageCard.h"
#include "LocalizationEditor/LocalizationPanel/Types/FLocalizationPanelData.h"
#include "LocalizationEditor/TextFits/Objects/MTextFits.h"
#include "LocalizationEditor/Translations/Objects/MTranslations.h"

// Draws the panel of MLocalizationTool
class WLocalizationPanelWidget final
{
public: // Functions
    /** Draws for MLocalizationTool, which holds what this refers to */
    WLocalizationPanelWidget(IEditorContext& InEditor, MTranslations& InTranslations, MTextFits& InFits, FLocalizationPanelData& InData);

    /** Draws the panel */
    void Draw();

private: // Functions
    /** Runs the keys of the panel while it has the keyboard */
    void RunKeys();

    /** Draws the row at the top: the two views, the search, the preview and Add Language. Without bCards, a menu picks the language */
    void DrawBar(bool bCards);

    /** Draws the search, the filter and how many texts fit, in the rest of the line */
    void DrawSearch();

    /** Draws the button that picks the language of the game, and its menu */
    void DrawPreview(const FString& Label);

    /** Draws a card for each language, in rows */
    void DrawCards();

    /** Draws the button that picks the language in place of the cards, where they have no room */
    void DrawLanguageMenu();

    /** Draws Card, and what DrawRest draws below its name; true in the frame it is clicked */
    [[nodiscard]] static bool DrawCard(const FLanguageCard& Card, const TFunction<void(const class WUICanvasWidget&)>& DrawRest);

    /** Draws Card, which says Line below its name */
    [[nodiscard]] static bool DrawCard(const FLanguageCard& Card, FStringView Line);

    /** Draws what is left to do in File at the bottom of the card Canvas; without room for all, what is wrong stays */
    static void DrawCounts(const WUICanvasWidget& Canvas, const FTranslationFile& File);

    /** Draws the card of File */
    void DrawLanguageCard(const FTranslationFile& File);

    /** Draws what is saved and what is going on */
    void DrawStatus();

    /** True when the cards of every language fit into one row of Room pixels */
    [[nodiscard]] bool DoCardsFit(float Room) const;

private: // Variables
    /** The editor */
    IEditorContext& Editor;

    /** The texts and their translations */
    MTranslations& Translations;

    /** Tells whether a translation fits where it shows */
    MTextFits& Fits;

    /** What the panel shows */
    FLocalizationPanelData& Data;
};
