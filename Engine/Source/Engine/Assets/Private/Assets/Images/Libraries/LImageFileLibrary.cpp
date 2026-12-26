#include "Assets/Images/Libraries/LImageFileLibrary.h"

#include "Assets/Images/Libraries/LImagesLibrary.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"

#include <stb_image.h>
#include <stb_image_write.h>

TResult<FImage> LImageFileLibrary::Load(FStringView FilePath)
{
    const TResult<TArray<uint8>> Bytes = LAssetFileLibrary::ReadBytes(FilePath);
    ENGINE_RETURN_IF_ERROR(Bytes);
    return Decode(Bytes.GetValue(), FilePath);
}

TResult<FImage> LImageFileLibrary::Decode(TArrayView<const uint8> Bytes, FStringView Name)
{
    int Width = 0;
    int Height = 0;
    int Channels = 0;
    stbi_uc* const Decoded = stbi_load_from_memory(Bytes.GetData(), Bytes.Num(), &Width, &Height, &Channels, 4);
    if (Decoded == nullptr)
    {
        return MakeError("Cannot load the image '{}': {}. Save it as a PNG or a JPEG.", Name, stbi_failure_reason());
    }
    if (LImagesLibrary::GetByteCount(Width, Height, LImagesLibrary::GetMipCount(Width, Height)) > INT32_MAX)
    {
        stbi_image_free(Decoded);
        return MakeError("The image '{}' is {}x{} pixels, too large to hold with its smaller sizes. Make it smaller.",
            Name, Width, Height);
    }
    FImage Image;
    Image.Width = Width;
    Image.Height = Height;
    Image.Pixels.Append(Decoded, Width * Height * 4);
    stbi_image_free(Decoded);
    return Image;
}

TResult<FGrayImage> LImageFileLibrary::LoadGray(FStringView FilePath)
{
    const TResult<TArray<uint8>> Bytes = LAssetFileLibrary::ReadBytes(FilePath);
    ENGINE_RETURN_IF_ERROR(Bytes);
    int Width = 0;
    int Height = 0;
    int Channels = 0;
    stbi_us* const Decoded = stbi_load_16_from_memory(Bytes->GetData(), Bytes->Num(), &Width, &Height, &Channels, 1);
    if (Decoded == nullptr)
    {
        return MakeError("Cannot load the image '{}': {}. Save it as a PNG.", FilePath, stbi_failure_reason());
    }
    if (static_cast<int64>(Width) * Height > INT32_MAX)
    {
        stbi_image_free(Decoded);
        return MakeError(
            "The image '{}' is {}x{} pixels, too large to hold. Make it smaller.", FilePath, Width, Height);
    }
    FGrayImage Image;
    Image.Width = Width;
    Image.Height = Height;
    Image.Pixels.Append(Decoded, Width * Height);
    stbi_image_free(Decoded);
    return Image;
}

TResult<TArray<uint8>> LImageFileLibrary::EncodePng(const FImage& Image)
{
    if (Image.Format != EImageFormat::Rgba8)
    {
        return MakeError("PNG files hold RGBA8 pixels, not {} blocks.", LImagesLibrary::GetFormatName(Image.Format));
    }
    if (Image.Width <= 0 || Image.Height <= 0 || Image.Pixels.Num() < Image.Width * Image.Height * 4)
    {
        return MakeError("The image has no pixels.");
    }

    // The encoder hands the file over in pieces
    TArray<uint8> Encoded;
    const int Written = stbi_write_png_to_func([](void* Context, void* Data, int Size)
    {
        static_cast<TArray<uint8>*>(Context)->Append(static_cast<const uint8*>(Data), Size);
    }, &Encoded, Image.Width, Image.Height, 4, Image.Pixels.GetData(), Image.Width * 4);
    if (Written == 0)
    {
        return MakeError("The image cannot be written as a PNG.");
    }
    return Encoded;
}

TResult<void> LImageFileLibrary::SavePng(FStringView FilePath, const FImage& Image)
{
    const TResult<TArray<uint8>> Encoded = EncodePng(Image);
    if (Encoded.IsError())
    {
        return MakeError("Cannot save '{}': {}", FilePath, Encoded.GetError().Message);
    }
    return LFileSystemLibrary::WriteBinaryFile(FilePath, *Encoded);
}
