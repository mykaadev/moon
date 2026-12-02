#include "Rendering/Library/FImageFile.h"

#include <SDL3/SDL.h>

#include <cstring>

TResult<FImage> FImageFile::LoadPng(FStringView FilePath)
{
    const FString Path(FilePath);
    SDL_Surface* const Loaded = SDL_LoadPNG(Path.GetCStr());
    if (Loaded == nullptr)
    {
        return MakeError("Cannot load the image '{}': {}.", FilePath, SDL_GetError());
    }
    SDL_Surface* const Rgba = SDL_ConvertSurface(Loaded, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(Loaded);
    if (Rgba == nullptr)
    {
        return MakeError("Cannot read the pixels of '{}': {}.", FilePath, SDL_GetError());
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
