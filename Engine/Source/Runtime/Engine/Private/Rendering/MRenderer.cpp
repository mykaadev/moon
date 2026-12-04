#include "Rendering/MRenderer.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Data/FImage.h"
#include "Rendering/Library/FImageFile.h"
#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/MVulkanSwapchain.h"

#include <SDL3/SDL.h>
#include <imgui_impl_vulkan.h>

// Video drivers with no screen to show on, as in tests
static constexpr FStringView HeadlessDrivers[] = {"offscreen", "dummy"};

uint64 MRenderer::GetWindowFlags()
{
    const char* const Driver = SDL_GetCurrentVideoDriver();
    for (const FStringView Headless : HeadlessDrivers)
    {
        if (Driver != nullptr && FStringView(Driver) == Headless)
        {
            return 0;
        }
    }
    return SDL_WINDOW_VULKAN;
}

TResult<TUniquePtr<MRenderer>> MRenderer::Create(SDL_Window& Window, bool bVSync, bool bValidation)
{
    TUniquePtr<MRenderer> Renderer(new MRenderer(Window));
    const bool bShows = (SDL_GetWindowFlags(&Window) & SDL_WINDOW_VULKAN) != 0;
    TResult<TUniquePtr<MVulkanDevice>> Device = MVulkanDevice::Create(bShows ? &Window : nullptr, bValidation);
    if (Device.IsError())
    {
        return Device.GetError();
    }
    Renderer->Device = Device.StealValue();
    if (bShows)
    {
        Renderer->Swapchain = MakeUnique<MVulkanSwapchain>(*Renderer->Device);
        Renderer->Swapchain->SetVSync(bVSync);
    }
    TResult<TUniquePtr<MVulkanFrames>> Frames = MVulkanFrames::Create(*Renderer->Device, Renderer->Swapchain.Get());
    if (Frames.IsError())
    {
        return Frames.GetError();
    }
    Renderer->Frames = Frames.StealValue();

    // The first texture is plain white: the texture of shapes
    FImage WhitePixel;
    WhitePixel.Width = 1;
    WhitePixel.Height = 1;
    WhitePixel.Pixels = {255, 255, 255, 255};
    TResult<TUniquePtr<MTexture>> White = Renderer->CreateTexture(WhitePixel, "White");
    if (White.IsError())
    {
        return White.GetError();
    }
    Renderer->White = White.StealValue();
    return Renderer;
}

MRenderer::MRenderer(SDL_Window& InWindow)
    : Window(&InWindow), DrawList(MakeUnique<FDrawList>())
{
}

MRenderer::~MRenderer()
{
    Frames.Reset();
    Swapchain.Reset();
    White.Reset();
    Device.Reset();
}

void MRenderer::SetVSync(bool bEnabled)
{
    if (Swapchain.IsValid())
    {
        Swapchain->SetVSync(bEnabled);
    }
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
    if (Image.Width <= 0 || Image.Height <= 0 || Image.Pixels.Num() != Image.Width * Image.Height * 4)
    {
        return MakeError("The pixels of '{}' do not make a {}x{} image.", Name, Image.Width, Image.Height);
    }
    TResult<TUniquePtr<FVulkanImage>> Created = Device->CreateImage(static_cast<uint32>(Image.Width), static_cast<uint32>(Image.Height), MVulkanFrames::ColorFormat, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, Name);
    if (Created.IsError())
    {
        return Created.GetError();
    }
    TUniquePtr<FVulkanImage> GpuImage = Created.StealValue();
    if (const TResult<void> Uploaded = Device->UploadPixels(*GpuImage, Image.Pixels); Uploaded.IsError())
    {
        Device->ReleaseLater(MoveTemp(GpuImage));
        return MakeError("Cannot upload '{}': {}", Name, Uploaded.GetError().Message);
    }
    Device->AddTexture(*GpuImage);
    return TUniquePtr<MTexture>(new MTexture(*Device, MoveTemp(GpuImage), {static_cast<float>(Image.Width), static_cast<float>(Image.Height)}));
}

TResult<TUniquePtr<MTexture>> MRenderer::CreateRenderTarget(FVector2 Size)
{
    const uint32 Width = static_cast<uint32>(FMath::Max(static_cast<int32>(Size.X), 1));
    const uint32 Height = static_cast<uint32>(FMath::Max(static_cast<int32>(Size.Y), 1));
    TResult<TUniquePtr<FVulkanImage>> Created = Device->CreateImage(Width, Height, MVulkanFrames::ColorFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, "Render target");
    if (Created.IsError())
    {
        return Created.GetError();
    }
    TUniquePtr<FVulkanImage> GpuImage = Created.StealValue();

    // Readable from the start, so the UI can show it before anything is drawn into it
    FVulkanImage& Image = *GpuImage;
    if (const TResult<void> Prepared = Device->SubmitNow([&Image](VkCommandBuffer Commands) { MVulkanDevice::TransitionImage(Commands, Image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL); }); Prepared.IsError())
    {
        Device->ReleaseLater(MoveTemp(GpuImage));
        return Prepared.GetError();
    }
    Device->AddTexture(Image);
    return TUniquePtr<MTexture>(new MTexture(*Device, MoveTemp(GpuImage), {static_cast<float>(Width), static_cast<float>(Height)}));
}

void MRenderer::SetRenderTarget(MTexture* InTarget)
{
    Target = InTarget;
    OpenPass({});
}

void MRenderer::Clear(FColor Color)
{
    OpenPass(Color);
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
    FVector2 Position;
    FVector2 Size;
    GetViewport(Position, Size);
    return Size;
}

void MRenderer::FillRect(FVector2 Position, FVector2 Size, FColor Color)
{
    const FVector2 Corners[4] = {Position, {Position.X + Size.X, Position.Y}, Position + Size, {Position.X, Position.Y + Size.Y}};
    static constexpr FVector2 Coordinates[4] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
    AddQuad(Corners, Coordinates, Color, 0);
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
    static constexpr int32 SegmentCount = 64;
    const FVector2 OutputSize = GetOutputSize();
    FVector2 Previous = Camera.PlaneToScreen(Center + FVector2::FromAngle(0.0f) * Radius, OutputSize);
    for (int32 Index = 1; Index <= SegmentCount; ++Index)
    {
        const float Angle = 2.0f * FMath::Pi * static_cast<float>(Index) / static_cast<float>(SegmentCount);
        const FVector2 Next = Camera.PlaneToScreen(Center + FVector2::FromAngle(Angle) * Radius, OutputSize);
        DrawLine(Previous, Next, Color);
        Previous = Next;
    }
}

void MRenderer::DrawWorldLine(FVector2 From, FVector2 To, FColor Color)
{
    const FVector2 OutputSize = GetOutputSize();
    DrawLine(Camera.PlaneToScreen(From, OutputSize), Camera.PlaneToScreen(To, OutputSize), Color);
}

void MRenderer::DrawTriangles(const MTexture* Texture, TArrayView<const FRenderVertex> Vertices, TArrayView<const int32> Indices)
{
    const uint32 TextureIndex = Texture != nullptr ? Texture->Image->TextureIndex : 0;
    FDrawBatch& Batch = GetBatch();
    const uint32 First = static_cast<uint32>(DrawList->Vertices.Num());
    for (const FRenderVertex& Vertex : Vertices)
    {
        DrawList->Vertices.Add(FDrawVertex{.Position = Vertex.Position, .TextureCoordinate = Vertex.TextureCoordinate, .Color = Vertex.Color, .Texture = TextureIndex});
    }
    for (const int32 Index : Indices)
    {
        DrawList->Indices.Add(First + static_cast<uint32>(Index));
    }
    Batch.IndexCount += static_cast<uint32>(Indices.Num());
}

void MRenderer::DrawLine(FVector2 From, FVector2 To, FColor Color, float Thickness)
{
    // A line is a thin rectangle along it, at least a pixel wide
    const FVector2 Along = To - From;
    const float Length = Along.Length();
    if (Length <= 0.0f)
    {
        return;
    }
    const FVector2 Side = FVector2{-Along.Y, Along.X} * (FMath::Max(Thickness, 1.0f) * 0.5f / Length);
    const FVector2 Corners[4] = {From + Side, To + Side, To - Side, From - Side};
    static constexpr FVector2 Coordinates[4] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
    AddQuad(Corners, Coordinates, Color, 0);
}

void MRenderer::BeginFrame()
{
    int Width = 0;
    int Height = 0;
    SDL_GetWindowSizeInPixels(Window, &Width, &Height);
    Frames->BeginFrame({static_cast<uint32>(FMath::Max(Width, 1)), static_cast<uint32>(FMath::Max(Height, 1))});
    DrawList->Vertices.Clear();
    DrawList->Indices.Clear();
    DrawList->Passes.Clear();
    Target = nullptr;
    ViewportPosition.Reset();
    UI = nullptr;
    bSubmitted = false;
    OpenPass(ClearColor);
}

void MRenderer::RenderUI(ImDrawData* InUI)
{
    UI = InUI;
}

void MRenderer::EndFrame()
{
    if (!bSubmitted)
    {
        Submit(false);
    }
    Frames->Present();
    ENGINE_TRACE_COUNTER("Render.DrawCalls", DrawCalls);
}

TResult<void> MRenderer::SaveScreenshot(FStringView FilePath)
{
    if (bSubmitted)
    {
        return MakeError("The frame was already sent to the GPU.");
    }
    Submit(true);
    const TResult<FImage> Image = Frames->ReadBack();
    if (Image.IsError())
    {
        return Image.GetError();
    }
    const FImage& Pixels = Image.GetValue();
    SDL_Surface* const Surface = SDL_CreateSurfaceFrom(Pixels.Width, Pixels.Height, SDL_PIXELFORMAT_RGBA32, const_cast<uint8*>(Pixels.Pixels.GetData()), Pixels.Width * 4);
    if (Surface == nullptr)
    {
        return MakeError("Cannot read the frame: {}.", SDL_GetError());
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

TResult<void> MRenderer::StartUI()
{
    return Frames->StartUI();
}

void MRenderer::StopUI()
{
    Frames->StopUI();
}

void MRenderer::NewUIFrame()
{
    ImGui_ImplVulkan_NewFrame();
}

void MRenderer::SetViewport(FVector2 Position, FVector2 Size)
{
    ViewportPosition = Position;
    ViewportSize = {FMath::Max(Size.X, 1.0f), FMath::Max(Size.Y, 1.0f)};
}

void MRenderer::ResetViewport()
{
    ViewportPosition.Reset();
}

void MRenderer::DrawTexturePart(const MTexture& Texture, FVector2 SourcePosition, FVector2 SourceSize, FVector2 TargetPosition, FVector2 TargetSize, FColor Tint, float RotationRadians)
{
    // The corners around the rectangle's center; on the screen Y points down, so turning counterclockwise is a negative angle
    const FVector2 Half = TargetSize * 0.5f;
    const FVector2 Center = TargetPosition + Half;
    const float Cosine = FMath::Cos(-RotationRadians);
    const float Sine = FMath::Sin(-RotationRadians);
    const FVector2 Offsets[4] = {{-Half.X, -Half.Y}, {Half.X, -Half.Y}, {Half.X, Half.Y}, {-Half.X, Half.Y}};
    FVector2 Corners[4];
    for (int32 Corner = 0; Corner < 4; ++Corner)
    {
        const FVector2 Offset = Offsets[Corner];
        Corners[Corner] = Center + FVector2{Offset.X * Cosine - Offset.Y * Sine, Offset.X * Sine + Offset.Y * Cosine};
    }
    const FVector2 TextureSize = Texture.GetSize();
    const FVector2 Min{SourcePosition.X / TextureSize.X, SourcePosition.Y / TextureSize.Y};
    const FVector2 Max{(SourcePosition.X + SourceSize.X) / TextureSize.X, (SourcePosition.Y + SourceSize.Y) / TextureSize.Y};
    const FVector2 Coordinates[4] = {Min, {Max.X, Min.Y}, Max, {Min.X, Max.Y}};
    AddQuad(Corners, Coordinates, Tint, Texture.Image->TextureIndex);
}

void MRenderer::AddQuad(const FVector2 (&Corners)[4], const FVector2 (&Coordinates)[4], FColor Color, uint32 Texture)
{
    FDrawBatch& Batch = GetBatch();
    const uint32 First = static_cast<uint32>(DrawList->Vertices.Num());
    for (int32 Corner = 0; Corner < 4; ++Corner)
    {
        DrawList->Vertices.Add(FDrawVertex{.Position = Corners[Corner], .TextureCoordinate = Coordinates[Corner], .Color = Color, .Texture = Texture});
    }
    for (const uint32 Index : {0u, 1u, 2u, 0u, 2u, 3u})
    {
        DrawList->Indices.Add(First + Index);
    }
    Batch.IndexCount += 6;
}

FDrawBatch& MRenderer::GetBatch()
{
    FVector2 Position;
    FVector2 Size;
    GetViewport(Position, Size);
    TArray<FDrawBatch>& Batches = DrawList->Passes.Last().Batches;
    const uint32 NextIndex = static_cast<uint32>(DrawList->Indices.Num());
    if (!Batches.IsEmpty())
    {
        FDrawBatch& Last = Batches.Last();
        if (Last.ViewportPosition == Position && Last.ViewportSize == Size && Last.FirstIndex + Last.IndexCount == NextIndex)
        {
            return Last;
        }
    }
    Batches.Add(FDrawBatch{.ViewportPosition = Position, .ViewportSize = Size, .FirstIndex = NextIndex, .IndexCount = 0});
    return Batches.Last();
}

void MRenderer::OpenPass(TOptional<FColor> Clear)
{
    FVulkanImage* const Image = Target != nullptr ? Target->Image.Get() : nullptr;
    if (!DrawList->Passes.IsEmpty())
    {
        // Nothing drawn yet into the same target: the pass only takes the clear
        FDrawPass& Last = DrawList->Passes.Last();
        if (Last.Target == Image && Last.Batches.IsEmpty())
        {
            if (Clear.IsSet())
            {
                Last.Clear = Clear;
            }
            return;
        }
    }
    DrawList->Passes.Add(FDrawPass{.Target = Image, .Clear = Clear, .Batches = {}});
}

void MRenderer::GetViewport(FVector2& OutPosition, FVector2& OutSize) const
{
    if (Target != nullptr)
    {
        OutPosition = FVector2::Zero();
        OutSize = Target->GetSize();
        return;
    }
    if (ViewportPosition.IsSet())
    {
        OutPosition = ViewportPosition.GetValue();
        OutSize = ViewportSize;
        return;
    }
    OutPosition = FVector2::Zero();
    if (const TOptional<VkExtent2D> Extent = Frames->GetFrameSize(); Extent.IsSet())
    {
        OutSize = {static_cast<float>(Extent.GetValue().width), static_cast<float>(Extent.GetValue().height)};
        return;
    }
    int Width = 0;
    int Height = 0;
    SDL_GetWindowSizeInPixels(Window, &Width, &Height);
    OutSize = {static_cast<float>(Width), static_cast<float>(Height)};
}

void MRenderer::Submit(bool bReadBack)
{
    DrawCalls = 0;
    for (const FDrawPass& Pass : DrawList->Passes)
    {
        DrawCalls += Pass.Batches.Num();
    }
    Frames->Submit(*DrawList, UI, bReadBack);
    bSubmitted = true;
}
