#pragma once

#include "Core/CoreMinimal.h"
#include "GameUI/Types/FWidgetTree.h"

// Works out what of a text can be measured, and how much room a widget gives it
class LTextFitsLibrary final
{
public: // Functions
    LTextFitsLibrary() = delete;

    /** The ways in which Words can read: one for each option of its choices. Values are left out, as only the game knows them */
    [[nodiscard]] static TArray<FString> GetSamples(FStringView Words);

    /** How wide the widget at Index of Tree is, in units of the screen; unset when it is as wide as its words, or as the screen of the player */
    [[nodiscard]] static TOptional<float> GetWidth(const FWidgetTree& Tree, int32 Index);
};
