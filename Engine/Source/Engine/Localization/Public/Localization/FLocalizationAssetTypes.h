#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

class MAssetTypes;

// The names of the asset types the localization owns, as asset files write them
struct FLocalizationAssetTypes final
{
public: // Functions
    FLocalizationAssetTypes() = delete;

    /** Registers languages in AssetTypes */
    static void Register(MAssetTypes& AssetTypes);

public: // Variables
    /** The texts of the game in one language: .language */
    static constexpr FName Language = FName("Language");
};
