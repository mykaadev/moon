#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/FUIIconPicture.h"

// Reads the pictures of icons, and makes them the size that they are drawn at
class LUIIconPicturesLibrary final
{
public: // Functions
    LUIIconPicturesLibrary() = delete;

    /** The picture in the PNG file Bytes */
    [[nodiscard]] static TResult<FUIIconPicture> Read(TArrayView<const uint8> Bytes);

    /** The picture for an icon that cannot be found or read: an empty frame */
    [[nodiscard]] static FUIIconPicture MakeMissing();

    /** Picture's pixels when it is Width by Height, smooth at any size */
    [[nodiscard]] static TArray<uint8> Resize(const FUIIconPicture& Picture, int32 Width, int32 Height);

private: // Functions
    /** True when a pixel that shows has a color, rather than white, gray or black */
    [[nodiscard]] static bool HasColors(const TArray<uint8>& Pixels);
};
