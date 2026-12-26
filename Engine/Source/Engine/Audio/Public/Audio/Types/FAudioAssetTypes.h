#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"

class MAssetTypeRegistry;

// The asset types the audio owns, named as asset files write them
struct FAudioAssetTypes final
{
public: // Functions
    FAudioAssetTypes() = delete;

    /** Registers sounds in AssetTypes */
    static void Register(MAssetTypeRegistry& AssetTypes);

public: // Variables
    /** A sound: .wav or .ogg */
    static constexpr FName Sound = FName("Sound");
};
