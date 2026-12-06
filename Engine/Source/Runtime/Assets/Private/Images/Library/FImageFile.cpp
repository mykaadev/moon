#include "Images/Library/FImageFile.h"

#include "FileSystem/Library/FFileSystem.h"
#include "Images/Library/FImages.h"

#include <stb_image.h>
#include <stb_image_write.h>

#include <cstring>

TResult<FImage> FImageFile::Load(FStringView FilePath)
{
    const TResult<TArray<uint8>> Bytes = FFileSystem::ReadBinaryFile(FilePath);
    if (Bytes.IsError())
    {
        return Bytes.GetError();
    }
    return Decode(Bytes.GetValue(), FilePath);
}

TResult<FImage> FImageFile::Decode(TArrayView<const uint8> Bytes, FStringView Name)
{
    int Width = 0;
    int Height = 0;
    int Channels = 0;
    stbi_uc* const Decoded = stbi_load_from_memory(Bytes.GetData(), Bytes.Num(), &Width, &Height, &Channels, 4);
    if (Decoded == nullptr)
    {
        return MakeError("Cannot load the image '{}': {}. Save it as a PNG or a JPEG.", Name, stbi_failure_reason());
    }
    if (FImages::GetByteCount(Width, Height, FImages::GetMipCount(Width, Height)) > INT32_MAX)
    {
        stbi_image_free(Decoded);
        return MakeError("The image '{}' is {}x{} pixels, too large to hold with its smaller sizes. Make it smaller.", Name, Width, Height);
    }
    FImage Image;
    Image.Width = Width;
    Image.Height = Height;
    Image.Pixels.SetNum(Width * Height * 4);
    std::memcpy(Image.Pixels.GetData(), Decoded, static_cast<size_t>(Image.Pixels.Num()));
    stbi_image_free(Decoded);
    return Image;
}

TResult<FGrayImage> FImageFile::LoadGray(FStringView FilePath)
{
    const TResult<TArray<uint8>> Bytes = FFileSystem::ReadBinaryFile(FilePath);
    if (Bytes.IsError())
    {
        return Bytes.GetError();
    }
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
        return MakeError("The image '{}' is {}x{} pixels, too large to hold. Make it smaller.", FilePath, Width, Height);
    }
    FGrayImage Image;
    Image.Width = Width;
    Image.Height = Height;
    Image.Pixels.SetNum(Width * Height);
    std::memcpy(Image.Pixels.GetData(), Decoded, static_cast<size_t>(Width) * static_cast<size_t>(Height) * sizeof(uint16));
    stbi_image_free(Decoded);
    return Image;
}

TResult<void> FImageFile::SavePng(FStringView FilePath, const FImage& Image)
{
    if (Image.Format != EImageFormat::Rgba8)
    {
        return MakeError("Cannot save '{}': PNG files hold RGBA8 pixels, not {} blocks.", FilePath, FImages::GetFormatName(Image.Format));
    }
    if (Image.Width <= 0 || Image.Height <= 0 || Image.Pixels.Num() < Image.Width * Image.Height * 4)
    {
        return MakeError("Cannot save '{}': the image has no pixels.", FilePath);
    }

    // The encoder hands the file over in pieces; they are written at once at the end
    TArray<uint8> Encoded;
    const int Written = stbi_write_png_to_func([](void* Context, void* Data, int Size)
    {
        TArray<uint8>& Into = *static_cast<TArray<uint8>*>(Context);
        const int32 Start = Into.Num();
        Into.SetNum(Start + Size);
        std::memcpy(Into.GetData() + Start, Data, static_cast<size_t>(Size));
    }, &Encoded, Image.Width, Image.Height, 4, Image.Pixels.GetData(), Image.Width * 4);
    if (Written == 0)
    {
        return MakeError("Cannot save '{}': the image cannot be encoded as a PNG.", FilePath);
    }
    return FFileSystem::WriteBinaryFile(FilePath, Encoded);
}
