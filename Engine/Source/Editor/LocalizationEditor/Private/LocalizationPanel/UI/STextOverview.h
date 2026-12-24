#pragma once

#include "CoreMinimal.h"
#include "LocalizationPanel/Data/FLocalizationPanelData.h"
#include "TextLists/TextListsTypes.h"
#include "Texts/TextsTypes.h"

class MEditorContext;
class MTranslations;
struct FTranslationFile;

// How much of each category is translated in each language
class STextOverview final
{
public: // Functions
    STextOverview() = delete;

    /** Draws the overview, Height pixels tall */
    static void Draw(FLocalizationPanelData& Data, const MTranslations& Translations, MEditorContext& Editor, float Height);

    /** Draws the bar of Coverage from Min to Max on Canvas, and tells its numbers under the mouse. The texts of the part under the mouse, which a click asks for */
    static TOptional<ETextFilter> DrawBar(const class SUICanvas& Canvas, FVector2 Min, FVector2 Max, const FTextCoverage& Coverage, FStringView Language);

    /** How many texts of Coverage are in each state, in words */
    [[nodiscard]] static FString GetCounts(const FTextCoverage& Coverage);

private: // Functions
    /** Draws the table of categories by languages */
    static void DrawTable(FLocalizationPanelData& Data, const MTranslations& Translations, float Height);

    /** Draws the row of the category with the index Row; what a click asks for goes to OutQuery */
    static void DrawRow(TArrayView<const FTranslationFile* const> Languages, int32 Row, TOptional<FTextQuery>& OutQuery);

    /** Draws what the colors of the bars mean */
    static void DrawLegend();

    /** Draws how to begin in a project without texts or without languages, or which file must be repaired first */
    static void DrawStart(FLocalizationPanelData& Data, const MTranslations& Translations);

    /** Draws what is wrong with the texts themselves, each with a button that goes there */
    static void DrawProblems(FLocalizationPanelData& Data, const MTranslations& Translations, MEditorContext& Editor);

    /** Draws a row of the problems about Place */
    static void DrawProblem(FLocalizationPanelData& Data, MEditorContext& Editor, int32 Row, FStringView Message, const FTextPlace& Place);
};
