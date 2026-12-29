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

    /** The words of the widget at Index with what it reads from Values in them */
    [[nodiscard]] FString Fill(int32 Index, const class FWidgetValues& Values) const;

private: // Types
    /** The words of one widget */
    struct FNodeWords final
    {
        /** The text of the widget that Translation is of */
        FString Source;

        /** The text in the language of the player */
        FTranslation Translation;
    };

private: // Variables
    /** The words of each widget, in the order of the tree */
    TArray<FNodeWords> Nodes;

    /** The category that Nodes were translated in */
    FString Category;

    /** The revision of the localization that Nodes are of; 0 for none */
    uint64 Revision = 0;
};
