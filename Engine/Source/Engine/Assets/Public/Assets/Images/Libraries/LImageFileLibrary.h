#pragma once

#include "Assets/Images/Types/FGrayImage.h"
#include "Assets/Images/Types/FImage.h"
#include "Core/CoreMinimal.h"

// Reads PNG and JPEG files into images and writes PNG files; safe on any thread
class LImageFileLibrary final
{
public: // Functions
    LImageFileLibrary() = delete;

    /** Decodes the PNG or JPEG file at FilePath into 8-bit RGBA; a 16-bit image keeps its top 8 bits */
    [[nodiscard]] static TResult<FImage> Load(FStringView FilePath);

    /** Decodes a PNG or JPEG file held in memory into 8-bit RGBA; Name names it in errors */
    [[nodiscard]] static TResult<FImage> Decode(TArrayView<const uint8> Bytes, FStringView Name);

    /** Decodes the PNG or JPEG at FilePath into 16-bit gray */
    [[nodiscard]] static TResult<FGrayImage> LoadGray(FStringView FilePath);

    /** The full size of Image as a PNG file in memory */
    [[nodiscard]] static TResult<TArray<uint8>> EncodePng(const FImage& Image);

    /** Writes the full size of Image to FilePath as a PNG, replacing it */
    static TResult<void> SavePng(FStringView FilePath, const FImage& Image);
};
