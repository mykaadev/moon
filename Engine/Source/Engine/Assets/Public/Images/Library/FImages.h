#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FImage.h"

// Work on images in memory: the smaller sizes that a texture shows at a distance
//
//     FImage Rock = FImageFile::Load(Path).StealValue();
//     Rock.bSrgb = true;
//     const TResult<void> Made = FImages::MakeMips(Rock); // Rock.MipCount is now 11 for a 1024x512 image
class FImages final
{
public: // Functions
    FImages() = delete;

    /** How many sizes an image of Width by Height pixels has, halving down to 1x1 */
    [[nodiscard]] static int32 GetMipCount(int32 Width, int32 Height);

    /** How many bytes an image of Width by Height pixels holds with its first MipCount sizes, stored as Format; a block format gives even a 1x1 size a whole block */
    [[nodiscard]] static int64 GetByteCount(int32 Width, int32 Height, int32 MipCount, EImageFormat Format = EImageFormat::Rgba8);

    /** The name of Format, such as "BC7" */
    [[nodiscard]] static FStringView GetFormatName(EImageFormat Format);

    /**
     * Adds every smaller size of Image after its full size, each made from the one before: an
     * even side averages pixels in pairs, an odd side weighs three pixels by how much of each
     * lies under the smaller pixel, so edges are kept. An sRGB image is averaged in linear light,
     * so it keeps its brightness; alpha is averaged as stored. Sizes it held already are replaced.
     * Fails for an image that is not Rgba8
     */
    static TResult<void> MakeMips(FImage& Image);
};
