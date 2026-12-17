#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

class MAssetTypes;

// The asset types the audio owns, named as .meta files write them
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
