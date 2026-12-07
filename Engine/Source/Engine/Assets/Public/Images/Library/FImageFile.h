#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FGrayImage.h"
#include "Images/Data/FImage.h"

// Reads PNG and JPEG files into images, and writes images as PNG files. Safe on any thread, so
// loading can decode on workers
//
//     TResult<FImage> Rock = FImageFile::Load("Content/Rock.png");
//     TResult<FGrayImage> Heights = FImageFile::LoadGray("Content/Terrain.png");
class FImageFile final
{
public: // Functions
    FImageFile() = delete;

    /** Decodes the PNG or JPEG file at FilePath into 8-bit RGBA; a 16-bit image keeps its top 8 bits */
    [[nodiscard]] static TResult<FImage> Load(FStringView FilePath);

    /** Decodes a PNG or JPEG file held in memory into 8-bit RGBA; Name names it in errors */
    [[nodiscard]] static TResult<FImage> Decode(TArrayView<const uint8> Bytes, FStringView Name);

    /** Decodes the PNG or JPEG file at FilePath into gray with 16 bits a pixel, such as a height map; an 8-bit or color
     *  image is turned to gray and widened */
    [[nodiscard]] static TResult<FGrayImage> LoadGray(FStringView FilePath);

    /** Writes the full size of Image to FilePath as a PNG file, replacing what is there; fails for an image that is not
     *  Rgba8 */
    static TResult<void> SavePng(FStringView FilePath, const FImage& Image);
};
