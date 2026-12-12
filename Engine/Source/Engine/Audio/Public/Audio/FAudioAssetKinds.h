#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

class MAssetKinds;

// The kinds of asset that the audio owns: their names, as .meta files write them
//
//     const TArray<FAssetEntry> Found = Registry.GetEntries(FAudioAssetKinds::Sound);
struct FAudioAssetKinds final
{
public: // Functions
    FAudioAssetKinds() = delete;

    /** Registers sounds in Kinds */
    static void Register(MAssetKinds& Kinds);

public: // Variables
    /** A sound: .wav or .ogg */
    static constexpr FName Sound{"Sound"};
};
