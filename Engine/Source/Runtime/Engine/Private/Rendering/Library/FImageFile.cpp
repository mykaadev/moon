#include "Rendering/Library/FImageFile.h"

#include "FileSystem/Library/FFileSystem.h"

#include <SDL3/SDL.h>
#include <stb_image.h>

#include <cstring>

TResult<FImage> FImageFile::LoadPng(FStringView FilePath)
{
    const FString Path(FilePath);
    return ToImage(SDL_LoadPNG(Path.GetCStr()), FilePath);
}

TResult<FImage> FImageFile::DecodePng(TArrayView<const uint8> Bytes, FStringView Name)
{
    SDL_IOStream* const Stream = SDL_IOFromConstMem(Bytes.GetData(), static_cast<size_t>(Bytes.Num()));
    if (Stream == nullptr)
    {
        return MakeError("Cannot read the image '{}': {}.", Name, SDL_GetError());
    }
    return ToImage(SDL_LoadPNG_IO(Stream, true), Name);
}

TResult<void> FImageFile::SavePng(FStringView FilePath, const FImage& Image)
{
    if (Image.Width <= 0 || Image.Height <= 0 || Image.Pixels.Num() != Image.Width * Image.Height * 4)
    {
        return MakeError("Cannot save '{}': the image has no pixels.", FilePath);
    }
    SDL_Surface* const Surface = SDL_CreateSurfaceFrom(Image.Width, Image.Height, SDL_PIXELFORMAT_RGBA32, const_cast<uint8*>(Image.Pixels.GetData()), Image.Width * 4);
    if (Surface == nullptr)
    {
        return MakeError("Cannot save '{}': {}.", FilePath, SDL_GetError());
    }
    const FString Path(FilePath);
    const bool bSaved = SDL_SavePNG(Surface, Path.GetCStr());
    SDL_DestroySurface(Surface);
    if (!bSaved)
    {
        return MakeError("Cannot save '{}': {}.", FilePath, SDL_GetError());
    }
    return {};
}

TResult<FImage> FImageFile::ToImage(SDL_Surface* Loaded, FStringView Name)
{
    if (Loaded == nullptr)
    {
        return MakeError("Cannot load the image '{}': {}.", Name, SDL_GetError());
    }
    SDL_Surface* const Rgba = SDL_ConvertSurface(Loaded, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(Loaded);
    if (Rgba == nullptr)
    {
        return MakeError("Cannot read the pixels of '{}': {}.", Name, SDL_GetError());
    }

    // Rows may be padded; the image keeps them packed
    FImage Image;
    Image.Width = Rgba->w;
    Image.Height = Rgba->h;
    Image.Pixels.SetNum(Image.Width * Image.Height * 4);
    for (int32 Row = 0; Row < Image.Height; ++Row)
    {
        std::memcpy(Image.Pixels.GetData() + Row * Image.Width * 4, static_cast<const uint8*>(Rgba->pixels) + Row * Rgba->pitch, static_cast<size_t>(Image.Width) * 4);
    }
    SDL_DestroySurface(Rgba);
    return Image;
}

TResult<FGrayImage> FImageFile::LoadGrayPng(FStringView FilePath)
{
    const TResult<TArray<uint8>> Bytes = FFileSystem::ReadBinaryFile(FilePath);
    if (Bytes.IsError())
    {
        return Bytes.GetError();
    }
    return DecodeGrayPng(Bytes.GetValue(), FilePath);
}

TResult<FGrayImage> FImageFile::DecodeGrayPng(TArrayView<const uint8> Bytes, FStringView Name)
{
    int Width = 0;
    int Height = 0;
    int Channels = 0;
    stbi_us* const Decoded = stbi_load_16_from_memory(Bytes.GetData(), Bytes.Num(), &Width, &Height, &Channels, 1);
    if (Decoded == nullptr)
    {
        return MakeError("Cannot load the image '{}': {}. Save it as a PNG.", Name, stbi_failure_reason());
    }
    FGrayImage Image;
    Image.Width = Width;
    Image.Height = Height;
    Image.Pixels.SetNum(Width * Height);
    std::memcpy(Image.Pixels.GetData(), Decoded, static_cast<size_t>(Width) * static_cast<size_t>(Height) * sizeof(uint16));
    stbi_image_free(Decoded);
    return Image;
}
