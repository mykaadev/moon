#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"

class MAssetTypeRegistry;

// The names of the asset types the localization owns, as asset files write them
struct FLocalizationAssetTypes final
{
public: // Functions
    FLocalizationAssetTypes() = delete;

    /** Registers languages in AssetTypes */
    static void Register(MAssetTypeRegistry& AssetTypes);

public: // Variables
    /** The texts of the game in one language: .language */
    static constexpr FName Language = FName("Language");
};
