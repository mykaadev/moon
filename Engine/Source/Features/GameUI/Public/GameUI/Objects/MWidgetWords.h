#pragma once

#include "Core/CoreMinimal.h"
#include "GameUI/Types/FWidgetTree.h"
#include "GameUI/Types/GameUITypes.h"
#include "Localization/Types/FTranslation.h"

class SLocalizationSubsystem;

// The words that the widgets of a screen show; a text is translated once, and again when it, its category or the language changes
class MWidgetWords final
{
public: // Functions
    /** Translates the text of each widget of Tree, whose file is at Path; keeps those that did not change */
    void Translate(const FWidgetTree& Tree, FStringView Path, const SLocalizationSubsystem& Localization);

    /** Takes the text of each widget of Tree as it is, in the source language */
    void TakeSource(const FWidgetTree& Tree, const SLocalizationSubsystem& Localization);

    /** Adds the words of the localized texts of Bindings to its texts; after Translate */
    void AddLocalizedTexts(FWidgetBindings& Bindings, const SLocalizationSubsystem& Localization);

    /** Puts the values of Bindings into the words */
    void Fill(const FWidgetBindings& Bindings);

    /** The words that the widget at Index shows, as the last Fill made them */
    [[nodiscard]] const FString& GetShown(int32 Index) const { return Nodes[Index].Shown; }

private: // Types
    /** The words of one widget */
    struct FNodeWords final
    {
        /** The text of the widget that Translation is of */
        FString Source;

        /** The text in the language of the player */
        FTranslation Translation;

        /** The translation with its values */
        FString Shown;
    };

    /** The words of a text that the game bound */
    struct FBoundWords final
    {
        /** The text that the game gave */
        FText Text;

        /** Its words in the language of the player */
        FString Words;
    };

private: // Variables
    /** The words of each widget, in the order of the tree */
    TArray<FNodeWords> Nodes;

    /** The words of the localized texts that the game bound, by name */
    TMap<FString, FBoundWords> Bound;

    /** The category that Nodes were translated in */
    FString Category;

    /** The revision of the localization that Nodes and Bound are of; 0 for none */
    uint64 Revision = 0;
};
