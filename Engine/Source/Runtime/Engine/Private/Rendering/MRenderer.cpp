#include "Rendering/MRenderer.h"

#include "Rendering/Data/FImage.h"
#include "Rendering/Library/FImageFile.h"

#include "FileSystem/Library/FFileSystem.h"
#include "Rendering/MTexture.h"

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

void MRenderer::SetVSync(bool bEnabled)
{
    if (!SDL_SetRenderVSync(SdlRenderer, bEnabled ? 1 : 0))
    {
        FLog::Warning(LogRendering, "Cannot turn vsync {}: {}.", bEnabled ? "on" : "off", SDL_GetError());
    }
}

MRenderer::MRenderer(SDL_Renderer& InSdlRenderer)
    : SdlRenderer(&InSdlRenderer)
{
}

MRenderer::~MRenderer()
{
    SDL_DestroyRenderer(SdlRenderer);
}

TResult<TUniquePtr<MTexture>> MRenderer::LoadTexture(FStringView FilePath)
{
    const TResult<FImage> Image = FImageFile::LoadPng(FilePath);
    if (Image.IsError())
    {
        return Image.GetError();
    }
    return CreateTexture(Image.GetValue(), FilePath);
}

TResult<TUniquePtr<MTexture>> MRenderer::CreateTexture(const FImage& Image, FStringView Name)
{
    SDL_Surface* const Surface = SDL_CreateSurfaceFrom(Image.Width, Image.Height, SDL_PIXELFORMAT_RGBA32, const_cast<uint8*>(Image.Pixels.GetData()), Image.Width * 4);
    if (Surface == nullptr)
    {
        return MakeError("Cannot use the pixels of '{}': {}.", Name, SDL_GetError());
    }
    SDL_Texture* const Created = SDL_CreateTextureFromSurface(SdlRenderer, Surface);
    SDL_DestroySurface(Surface);
    if (Created == nullptr)
    {
        return MakeError("Cannot create a texture from '{}': {}.", Name, SDL_GetError());
    }
    SDL_SetTextureBlendMode(Created, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(Created, SDL_SCALEMODE_LINEAR);
    return TUniquePtr<MTexture>(new MTexture(*Created, {static_cast<float>(Image.Width), static_cast<float>(Image.Height)}));
}

void MRenderer::SetClearColor(FColor Color)
{
    ClearColor = Color;
}

void MRenderer::SetCamera(const FCameraView& InCamera)
{
    Camera = InCamera;
}

FVector2 MRenderer::GetOutputSize() const
{
    if (SDL_RenderViewportSet(SdlRenderer))
    {
        SDL_Rect Viewport{};
        SDL_GetRenderViewport(SdlRenderer, &Viewport);
        return {static_cast<float>(Viewport.w), static_cast<float>(Viewport.h)};
    }
    int Width = 0;
    int Height = 0;
    SDL_GetCurrentRenderOutputSize(SdlRenderer, &Width, &Height);
    return {static_cast<float>(Width), static_cast<float>(Height)};
}

void MRenderer::FillRect(FVector2 Position, FVector2 Size, FColor Color)
{
    SDL_SetRenderDrawColor(SdlRenderer, Color.R, Color.G, Color.B, Color.A);
    const SDL_FRect Rect{Position.X, Position.Y, Size.X, Size.Y};
    ++DrawCalls;
    SDL_RenderFillRect(SdlRenderer, &Rect);
}

void MRenderer::DrawTexture(const MTexture& Texture, FVector2 Position, FVector2 Size, float RotationRadians, FColor Tint)
{
    DrawTexturePart(Texture, FVector2::Zero(), Texture.GetSize(), Position, Size, Tint, RotationRadians);
}

void MRenderer::DrawSprite(const MTexture& Texture, FVector2 Center, FVector2 WorldSize, float RotationRadians, FColor Tint, FVector2 RegionPosition, FVector2 RegionSize)
{
    const FVector2 ScreenCenter = Camera.PlaneToScreen(Center, GetOutputSize());
    const FVector2 ScreenSize = WorldSize * Camera.PixelsPerCentimeter;
    const bool bWhole = RegionSize.X <= 0.0f || RegionSize.Y <= 0.0f;
    DrawTexturePart(Texture, bWhole ? FVector2::Zero() : RegionPosition, bWhole ? Texture.GetSize() : RegionSize, ScreenCenter - ScreenSize * 0.5f, ScreenSize, Tint, RotationRadians);
}

void MRenderer::DrawWorldCircle(FVector2 Center, float Radius, FColor Color)
{
    constexpr int32 SegmentCount = 64;
    const FVector2 ViewportSize = GetOutputSize();

    TStaticArray<SDL_FPoint, SegmentCount + 1> Points;
    for (int32 Index = 0; Index <= SegmentCount; ++Index)
    {
        const float Angle = 2.0f * FMath::Pi * static_cast<float>(Index) / static_cast<float>(SegmentCount);
        const FVector2 Screen = Camera.PlaneToScreen(Center + FVector2::FromAngle(Angle) * Radius, ViewportSize);
        Points[Index] = SDL_FPoint{Screen.X, Screen.Y};
    }
    SDL_SetRenderDrawColor(SdlRenderer, Color.R, Color.G, Color.B, Color.A);
    ++DrawCalls;
    SDL_RenderLines(SdlRenderer, Points.GetData(), Points.Num());
}

void MRenderer::DrawWorldLine(FVector2 From, FVector2 To, FColor Color)
{
    const FVector2 ViewportSize = GetOutputSize();
    const FVector2 Start = Camera.PlaneToScreen(From, ViewportSize);
    const FVector2 End = Camera.PlaneToScreen(To, ViewportSize);
    SDL_SetRenderDrawColor(SdlRenderer, Color.R, Color.G, Color.B, Color.A);
    ++DrawCalls;
    SDL_RenderLine(SdlRenderer, Start.X, Start.Y, End.X, End.Y);
}

void MRenderer::DrawTriangles(const MTexture* Texture, TArrayView<const FRenderVertex> Vertices, TArrayView<const int32> Indices)
{
    TArray<SDL_Vertex> Points;
    Points.Reserve(Vertices.Num());
    for (const FRenderVertex& Vertex : Vertices)
    {
        Points.Add(SDL_Vertex{
            .position = SDL_FPoint{Vertex.Position.X, Vertex.Position.Y},
            .color = SDL_FColor{Vertex.Color.R / 255.0f, Vertex.Color.G / 255.0f, Vertex.Color.B / 255.0f, Vertex.Color.A / 255.0f},
            .tex_coord = SDL_FPoint{Vertex.TextureCoordinate.X, Vertex.TextureCoordinate.Y},
        });
    }
    if (Texture != nullptr)
    {
        SDL_SetTextureColorMod(Texture->SdlTexture, 255, 255, 255);
        SDL_SetTextureAlphaMod(Texture->SdlTexture, 255);
    }
    ++DrawCalls;
    SDL_RenderGeometry(SdlRenderer, Texture != nullptr ? Texture->SdlTexture : nullptr, Points.GetData(), Points.Num(), Indices.GetData(), Indices.Num());
}

void MRenderer::DrawLine(FVector2 From, FVector2 To, FColor Color, float Thickness)
{
    if (Thickness <= 1.0f)
    {
        SDL_SetRenderDrawColor(SdlRenderer, Color.R, Color.G, Color.B, Color.A);
        SDL_RenderLine(SdlRenderer, From.X, From.Y, To.X, To.Y);
        return;
    }

    // A thick line is a thin rectangle along it
    const FVector2 Along = To - From;
    const float Length = Along.Length();
    if (Length <= 0.0f)
    {
        return;
    }
    const FVector2 Side = FVector2{-Along.Y, Along.X} * (Thickness * 0.5f / Length);
    const FRenderVertex Corners[] = {{From + Side, Color}, {To + Side, Color}, {To - Side, Color}, {From - Side, Color}};
    static constexpr int32 Indices[] = {0, 1, 2, 0, 2, 3};
    DrawTriangles(nullptr, Corners, Indices);
}

void MRenderer::BeginFrame()
{
    DrawCalls = 0;
    SDL_SetRenderScale(SdlRenderer, 1.0f, 1.0f);
    SDL_SetRenderDrawColor(SdlRenderer, ClearColor.R, ClearColor.G, ClearColor.B, ClearColor.A);
    SDL_RenderClear(SdlRenderer);
}

TResult<TUniquePtr<MTexture>> MRenderer::CreateRenderTarget(FVector2 Size)
{
    const int Width = FMath::Max(static_cast<int>(Size.X), 1);
    const int Height = FMath::Max(static_cast<int>(Size.Y), 1);
    SDL_Texture* const Created = SDL_CreateTexture(SdlRenderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, Width, Height);
    if (Created == nullptr)
    {
        return MakeError("Cannot create a {}x{} render target: {}.", Width, Height, SDL_GetError());
    }
    SDL_SetTextureScaleMode(Created, SDL_SCALEMODE_LINEAR);
    return TUniquePtr<MTexture>(new MTexture(*Created, {static_cast<float>(Width), static_cast<float>(Height)}));
}

void MRenderer::SetRenderTarget(MTexture* Target)
{
    SDL_SetRenderTarget(SdlRenderer, Target != nullptr ? Target->SdlTexture : nullptr);
}

void MRenderer::Clear(FColor Color)
{
    SDL_SetRenderDrawColor(SdlRenderer, Color.R, Color.G, Color.B, Color.A);
    SDL_RenderClear(SdlRenderer);
}

void MRenderer::SetViewport(FVector2 Position, FVector2 Size)
{
    const SDL_Rect Viewport{static_cast<int>(Position.X), static_cast<int>(Position.Y), FMath::Max(static_cast<int>(Size.X), 1), FMath::Max(static_cast<int>(Size.Y), 1)};
    SDL_SetRenderViewport(SdlRenderer, &Viewport);
}

void MRenderer::ResetViewport()
{
    SDL_SetRenderViewport(SdlRenderer, nullptr);
}

void MRenderer::EndFrame()
{
    ENGINE_TRACE_COUNTER("Render.DrawCalls", DrawCalls);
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

void MRenderer::DrawTexturePart(const MTexture& Texture, FVector2 SourcePosition, FVector2 SourceSize, FVector2 TargetPosition, FVector2 TargetSize, FColor Tint, float RotationRadians)
{
    SDL_SetTextureColorMod(Texture.SdlTexture, Tint.R, Tint.G, Tint.B);
    SDL_SetTextureAlphaMod(Texture.SdlTexture, Tint.A);

    const SDL_FRect Source{SourcePosition.X, SourcePosition.Y, SourceSize.X, SourceSize.Y};
    const SDL_FRect Target{TargetPosition.X, TargetPosition.Y, TargetSize.X, TargetSize.Y};
    if (RotationRadians == 0.0f)
    {
        SDL_RenderTexture(SdlRenderer, Texture.SdlTexture, &Source, &Target);
        return;
    }

    // The platform turns clockwise in degrees; the engine turns counterclockwise in radians
    const double ClockwiseDegrees = -static_cast<double>(FMath::RadiansToDegrees(RotationRadians));
    SDL_RenderTextureRotated(SdlRenderer, Texture.SdlTexture, &Source, &Target, ClockwiseDegrees, nullptr, SDL_FLIP_NONE);
}
