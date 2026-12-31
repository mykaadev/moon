#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "UI/Types/UITypes.h"

// One sprite of a prefab's picture
struct FAssetPicturePart final
{
    /** The sprite's texture, as the UI draws it */
    uint64 PictureId = 0;

    /** Its top-left corner in the picture, from 0 to 1 across and down */
    FVector2 Min;

    /** Its bottom-right corner in the picture, from 0 to 1 across and down */
    FVector2 Max;

    /** The top-left corner of the part of its texture it shows, from 0 to 1 */
    FVector2 UvMin = FVector2(0.0f, 0.0f);

    /** The bottom-right corner of the part of its texture it shows, from 0 to 1 */
    FVector2 UvMax = FVector2(1.0f, 1.0f);

    /** Its tint */
    FColor Tint = FColor::White();
};

// A picture of what an asset is, as a tile or a picker draws it
struct FAssetThumbnailView final
{
    /** The type's color */
    FColor Color;

    /** The tint behind the picture */
    FColor Background;

    /** The type's icon, shown when there is no picture */
    FUIIcon Icon = EUIIcon::File;

    /** The picture: a texture's, or a flipbook's sheet; none for an asset that has none */
    uint64 PictureId = 0;

    /** True when the picture was drawn on Background, so the tile takes its tint */
    bool bPictureOnTint = false;

    /** True when the picture or a part keeps its pixels as sharp squares, as pixel art does */
    bool bSharpPixels = false;

    /** The size of what the picture shows, in pixels: the texture, or a flipbook's frame */
    FVector2 PictureSize;

    /** The top-left corner of the part of the picture shown, from 0 to 1 */
    FVector2 PictureUvMin = FVector2(0.0f, 0.0f);

    /** The bottom-right corner of the part of the picture shown, from 0 to 1 */
    FVector2 PictureUvMax = FVector2(1.0f, 1.0f);

    /** A texture or a mesh whose picture shows, such as the model of a character; none for a picture that is set above */
    FAssetId PictureOf;

    /** A sound's loudness along its length, each from 0 to 1 */
    TArray<float> Waveform;

    /** A prefab's sprites, laid out as the prefab places them */
    TArray<FAssetPicturePart> Parts;
};
