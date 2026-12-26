#include "UI/Libraries/LUIIconPicturesLibrary.h"

#include "Core/Misc/Libraries/LMemoryLibrary.h"

#include <SDL3/SDL_surface.h>

/** The side of the picture for a missing icon, and the lines of its frame, in pixels */
static constexpr int32 MissingSide = 64;
static constexpr int32 MissingFrom = 8;
static constexpr int32 MissingLine = 5;

TResult<FUIIconPicture> LUIIconPicturesLibrary::Read(TArrayView<const uint8> Bytes)
{
    SDL_Surface* const Loaded = SDL_LoadPNG_IO(SDL_IOFromConstMem(Bytes.GetData(), static_cast<size_t>(Bytes.Num())), true);
    if (Loaded == nullptr)
    {
        return MakeError("{}", SDL_GetError());
    }
    SDL_Surface* const Surface = SDL_ConvertSurface(Loaded, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(Loaded);
    if (Surface == nullptr)
    {
        return MakeError("{}", SDL_GetError());
    }
    FUIIconPicture Picture;
    Picture.Width = Surface->w;
    Picture.Height = Surface->h;
    for (int32 Row = 0; Row < Picture.Height; ++Row)
    {
        Picture.Pixels.Append(static_cast<const uint8*>(Surface->pixels) + static_cast<int64>(Row) * Surface->pitch, Picture.Width * 4);
    }
    SDL_DestroySurface(Surface);
    Picture.bColored = HasColors(Picture.Pixels);
    return Picture;
}

FUIIconPicture LUIIconPicturesLibrary::MakeMissing()
{
    FUIIconPicture Picture;
    Picture.Width = MissingSide;
    Picture.Height = MissingSide;
    for (int32 Y = 0; Y < MissingSide; ++Y)
    {
        for (int32 X = 0; X < MissingSide; ++X)
        {
            const int32 ToEdge = LMathLibrary::Min(LMathLibrary::Min(X, Y), MissingSide - 1 - LMathLibrary::Max(X, Y));
            const bool bLine = ToEdge >= MissingFrom && ToEdge < MissingFrom + MissingLine;
            const uint8 Pixel[] = {255, 255, 255, static_cast<uint8>(bLine ? 255 : 0)};
            Picture.Pixels.Append(Pixel, 4);
        }
    }
    return Picture;
}

TArray<uint8> LUIIconPicturesLibrary::Resize(const FUIIconPicture& Picture, int32 Width, int32 Height)
{
    const float StepX = static_cast<float>(Picture.Width) / static_cast<float>(Width);
    const float StepY = static_cast<float>(Picture.Height) / static_cast<float>(Height);

    // Each new pixel is the mean of the pixels under it, and of at least one pixel's room, so larger ones blend
    const float ReachX = LMathLibrary::Max(StepX, 1.0f) * 0.5f;
    const float ReachY = LMathLibrary::Max(StepY, 1.0f) * 0.5f;
    TArray<uint8> Result;
    Result.Reserve(Width * Height * 4);
    for (int32 Y = 0; Y < Height; ++Y)
    {
        const float Top = LMathLibrary::Max((static_cast<float>(Y) + 0.5f) * StepY - ReachY, 0.0f);
        const float Bottom = LMathLibrary::Min((static_cast<float>(Y) + 0.5f) * StepY + ReachY, static_cast<float>(Picture.Height));
        for (int32 X = 0; X < Width; ++X)
        {
            const float Left = LMathLibrary::Max((static_cast<float>(X) + 0.5f) * StepX - ReachX, 0.0f);
            const float Right = LMathLibrary::Min((static_cast<float>(X) + 0.5f) * StepX + ReachX, static_cast<float>(Picture.Width));

            // Colors count as much as they show, so that what is clear does not darken an edge
            float Color[3] = {};
            float Alpha = 0.0f;
            for (int32 FromY = static_cast<int32>(Top); FromY < Picture.Height && static_cast<float>(FromY) < Bottom; ++FromY)
            {
                const float High = LMathLibrary::Min(static_cast<float>(FromY + 1), Bottom) - LMathLibrary::Max(static_cast<float>(FromY), Top);
                for (int32 FromX = static_cast<int32>(Left); FromX < Picture.Width && static_cast<float>(FromX) < Right; ++FromX)
                {
                    const float Wide = LMathLibrary::Min(static_cast<float>(FromX + 1), Right) - LMathLibrary::Max(static_cast<float>(FromX), Left);
                    const uint8* const Pixel = Picture.Pixels.GetData() + (FromY * Picture.Width + FromX) * 4;
                    const float Shows = Wide * High * static_cast<float>(Pixel[3]);
                    Alpha += Shows;
                    for (int32 Channel = 0; Channel < 3; ++Channel)
                    {
                        Color[Channel] += Shows * static_cast<float>(Pixel[Channel]);
                    }
                }
            }
            for (const float Channel : Color)
            {
                Result.Add(Alpha > 0.0f ? static_cast<uint8>(LMathLibrary::Min(Channel / Alpha + 0.5f, 255.0f)) : 0);
            }
            const float Room = (Right - Left) * (Bottom - Top);
            Result.Add(static_cast<uint8>(LMathLibrary::Min(Alpha / Room + 0.5f, 255.0f)));
        }
    }
    return Result;
}

bool LUIIconPicturesLibrary::HasColors(const TArray<uint8>& Pixels)
{
    for (int32 Index = 0; Index < Pixels.Num(); Index += 4)
    {
        if (Pixels[Index + 3] > 0 && (Pixels[Index] != Pixels[Index + 1] || Pixels[Index] != Pixels[Index + 2]))
        {
            return true;
        }
    }
    return false;
}
