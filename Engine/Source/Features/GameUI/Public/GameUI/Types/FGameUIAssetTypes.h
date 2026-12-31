#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"

class MAssetTypeRegistry;

// The names of the asset types the game UI owns, as asset files write them
struct FGameUIAssetTypes final
{
public: // Functions
    FGameUIAssetTypes() = delete;

    /** Registers fonts, widgets and styles in AssetTypes */
    static void Register(MAssetTypeRegistry& AssetTypes);

public: // Variables
    /** A TrueType font: .ttf */
    static constexpr FName Font = FName("Font");

    /** A screen of game UI, a tree of anchored widgets: .widget */
    static constexpr FName Widget = FName("Widget");

    /** Named looks that widgets use, fonts and colors: .style */
    static constexpr FName Style = FName("Style");
};
