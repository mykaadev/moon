#include "Rendering/MRenderer.h"

#include "Rendering/Data/FDrawList.h"
#include "Images/Data/FImage.h"
#include "Images/Library/FImages.h"
#include "Meshes/Data/FMeshData.h"
#include "Meshes/Library/FMeshes.h"
#include "Rendering/MStaticMesh.h"
#include "Profiling/Library/FTrace.h"
#include "Rendering/MShaderReloader.h"
#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/MVulkanSwapchain.h"
#include "Templates/TypeHash.h"

#include <SDL3/SDL.h>
#include <imgui_impl_vulkan.h>

#include <bit>
#include <cfloat>

static constexpr FLogCategory LogRendering{"Rendering"};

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

#if !ENGINE_BUILD_SHIPPING
    if (!MShaderReloader::GetEngineShaderDirectory().IsEmpty())
    {
        TResult<TUniquePtr<MShaderReloader>> Reloader = MShaderReloader::Create(MShaderReloader::GetEngineShaderDirectory(), MShaderReloader::GetEngineCompiler());
        if (Reloader.IsError())
        {
            FLog::Warning(LogRendering, "Shaders are not compiled again when they change: {}", Reloader.GetError().Message);
        }
        else
        {
            Renderer->ShaderReloader = Reloader.StealValue();
        }
    }
#endif
    return Renderer;
}

MRenderer::MRenderer(SDL_Window& InWindow)
    : Window(&InWindow), DrawList(MakeUnique<FDrawList>())
{
}

MRenderer::~MRenderer()
{
    ShaderReloader.Reset();
    Frames.Reset();
    Swapchain.Reset();
    White.Reset();
    Device.Reset();
}

void MRenderer::SetShadowCache(bool bEnabled)
{
    bShadowCache = bEnabled;
}

void MRenderer::SetVSync(bool bEnabled)
{
    if (Swapchain.IsValid())
    {
        Swapchain->SetVSync(bEnabled);
    }
}

TResult<TUniquePtr<MTexture>> MRenderer::CreateTexture(const FImage& Image, FStringView Name)
{
    if (Image.Width <= 0 || Image.Height <= 0 || Image.MipCount < 1 || Image.MipCount > FImages::GetMipCount(Image.Width, Image.Height)
        || Image.Pixels.Num() != FImages::GetByteCount(Image.Width, Image.Height, Image.MipCount, Image.Format))
    {
        return MakeError("The {} bytes of '{}' do not make a {}x{} {} image with {} sizes.", Image.Pixels.Num(), Name, Image.Width, Image.Height, FImages::GetFormatName(Image.Format), Image.MipCount);
    }
    const uint32 Largest = Device->GetMaxImageSize();
    if (static_cast<uint32>(Image.Width) > Largest || static_cast<uint32>(Image.Height) > Largest)
    {
        return MakeError("The image '{}' is {}x{} pixels; this GPU takes at most {}x{}. Make it smaller.", Name, Image.Width, Image.Height, Largest, Largest);
    }
    const VkFormat Format = MVulkanDevice::GetTextureFormat(Image.Format, Image.bSrgb);
    TResult<TUniquePtr<FVulkanImage>> Created = Device->CreateImage(static_cast<uint32>(Image.Width), static_cast<uint32>(Image.Height), Format, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, Name, static_cast<uint32>(Image.MipCount));
    if (Created.IsError())
    {
        return Created.GetError();
    }
    TUniquePtr<FVulkanImage> GpuImage = Created.StealValue();
    if (const TResult<void> Uploaded = Device->UploadImage(*GpuImage, Image, Name); Uploaded.IsError())
    {
        Device->ReleaseLater(MoveTemp(GpuImage));
        return MakeError("Cannot upload '{}': {}", Name, Uploaded.GetError().Message);
    }
    Device->AddTexture(*GpuImage);
    return TUniquePtr<MTexture>(new MTexture(*Device, MoveTemp(GpuImage), {static_cast<float>(Image.Width), static_cast<float>(Image.Height)}));
}

TArray<FResidentTexture> MRenderer::GetResidentTextures() const
{
    TArray<FResidentTexture> Textures;
    for (const auto& [Serial, Texture] : Device->GetResidentTextures())
    {
        Textures.Add(Texture);
    }
    Textures.Sort([](const FResidentTexture& A, const FResidentTexture& B) { return A.Bytes != B.Bytes ? A.Bytes > B.Bytes : A.Name < B.Name; });
    return Textures;
}

TResult<TUniquePtr<MStaticMesh>> MRenderer::CreateMesh(const FMeshData& Data, TArrayView<const FImage> Images, FStringView Name)
{
    // Only the full mesh draws. Its sections come first, and so do its corners, so the simpler
    // levels of detail stay out of video memory
    int32 IndexCount = 0;
    for (const FMeshSection& Section : Data.Sections)
    {
        if (Section.Lod == 0)
        {
            IndexCount = static_cast<int32>(Section.FirstIndex + Section.IndexCount);
        }
    }
    uint32 VertexCount = 0;
    for (int32 Index = 0; Index < IndexCount; ++Index)
    {
        VertexCount = FMath::Max(VertexCount, Data.Indices[Index] + 1);
    }
    if (VertexCount == 0 || IndexCount > Data.Indices.Num() || VertexCount > static_cast<uint32>(Data.Vertices.Num()))
    {
        return MakeError("The mesh '{}' has no triangles.", Name);
    }
    TUniquePtr<MStaticMesh> Mesh(new MStaticMesh(*Device));
    const TArrayView<const FMeshVertex> FullVertices(Data.Vertices.GetData(), static_cast<int32>(VertexCount));
    const TArrayView<const uint32> FullIndices(Data.Indices.GetData(), IndexCount);
    TResult<FMeshRange> Range = Device->AllocateMesh(FullVertices, FullIndices);
    if (Range.IsError())
    {
        return MakeError("Cannot place the mesh '{}' in GPU memory: {}", Name, Range.GetError().Message);
    }
    Mesh->Range = MakeUnique<FMeshRange>(Range.GetValue());

    // Each image once, as a texture its materials share
    TArray<int32> TextureOfImage;
    for (const FImage& Image : Images)
    {
        TextureOfImage.Add(-1);
        if (Image.Pixels.IsEmpty())
        {
            continue;
        }
        TResult<TUniquePtr<MTexture>> Texture = CreateTexture(Image, FString::Format("{} image {}", Name, TextureOfImage.Num() - 1));
        if (Texture.IsError())
        {
            FLog::Warning(LogRendering, "{}", Texture.GetError().Message);
            continue;
        }
        TextureOfImage.Last() = Mesh->Textures.Num();
        Mesh->Textures.Add(Texture.StealValue());
    }

    for (const FMeshSection& Section : Data.Sections)
    {
        if (Section.Lod != 0)
        {
            continue;
        }
        const FMeshMaterial Material = Data.Materials.IsValidIndex(Section.Material) ? Data.Materials[Section.Material] : FMeshMaterial();
        Mesh->Sections.Add(MStaticMesh::FSection{
            .FirstIndex = Section.FirstIndex,
            .IndexCount = Section.IndexCount,
            .BaseColor = Material.BaseColor,
            .Emissive = Material.Emissive,
            .Metallic = Material.Metallic,
            .Roughness = Material.Roughness,
            .Texture = TextureOfImage.IsValidIndex(Material.BaseColorImage) ? TextureOfImage[Material.BaseColorImage] : -1,
            .Part = Data.Parts.IsValidIndex(Section.Part) ? Section.Part : -1,
        });
        Mesh->TriangleCount += static_cast<int32>(Section.IndexCount / 3);
    }
    Mesh->BoundsMin = Data.BoundsMin;
    Mesh->BoundsMax = Data.BoundsMax;
    AddParts(*Mesh, Data);
    return Mesh;
}

void MRenderer::AddParts(MStaticMesh& Mesh, const FMeshData& Data)
{
    for (int32 Index = 0; Index < Data.Parts.Num(); ++Index)
    {
        const FTransform Rest = FMeshes::GetNodeTransform(Data, Data.Parts[Index]);

        // The box around the part's full detail, in the mesh's space
        FVector Min{FLT_MAX, FLT_MAX, FLT_MAX};
        FVector Max{-FLT_MAX, -FLT_MAX, -FLT_MAX};
        for (const FMeshSection& Section : Data.Sections)
        {
            for (uint32 Corner = Section.FirstIndex; Section.Lod == 0 && Section.Part == Index && Corner < Section.FirstIndex + Section.IndexCount; ++Corner)
            {
                const FVector& Position = Data.Vertices[static_cast<int32>(Data.Indices[static_cast<int32>(Corner)])].Position;
                Min = FVector::Min(Min, Position);
                Max = FVector::Max(Max, Position);
            }
        }
        if (Min.X > Max.X)
        {
            Min = FVector::Zero();
            Max = FVector::Zero();
        }
        const FString& Name = Data.Nodes[Data.Parts[Index]].Name;
        Mesh.Parts.Add({.Key = FMeshes::GetPartKey(Name), .Name = Name, .Rest = Rest, .RestInverse = FMatrix44::FromInverseTransform(Rest), .BoundsMin = Min, .BoundsMax = Max});
    }
}

void MRenderer::StartScene(const FSceneView& View)
{
    FVector2 Position;
    FVector2 Size;
    GetViewport(Position, Size);
    Size = {FMath::Max(Size.X, 1.0f), FMath::Max(Size.Y, 1.0f)};
    const float Aspect = Size.X / Size.Y;

    // Without perspective, the view's shorter side shows ViewSize, with depth both ways around the eye
    static constexpr float OrthographicDepth = 1000000.0f;
    FMatrix44 Projection;
    if (View.Projection == ECameraProjection::Perspective)
    {
        Projection = FMatrix44::Perspective(FMath::DegreesToRadians(View.FieldOfView), Aspect, FMath::Max(View.NearClip, 0.01f));
    }
    else
    {
        const float Shorter = FMath::Max(View.ViewSize, 1.0f);
        const FVector2 Shown = Aspect >= 1.0f ? FVector2{Shorter * Aspect, Shorter} : FVector2{Shorter, Shorter / Aspect};
        Projection = FMatrix44::Orthographic(Shown.X, Shown.Y, -OrthographicDepth, OrthographicDepth);
    }
    FDrawPass& Pass = DrawList->Passes.Last();
    Pass.Scene = FDrawScene{
        .View = View,
        // Drawing is relative to the eye, so places far from the world's origin keep their precision
        .ViewProjection = Projection * FMatrix44::View(FVector::Zero(), View.Rotation),
        .ViewportPosition = Position,
        .ViewportSize = Size,
        .DeltaTime = FrameSeconds,
        .bShadowCache = bShadowCache,
        .Meshes = {},
        .Shapes = {},
        .ProbePixel = {},
    };
}

void MRenderer::DrawMesh(const MStaticMesh& Mesh, const FTransform& Transform, FColor Tint, bool bCastShadows, float EmissiveScale, int32 Part)
{
    FDrawPass& Pass = DrawList->Passes.Last();
    if (!Pass.Scene.IsSet() || Part >= Mesh.Parts.Num())
    {
        return;
    }
    FTransform Relative = Transform;
    Relative.Location = Transform.Location - Pass.Scene.GetValue().View.Eye;

    // A part's corners lie where it rests in the mesh: they move back to the part's own space, then to Transform
    const MStaticMesh::FPart* const Piece = Part >= 0 ? &Mesh.Parts[Part] : nullptr;
    const FMatrix44 World = Piece != nullptr ? FMatrix44::FromTransform(Relative) * Piece->RestInverse : FMatrix44::FromTransform(Relative);
    const FVector BoundsMin = Piece != nullptr ? Piece->BoundsMin : Mesh.BoundsMin;
    const FVector BoundsMax = Piece != nullptr ? Piece->BoundsMax : Mesh.BoundsMax;
    const FLinearColor Multiply = FLinearColor::FromColor(Tint);

    // The mesh and its exact place in the world, before the eye is taken away, so a still mesh keeps its hash as the eye moves; only a kept shadow map reads it
    uint64 Placed = Mesh.Range->Serial;
    const bool bHashed = bCastShadows && Pass.Scene.GetValue().bShadowCache;
    if (bHashed)
    {
        const float Placement[10] = {Transform.Location.X, Transform.Location.Y, Transform.Location.Z, Transform.Rotation.X, Transform.Rotation.Y, Transform.Rotation.Z, Transform.Rotation.W, Transform.Scale.X, Transform.Scale.Y, Transform.Scale.Z};
        for (const float Value : Placement)
        {
            Placed = HashCombine(Placed, std::bit_cast<uint32>(Value));
        }
    }
    for (const MStaticMesh::FSection& Section : Mesh.Sections)
    {
        if (Section.Part != Part)
        {
            continue;
        }
        Pass.Scene.GetValue().Meshes.Add(FDrawMesh{
            .Page = Mesh.Range->Page,
            .VertexOffset = static_cast<int32>(Mesh.Range->FirstVertex),
            .FirstIndex = Mesh.Range->FirstIndex + Section.FirstIndex,
            .IndexCount = Section.IndexCount,
            .World = World,
            .BoundsCenter = (BoundsMin + BoundsMax) * 0.5f,
            .BoundsRadius = (BoundsMax - BoundsMin).Length() * 0.5f,
            .BaseColor = {Section.BaseColor.R * Multiply.R, Section.BaseColor.G * Multiply.G, Section.BaseColor.B * Multiply.B, Section.BaseColor.A * Multiply.A},
            .Emissive = Section.Emissive * EmissiveScale,
            .Metallic = Section.Metallic,
            .Roughness = Section.Roughness,
            .Texture = Section.Texture >= 0 ? Mesh.Textures[Section.Texture]->Image->TextureIndex : 0u,
            .ShadowHash = bHashed ? HashCombine(HashCombine(Placed, Section.FirstIndex), Section.IndexCount) : 0,
            .bCastShadows = bCastShadows,
        });
    }
}

void MRenderer::RequestLightProbe(FVector2 Pixel)
{
    if (!DrawList->Passes.IsEmpty() && DrawList->Passes.Last().Scene.IsSet())
    {
        DrawList->Passes.Last().Scene.GetValue().ProbePixel = Pixel;
    }
}

TOptional<FLightProbe> MRenderer::GetLightProbe(const MTexture* InTarget) const
{
    return Frames->GetLightProbe(InTarget != nullptr ? InTarget->Image.Get() : nullptr);
}

TOptional<FVector2> MRenderer::ProjectToScreen(const FVector& Point) const
{
    if (DrawList->Passes.IsEmpty() || !DrawList->Passes.Last().Scene.IsSet())
    {
        return {};
    }
    const FDrawScene& Scene = DrawList->Passes.Last().Scene.GetValue();
    float Clip[4];
    Scene.ViewProjection.TransformPoint(Point - Scene.View.Eye, Clip);
    if (Clip[3] <= 0.0f)
    {
        return {};
    }
    return FVector2{(Clip[0] / Clip[3] * 0.5f + 0.5f) * Scene.ViewportSize.X, (Clip[1] / Clip[3] * 0.5f + 0.5f) * Scene.ViewportSize.Y};
}

void MRenderer::DrawLine3D(const FVector& From, const FVector& To, FColor Color, float Thickness, EDepthTest DepthTest)
{
    AddShape(EShapeKind::Line, 0, From, To, Color, Thickness, DepthTest);
}

void MRenderer::DrawPoint3D(const FVector& At, FColor Color, float Size, EDepthTest DepthTest)
{
    AddShape(EShapeKind::Point, 0, At, At, Color, Size, DepthTest);
}

void MRenderer::DrawBillboard(const MTexture& Texture, const FVector& Center, float Size, FColor Tint, EDepthTest DepthTest)
{
    AddShape(EShapeKind::Billboard, Texture.Image->TextureIndex, Center, Center, Tint, Size, DepthTest);
}

void MRenderer::AddShape(EShapeKind Kind, uint32 Texture, const FVector& From, const FVector& To, FColor Color, float Size, EDepthTest DepthTest)
{
    if (DrawList->Passes.IsEmpty() || !DrawList->Passes.Last().Scene.IsSet())
    {
        return;
    }
    FDrawScene& Scene = DrawList->Passes.Last().Scene.GetValue();

    // Relative to the eye, as the scene's meshes are
    const FVector RelativeFrom = From - Scene.View.Eye;
    const FVector RelativeTo = To - Scene.View.Eye;
    Scene.Shapes.Add(FDrawShape{
        .From = {RelativeFrom.X, RelativeFrom.Y, RelativeFrom.Z},
        .Size = Size,
        .To = {RelativeTo.X, RelativeTo.Y, RelativeTo.Z},
        .Color = std::bit_cast<uint32>(Color),
        .Kind = Kind,
        .Texture = Texture,
        .OnTop = DepthTest == EDepthTest::OnTop ? 1u : 0u,
        .Unused = 0,
    });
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
    if (const TResult<void> Prepared = Device->SubmitNow([&Image](VkCommandBuffer Commands) { const FGpuAccess Read[] = {{.Image = &Image, .Use = EGpuUse::ShaderRead}}; FVulkanBarriers::Use(Commands, 0, Read); }); Prepared.IsError())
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
    const uint64 Now = FTrace::Now();
    FrameSeconds = FrameStart != 0 ? FMath::Min(static_cast<float>(static_cast<double>(Now - FrameStart) * 1.0e-9), 0.25f) : 0.0f;
    FrameStart = Now;
    if (ShaderReloader.IsValid())
    {
        for (const MShaderReloader::FCompiled& Shader : ShaderReloader->Update())
        {
            if (const TResult<void> Reloaded = Frames->ReloadShader(Shader.Name, Shader.Spirv); Reloaded.IsError())
            {
                FLog::Error(LogRendering, "{}", Reloaded.GetError().Message);
            }
            else
            {
                FLog::Info(LogRendering, "Reloaded the shader {}.", Shader.Name);
            }
        }
    }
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
    ENGINE_TRACE_COUNTER("Render.Meshes", MeshDraws);
    ENGINE_TRACE_COUNTER("Render.TextureMemory", static_cast<double>(Device->GetResidentBytes()) / (1024.0 * 1024.0));
}

TResult<FImage> MRenderer::CaptureFrame()
{
    if (bSubmitted)
    {
        return MakeError("The frame was already sent to the GPU.");
    }
    Submit(true);
    return Frames->ReadBack();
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
        if (Last.Target == Image && Last.Batches.IsEmpty() && !Last.Scene.IsSet())
        {
            if (Clear.IsSet())
            {
                Last.Clear = Clear;
            }
            return;
        }
    }
    DrawList->Passes.Add(FDrawPass{.Target = Image, .Clear = Clear, .Scene = {}, .Batches = {}});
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
    MeshDraws = 0;
    for (const FDrawPass& Pass : DrawList->Passes)
    {
        if (Pass.Scene.IsSet())
        {
            MeshDraws += Pass.Scene.GetValue().Meshes.Num();
        }
    }
    Frames->Submit(*DrawList, UI, bReadBack);
    bSubmitted = true;
}
