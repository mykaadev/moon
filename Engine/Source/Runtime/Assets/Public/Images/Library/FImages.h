#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FImage.h"

// Work on images in memory: the smaller sizes that a texture shows at a distance
//
//     FImage Rock = FImageFile::Load(Path).StealValue();
//     Rock.bSrgb = true;
//     FImages::MakeMips(Rock); // Rock.MipCount is now 11 for a 1024x512 image
class FImages final
{
public: // Functions
    FImages() = delete;

    /** How many sizes an image of Width by Height pixels has, halving down to 1x1 */
    [[nodiscard]] static int32 GetMipCount(int32 Width, int32 Height);

    /** How many bytes an image of Width by Height pixels holds with its first MipCount sizes */
    [[nodiscard]] static int64 GetByteCount(int32 Width, int32 Height, int32 MipCount);

    /**
     * Adds every smaller size of Image after its full size, each made from the one before: an
     * even side averages pixels in pairs, an odd side weighs three pixels by how much of each
     * lies under the smaller pixel, so edges are kept. An sRGB image is averaged in linear light,
     * so it keeps its brightness; alpha is averaged as stored. Sizes it held already are replaced
     */
    static void MakeMips(FImage& Image);
};
