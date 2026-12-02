#pragma once

#include "Common/CommonTypes.h"
#include "CoreMinimal.h"

// Draws a picture of what an asset is, as FAssetThumbnails describes it: the picture fitted on
// the kind's tint, a prefab's sprites, a sound's waveform, or the kind's icon
class SAssetThumbnail final
{
public: // Functions
    SAssetThumbnail() = delete;

    /** Draws Thumbnail on Canvas in the box from Min to Max, its corners rounded by Rounding pixels */
    static void Draw(const class SUICanvas& Canvas, const FAssetThumbnailView& Thumbnail, FVector2 Min, FVector2 Max, float Rounding);
};
