#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

class MAssetKinds;

// The kinds of asset that the game UI owns: their names, as .meta files write them
//
//     const TArray<FAssetEntry> Found = Registry.GetEntries(FGameUIAssetKinds::Font);
struct FGameUIAssetKinds final
{
public: // Functions
    FGameUIAssetKinds() = delete;

    /** Registers fonts, widgets and styles in Kinds */
    static void Register(MAssetKinds& Kinds);

public: // Variables
    /** A TrueType font: .ttf */
    static constexpr FName Font{"Font"};

    /** A screen of game UI, a tree of anchored widgets: .widget */
    static constexpr FName Widget{"Widget"};

    /** Named looks that widgets use, fonts and colors: .style */
    static constexpr FName Style{"Style"};
};
