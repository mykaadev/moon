#include "Rendering/Renderer.h"

#include <SDL3/SDL.h>

static constexpr FLogCategory LogRendering{"Rendering"};

TResult<TUniquePtr<MRenderer>> MRenderer::Create(SDL_Window& Window, bool bVSync)
{
    SDL_Renderer* const CreatedRenderer = SDL_CreateRenderer(&Window, nullptr);
    if (CreatedRenderer == nullptr)
    {
        return MakeError("Cannot create the renderer: {}.", SDL_GetError());
    }

    // From here on the renderer owns the platform renderer and destroys it
    TUniquePtr<MRenderer> Renderer(new MRenderer(*CreatedRenderer));

    if (bVSync && !SDL_SetRenderVSync(CreatedRenderer, 1))
    {
        FLog::Warning(LogRendering, "Cannot turn on vsync: {}.", SDL_GetError());
    }
    SDL_SetRenderDrawBlendMode(CreatedRenderer, SDL_BLENDMODE_BLEND);

    const char* const RendererName = SDL_GetRendererName(CreatedRenderer);
    FLog::Info(LogRendering, "Using the SDL '{}' renderer.", RendererName != nullptr ? RendererName : "unknown");

    return Renderer;
}

MRenderer::MRenderer(SDL_Renderer& InSdlRenderer)
    : SdlRenderer(&InSdlRenderer)
{
}

MRenderer::~MRenderer()
{
    SDL_DestroyRenderer(SdlRenderer);
}

void MRenderer::SetClearColor(FColor Color)
{
    ClearColor = Color;
}

void MRenderer::FillRect(FVector2 Position, FVector2 Size, FColor Color)
{
    SDL_SetRenderDrawColor(SdlRenderer, Color.R, Color.G, Color.B, Color.A);
    const SDL_FRect Rect{Position.X, Position.Y, Size.X, Size.Y};
    SDL_RenderFillRect(SdlRenderer, &Rect);
}

FVector2 MRenderer::GetOutputSize() const
{
    int Width = 0;
    int Height = 0;
    SDL_GetCurrentRenderOutputSize(SdlRenderer, &Width, &Height);
    return {static_cast<float>(Width), static_cast<float>(Height)};
}

void MRenderer::BeginFrame()
{
    SDL_SetRenderScale(SdlRenderer, 1.0f, 1.0f);
    SDL_SetRenderDrawColor(SdlRenderer, ClearColor.R, ClearColor.G, ClearColor.B, ClearColor.A);
    SDL_RenderClear(SdlRenderer);
}

void MRenderer::EndFrame()
{
    SDL_RenderPresent(SdlRenderer);
}

TResult<void> MRenderer::SaveScreenshot(FStringView FilePath)
{
    SDL_Surface* const Pixels = SDL_RenderReadPixels(SdlRenderer, nullptr);
    if (Pixels == nullptr)
    {
        return MakeError("Cannot read the frame: {}.", SDL_GetError());
    }

    const FString Path(FilePath);
    const bool bSaved = SDL_SavePNG(Pixels, Path.GetCStr());
    SDL_DestroySurface(Pixels);
    if (!bSaved)
    {
        return MakeError("Cannot save '{}': {}.", FilePath, SDL_GetError());
    }
    return {};
}
