#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FImage.h"

// Work on images in memory: the smaller sizes that a texture shows at a distance
//
//     FImage Rock = FImageFile::Load(Path).StealValue();
//     Rock.bSrgb = true;
//     const TResult<void> Made = FImages::MakeMips(Rock); // Rock.MipCount is now 11 for a 1024x512 image
//     FImages::MakeMips(Leaves, 0.5f); // a cut-out's leaves keep their share of kept pixels at every size
class FImages final
{
public: // Functions
    FImages() = delete;

    /** How many sizes an image of Width by Height pixels has, halving down to 1x1 */
    [[nodiscard]] static int32 GetMipCount(int32 Width, int32 Height);

    /** How many bytes an image of Width by Height pixels holds with its first MipCount sizes, stored as Format; a block
     *  format gives even a 1x1 size a whole block */
    [[nodiscard]] static int64 GetByteCount(
        int32 Width, int32 Height, int32 MipCount, EImageFormat Format = EImageFormat::Rgba8);

    /** The name of Format, such as "BC7" */
    [[nodiscard]] static FStringView GetFormatName(EImageFormat Format);

    /**
     * Adds every smaller size of Image after its full size, each made from the one before: an
     * even side averages pixels in pairs, an odd side weighs three pixels by how much of each
     * lies under the smaller pixel, so edges are kept. An sRGB image is averaged in linear light,
     * so it keeps its brightness; alpha is averaged as stored. With a Cutoff above 0, each smaller
     * size's alpha is then scaled so that as many of its pixels reach Cutoff, as a share, as in the
     * full size: a cut-out keeps its coverage at a distance instead of thinning away. Sizes it held
     * already are replaced. Fails for an image that is not Rgba8
     */
    static TResult<void> MakeMips(FImage& Image, float Cutoff = 0.0f);

    /** The Width by Height pixels of Image's full size from the pixel X, Y, the part outside Image left out. Fails for an
     *  image that is not Rgba8, and for an area that misses Image */
    [[nodiscard]] static TResult<FImage> Crop(const FImage& Image, int32 X, int32 Y, int32 Width, int32 Height);

private: // Types
    /** The tables that turn stored sRGB values into linear light and back */
    struct FSrgbTable;

private: // Functions
    /** Adds the size half of the Width by Height one at SourceStart in Image's pixels, averaged in linear light with
     *  Srgb or as stored without it */
    static void AddHalfSize(FImage& Image, int32 SourceStart, int32 Width, int32 Height, const FSrgbTable* Srgb);

    /** Fills the source pixels and their weights for each of NextSize pixels from a side of Size, three per pixel, and
     *  gives how many of them count */
    static int32 MakeTaps(int32 Size, int32 NextSize, TArray<int32>& OutFrom, TArray<float>& OutWeight);

    /** Scales the alpha of each of Image's smaller sizes so that the share of its pixels at or above Cutoff, from 0 to
     *  1, is the full size's */
    static void KeepCoverage(FImage& Image, float Cutoff);

    /** Fills Reaching with how many of the Pixels pixels at Data, four bytes each, have an alpha at or above each
     *  value */
    static void CountReaching(const uint8* Data, int32 Pixels, int32 (&Reaching)[256]);
};
