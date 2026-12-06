#include "Platform/MWindow.h"

#include <SDL3/SDL.h>

TResult<TUniquePtr<MWindow>> MWindow::Create(const FString& Title, int32 Width, int32 Height, uint64 Flags)
{
    const SDL_WindowFlags WindowFlags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | Flags;
    SDL_Window* const Handle = SDL_CreateWindow(Title.GetCStr(), Width, Height, WindowFlags);
    if (Handle == nullptr)
    {
        return MakeError("Cannot create the window: {}.", SDL_GetError());
    }
    return TUniquePtr<MWindow>(new MWindow(Handle));
}

MWindow::MWindow(SDL_Window* InHandle)
    : Handle(InHandle)
{
}

MWindow::~MWindow()
{
    SDL_DestroyWindow(Handle);
}

FVector2 MWindow::GetSizeInPixels() const
{
    int Width = 0;
    int Height = 0;
    SDL_GetWindowSizeInPixels(Handle, &Width, &Height);
    return {static_cast<float>(Width), static_cast<float>(Height)};
}

bool MWindow::IsMinimized() const
{
    return (SDL_GetWindowFlags(Handle) & SDL_WINDOW_MINIMIZED) != 0;
}
