#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

class MAssetTypes;

// The types of asset that the game UI owns: their names, as .meta files write them
//
//     const TArray<FAssetEntry> Found = Registry.GetEntries(FGameUIAssetTypes::Font);
struct FGameUIAssetTypes final
{
public: // Functions
    FGameUIAssetTypes() = delete;

    /** Registers fonts, widgets and styles in AssetTypes */
    static void Register(MAssetTypes& AssetTypes);

public: // Variables
    /** A TrueType font: .ttf */
    static constexpr FName Font = FName("Font");

    /** A screen of game UI, a tree of anchored widgets: .widget */
    static constexpr FName Widget = FName("Widget");

    /** Named looks that widgets use, fonts and colors: .style */
    static constexpr FName Style = FName("Style");
};
