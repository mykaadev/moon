#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Editor/Thumbnails/Types/FAssetWaveform.h"

// What the editor loaded to picture assets: textures, sounds and waveforms, each found once
struct FAssetThumbnailData final
{
    /** Each texture asset, loaded for its picture */
    TMap<FAssetId, TSharedPtr<class ATextureAsset>> Pictures;

    /** Each sound asset, loaded to be heard and described */
    TMap<FAssetId, TSharedPtr<class ASoundAsset>> Sounds;

    /** Each sound's waveform */
    TMap<FAssetId, FAssetWaveform> Waveforms;
};
