#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Thumbnails/Types/ThumbnailsTypes.h"

// Draws a picture of an asset: the fitted picture, sprites, a waveform, or the type's icon
class WAssetThumbnailWidget final
{
public: // Functions
    WAssetThumbnailWidget() = delete;

    /** Draws Thumbnail on Canvas in the box from Min to Max, its corners rounded by Rounding pixels */
    static void Draw(const class WUICanvasWidget& Canvas, const FAssetThumbnailView& Thumbnail, FVector2 Min, FVector2 Max, float Rounding);
};
