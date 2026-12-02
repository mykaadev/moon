#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"

// What the editor loaded to picture assets: textures, sounds and waveforms, each found once.
// Only the FAssetThumbnails library reads and writes it
struct FAssetThumbnailData final
{
    /** Each texture asset, loaded for its picture */
    TMap<FAssetId, TSharedPtr<class MTexture>> Pictures{};

    /** Each sound asset, loaded to be heard and for its waveform */
    TMap<FAssetId, TSharedPtr<class MSound>> Sounds{};

    /** Each sound's waveform */
    TMap<FAssetId, TArray<float>> Waveforms{};
};
