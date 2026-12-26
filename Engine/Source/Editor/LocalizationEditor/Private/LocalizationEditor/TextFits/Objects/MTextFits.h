#pragma once

#include "Assets/Types/FAssetId.h"
#include "Authoring/Texts/Types/TextsTypes.h"
#include "Core/CoreMinimal.h"
#include "LocalizationEditor/TextFits/Types/FTextFit.h"
#include "LocalizationEditor/TextFits/Types/FWidgetScreenLook.h"
#include "UI/Types/FUIFont.h"

// Tells whether a translation fits in the widgets that show it, and whether the fonts of the game have its letters
class MTextFits final
{
public: // Functions
    /** For the project of InAssets, whose widgets are of InTypes; measures with the fonts of InUI. All of them must outlive it */
    MTextFits(const class MAssetRegistry& InAssets, const class MWidgetTypeRegistry& InTypes, class MUIContext& InUI);

    MTextFits(const MTextFits&) = delete;
    MTextFits& operator=(const MTextFits&) = delete;

    /** What came out for Words, a translation of Text; only what can be measured. While the interface is drawn */
    [[nodiscard]] TArray<FTextFit> Check(const FProjectText& Text, const FString& Words);

private: // Types
    /** A font and what it is called */
    struct FNamedFont final
    {
        /** The font */
        FUIFont Font;

        /** The name of its asset */
        FString Name;
    };

private: // Functions
    /** Forgets what it read when an asset changed since then */
    void Refresh();

    /** The screen of the .widget asset Id, read once */
    [[nodiscard]] const FWidgetScreenLook& FindScreen(FAssetId Id);

    /** The styles of the .style asset Id; none when it cannot be read */
    [[nodiscard]] FWidgetStyleSet ReadStyles(FAssetId Id) const;

    /** The fonts of all styles of the project, read once; the font of the tools when no style names one */
    [[nodiscard]] const TArray<FNamedFont>& GetGameFonts();

    /** The font that Style draws with; the one of the tools when it names none that can be read */
    [[nodiscard]] FNamedFont FindFont(const FWidgetStyle& Style) const;

    /** Adds Font to Fonts, once */
    static void AddFont(TArray<FNamedFont>& Fonts, const FNamedFont& Font);

    /** How wide the widest of Samples is with Style, against Width */
    [[nodiscard]] FTextFit Measure(const FWidgetStyle& Style, float Width, const TArray<FString>& Samples, bool bValues, FStringView Screen) const;

    /** Adds what is missing in Fonts for the letters of Samples */
    static void CheckLetters(const TArray<FNamedFont>& Fonts, const TArray<FString>& Samples, TArray<FTextFit>& OutFits);

private: // Variables
    /** The assets of the project */
    const MAssetRegistry& Assets;

    /** The widgets that modules add */
    const MWidgetTypeRegistry& Types;

    /** Has the fonts */
    MUIContext& UI;

    /** The screens by their asset */
    TMap<FAssetId, FWidgetScreenLook> Screens;

    /** The fonts of the game; empty until they are asked for */
    TArray<FNamedFont> GameFonts;

    /** The registry's change count that all of it is of */
    uint64 SeenChanges = 0;
};
