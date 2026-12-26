#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "LocalizationEditor/LocalizationPanel/Types/FLanguageCard.h"
#include "LocalizationEditor/LocalizationPanel/Types/FLocalizationPanelData.h"
#include "LocalizationEditor/TextFits/Objects/MTextFits.h"
#include "LocalizationEditor/Translations/Objects/MTranslations.h"

// The Localization window: how much of the project is translated, and every text with its translation
class MLocalizationTool final : public MEditorTool
{
public: // Functions
    /** The id of the tool and of its panel. Layout files save it, so it never changes */
    static constexpr FName ToolId = FName("Editor.Localization");

    /** Starts to look for the texts of the project of InEditor */
    explicit MLocalizationTool(class IEditorContext& InEditor);

    /** Saves the changes */
    ~MLocalizationTool() override;

    /** Follows the files of the project and saves changes */
    void Update() override;

    /** Draws the dialog that adds a language */
    void DrawOverlay() override;

private: // Functions
    /** Draws the panel */
    void Draw();

    /** True for the texts of a language, false for the overview, which also shows in Texts while the project has no language */
    [[nodiscard]] bool ShowsTexts() const { return Data.bTexts && !Data.Query.Language.IsEmpty(); }

    /** What the mouse over the panel's tab tells: what its number counts */
    [[nodiscard]] FString GetTooltip() const;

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
    MTranslations Translations;

    /** Tells whether a translation fits where it shows */
    MTextFits Fits;

    /** When Update ran last, as LSystemLibrary::GetMonotonicNanoseconds gives it */
    uint64 UpdatedAt = LSystemLibrary::GetMonotonicNanoseconds();

    /** Watches the code of the project; null when it has none */
    TUniquePtr<class MFileWatcher> Code;

    /** What the panel shows */
    FLocalizationPanelData Data;
};
