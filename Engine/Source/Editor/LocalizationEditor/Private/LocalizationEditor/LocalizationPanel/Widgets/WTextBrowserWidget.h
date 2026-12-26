#pragma once

#include "Authoring/Texts/Types/TextsTypes.h"
#include "Core/CoreMinimal.h"
#include "LocalizationEditor/LocalizationPanel/Types/FLocalizationPanelData.h"
#include "UI/Types/UITypes.h"

class IEditorContext;
class MTextFits;
class MTranslations;
struct FTranslationFile;

// The texts of one language: the categories, the list, and the text that is worked on
class WTextBrowserWidget final
{
public: // Functions
    WTextBrowserWidget() = delete;

    /** Draws the browser, Height pixels tall */
    static void Draw(FLocalizationPanelData& Data, MTranslations& Translations, MTextFits& Fits, IEditorContext& Editor, float Height);

    /** The word for State, its color, and what it means, for the mouse over it */
    [[nodiscard]] static FStringView GetStateName(ETextState State);
    [[nodiscard]] static EUITone GetStateTone(ETextState State);
    [[nodiscard]] static FStringView GetStateTooltip(ETextState State);

private: // Functions
    /** Draws the categories with how much is left to do in each */
    static void DrawTree(FLocalizationPanelData& Data, const FTranslationFile& File, FVector2 Size);

    /** Draws a button that names the picked category and opens a menu of all, in place of the tree */
    static void DrawCategoryMenu(FLocalizationPanelData& Data, const FTranslationFile& File);

    /** What to show after a click on Category, or on the translations that nothing uses with bUnused */
    [[nodiscard]] static FTextQuery MakeQuery(const FLocalizationPanelData& Data, FStringView Category, bool bUnused);

    /** Draws a row of the tree with Left on its right, or a check mark for 0; true in the frame it is clicked */
    [[nodiscard]] static bool DrawTreeRow(FStringView Id, FStringView Name, int32 Depth, bool bStrong, bool bPicked, int32 Left);

    /** Draws the list of texts, with the menu of the categories above it when bTree says that there is no tree */
    static void DrawList(FLocalizationPanelData& Data, MTranslations& Translations, const FTranslationFile& File, FVector2 Size, bool bTree);

    /** Draws the button that removes every translation of List that nothing uses; true in the frame it is clicked */
    [[nodiscard]] static bool DrawRemoveAll(const FTextList& List);

    /** Draws the row of the text Id */
    static void DrawRow(FLocalizationPanelData& Data, const MTranslations& Translations, const FTranslationFile& File, const FString& Id, bool bKeys);
};
