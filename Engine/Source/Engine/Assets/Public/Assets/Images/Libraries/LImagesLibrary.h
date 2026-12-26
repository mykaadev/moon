#pragma once

#include "Assets/Images/Types/FImage.h"
#include "Core/CoreMinimal.h"

// Work on images in memory: the smaller sizes that a texture shows at a distance
class LImagesLibrary final
{
public: // Functions
    LImagesLibrary() = delete;

    /** How many sizes an image of Width by Height pixels has, halving down to 1x1 */
    [[nodiscard]] static int32 GetMipCount(int32 Width, int32 Height);

    /** How many bytes an image holds with its first MipCount sizes */
    [[nodiscard]] static int64 GetByteCount(
        int32 Width, int32 Height, int32 MipCount, EImageFormat Format = EImageFormat::Rgba8);

    /** The name of Format, such as "BC7" */
    [[nodiscard]] static FStringView GetFormatName(EImageFormat Format);

    /** Adds every smaller size of Image; Cutoff above 0 keeps cut-out coverage */
    static TResult<void> MakeMips(FImage& Image, float Cutoff = 0.0f);

    /** The Width by Height pixels of Image's full size from X, Y */
    [[nodiscard]] static TResult<FImage> Crop(const FImage& Image, int32 X, int32 Y, int32 Width, int32 Height);

    /** Image's full size made smaller, so that its longer side has at most MaxSide pixels; a smaller one stays as it is */
    [[nodiscard]] static TResult<FImage> Shrink(const FImage& Image, int32 MaxSide);

private: // Types
    /** The tables that turn stored sRGB values into linear light and back */
    struct FSrgbTable;

private: // Functions
    /** Adds the half size of the Width by Height one at SourceStart */
    static void AddHalfSize(FImage& Image, int32 SourceStart, int32 Width, int32 Height, const FSrgbTable* Srgb);

    /** Fills the source pixels and weights for each of NextSize pixels; returns how many count */
    static int32 MakeTaps(int32 Size, int32 NextSize, TArray<int32>& OutFrom, TArray<float>& OutWeight);

    /** Scales the alpha of each smaller size to match the full size's coverage */
    static void KeepCoverage(FImage& Image, float Cutoff);

    /** Fills Reaching with how many pixels have an alpha at or above each value */
    static void CountReaching(const uint8* Data, int32 Pixels, int32 (&Reaching)[256]);
};
