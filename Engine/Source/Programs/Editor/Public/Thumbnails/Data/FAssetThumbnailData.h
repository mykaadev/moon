#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Thumbnails/Data/FAssetWaveform.h"

// What the editor loaded to picture assets: textures, sounds and waveforms, each found once
struct FAssetThumbnailData final
{
    /** Each texture asset, loaded for its picture */
    TMap<FAssetId, TSharedPtr<class MTexture>> Pictures;

    /** Each sound asset, loaded to be heard and described */
    TMap<FAssetId, TSharedPtr<class MSound>> Sounds;

    /** Each sound's waveform */
    TMap<FAssetId, FAssetWaveform> Waveforms;
};
