#pragma once

#include "CoreMinimal.h"
#include "Rendering/Data/FGrayImage.h"
#include "Rendering/Data/FImage.h"

// Reads image files into FImage, and writes FImage as PNG files. Safe on any thread, so loading can decode on workers
class FImageFile final
{
public: // Functions
    FImageFile() = delete;

    /** Decodes the PNG file at FilePath */
    [[nodiscard]] static TResult<FImage> LoadPng(FStringView FilePath);

    /** Decodes a PNG file held in memory; Name names it in errors */
    [[nodiscard]] static TResult<FImage> DecodePng(TArrayView<const uint8> Bytes, FStringView Name);

    /** Decodes the PNG file at FilePath into gray with 16 bits a pixel, such as a height map; an 8-bit or color image is turned to gray and widened */
    [[nodiscard]] static TResult<FGrayImage> LoadGrayPng(FStringView FilePath);

    /** Decodes a PNG file held in memory into gray with 16 bits a pixel; Name names it in errors */
    [[nodiscard]] static TResult<FGrayImage> DecodeGrayPng(TArrayView<const uint8> Bytes, FStringView Name);
    /** Writes Image to FilePath as a PNG file, replacing what is there */
    static TResult<void> SavePng(FStringView FilePath, const FImage& Image);

private:
    /** The pixels of Loaded, which this releases; null when decoding failed */
    [[nodiscard]] static TResult<FImage> ToImage(struct SDL_Surface* Loaded, FStringView Name);
};
