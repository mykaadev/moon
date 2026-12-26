#pragma once

#include "Authoring/Texts/Types/TextsTypes.h"
#include "Core/CoreMinimal.h"
#include "LocalizationEditor/LocalizationPanel/Types/FLocalizationPanelData.h"
#include "UI/Types/UITypes.h"

class IEditorContext;
class MTextFits;
class MTranslations;
struct FTranslationFile;

// The text that is worked on: its translation, what is wrong with it, and where it stands
class WTextDetailsWidget final
{
public: // Functions
    WTextDetailsWidget() = delete;

    /** Draws the picked text in a panel of Size pixels */
    static void Draw(FLocalizationPanelData& Data, MTranslations& Translations, MTextFits& Fits, IEditorContext& Editor, FVector2 Size);

private: // Functions
    /** Draws a text of the project */
    static void DrawText(FLocalizationPanelData& Data, MTranslations& Translations, MTextFits& Fits, const FTranslationFile& File, IEditorContext& Editor, const FProjectText& Text);

    /** Draws a translation that no text of the project uses */
    static void DrawUnused(FLocalizationPanelData& Data, MTranslations& Translations, const FTranslationFile& File);

    /** Draws the name of the text with State on its right */
    static void DrawTitle(FStringView Name, FStringView State, EUITone Tone);

    /** Draws the field with the translation, what is wrong with it, and the button to the next text */
    static void DrawTranslation(FLocalizationPanelData& Data, MTranslations& Translations, const FTranslationFile& File, const FProjectText& Text, const FTextStatus& Status);

    /** Draws the placeholders that go in at the cursor with a click */
    static void DrawParts(FLocalizationPanelData& Data, const FTranslationFile& File, const FProjectText& Text);

    /** Draws how the translation reads with numbers */
    static void DrawExamples(const FTranslationFile& File, const FProjectText& Text, const FString& Words);

    /** Draws the note for the translators of every language */
    static void DrawNote(FLocalizationPanelData& Data, MTranslations& Translations, const FProjectText& Text);

    /** Draws each place where the text stands, with a button that goes there */
    static void DrawPlaces(FLocalizationPanelData& Data, IEditorContext& Editor, const FProjectText& Text);

    /** Draws whether the translation fits in its widgets, and has all its letters in their fonts */
    static void DrawFits(MTextFits& Fits, const FProjectText& Text, const FString& Words);

    /** Draws a small heading, also of a language in its own words */
    static void DrawLabel(FStringView Label);
};
