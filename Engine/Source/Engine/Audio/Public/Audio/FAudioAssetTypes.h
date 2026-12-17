#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

class MAssetTypes;

// The types of asset that the audio owns: their names, as .meta files write them
//
//     const TArray<FAssetEntry> Found = Registry.GetEntries(FAudioAssetTypes::Sound);
struct FAudioAssetTypes final
{
public: // Functions
    FAudioAssetTypes() = delete;

    /** Registers sounds in AssetTypes */
    static void Register(MAssetTypes& AssetTypes);

public: // Variables
    /** A sound: .wav or .ogg */
    static constexpr FName Sound = FName("Sound");
};
