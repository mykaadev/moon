#include "Rendering/MRenderer.h"

#include "Images/Data/FImage.h"
#include "Images/Library/FImages.h"
#include "Meshes/Data/FMeshData.h"
#include "Meshes/Library/FMeshes.h"
#include "Platform/MWindow.h"
#include "Profiling/Library/FTrace.h"
#include "Rendering/Data/FDrawList.h"
#include "Rendering/Library/FLightCulling.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MInstanceScene.h"
#include "Rendering/MShaderReloader.h"
#include "Rendering/MStaticMesh.h"
#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/MVulkanScene.h"
#include "Rendering/Vulkan/MVulkanSwapchain.h"

#include <SDL3/SDL.h>
#include <imgui_impl_vulkan.h>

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

TResult<TUniquePtr<MRenderer>> MRenderer::Create(const MWindow& Window, bool bVSync, bool bValidation)
{
    TUniquePtr<MRenderer> Renderer(new MRenderer(Window));
    const bool bShows = (SDL_GetWindowFlags(Window.GetPlatformHandle()) & SDL_WINDOW_VULKAN) != 0;
    TResult<TUniquePtr<MVulkanDevice>> Device =
        MVulkanDevice::Create(bShows ? Window.GetPlatformHandle() : nullptr, bValidation);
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
        TResult<TUniquePtr<MShaderReloader>> Reloader =
            MShaderReloader::Create(MShaderReloader::GetEngineShaderDirectory(), MShaderReloader::GetEngineCompiler());
        if (Reloader.IsError())
        {
            FLog::Warning(
                LogRendering, "Shaders are not compiled again when they change: {}", Reloader.GetError().Message);
        }
        else
        {
            Renderer->ShaderReloader = Reloader.StealValue();
        }
    }
#endif
    return Renderer;
}

MRenderer::MRenderer(const MWindow& InWindow) : Window(InWindow), DrawList(MakeUnique<FDrawList>())
{
}

MRenderer::~MRenderer()
{
    InstanceScenes.Clear();
    ReleasedScenes.Clear();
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

void MRenderer::SetOcclusionCulling(bool bEnabled)
{
    bOcclusionCulling = bEnabled;
}

void MRenderer::SetLodError(float Pixels)
{
    LodError = FMath::Max(Pixels, 0.0f);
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
    if (Image.Width <= 0 || Image.Height <= 0 || Image.MipCount < 1
        || Image.MipCount > FImages::GetMipCount(Image.Width, Image.Height)
        || Image.Pixels.Num() != FImages::GetByteCount(Image.Width, Image.Height, Image.MipCount, Image.Format))
    {
        return MakeError("The {} bytes of '{}' do not make a {}x{} {} image with {} sizes.", Image.Pixels.Num(), Name,
            Image.Width, Image.Height, FImages::GetFormatName(Image.Format), Image.MipCount);
    }
    const uint32 Largest = Device->GetMaxImageSize();
    if (static_cast<uint32>(Image.Width) > Largest || static_cast<uint32>(Image.Height) > Largest)
    {
        return MakeError("The image '{}' is {}x{} pixels; this GPU takes at most {}x{}. Make it smaller.", Name,
            Image.Width, Image.Height, Largest, Largest);
    }
    const VkFormat Format = MVulkanDevice::GetTextureFormat(Image.Format, Image.bSrgb);
    TResult<TUniquePtr<FVulkanImage>> Created =
        Device->CreateImage(static_cast<uint32>(Image.Width), static_cast<uint32>(Image.Height), Format,
            VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, Name, static_cast<uint32>(Image.MipCount));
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
    return TUniquePtr<MTexture>(
        new MTexture(*Device, MoveTemp(GpuImage), {static_cast<float>(Image.Width), static_cast<float>(Image.Height)}));
}

TArray<FResidentTexture> MRenderer::GetResidentTextures() const
{
    TArray<FResidentTexture> Textures;
    for (const auto& [Serial, Texture] : Device->GetResidentTextures())
    {
        Textures.Add(Texture);
    }
    Textures.Sort([](const FResidentTexture& A, const FResidentTexture& B)
        { return A.Bytes != B.Bytes ? A.Bytes > B.Bytes : A.Name < B.Name; });
    return Textures;
}

TResult<TUniquePtr<MStaticMesh>> MRenderer::CreateMesh(const FMeshData& Data, TArrayView<const FImage> Images,
    const TFunction<TSharedPtr<MTexture>(FAssetId, bool)>& FindAssetTexture, FStringView Name)
{
    // Every level of detail goes to GPU memory; culling picks one per view
    const int32 VertexCount = Data.Vertices.Num();
    const bool bInRange = !Data.Indices.ContainsByPredicate(
        [VertexCount](uint32 Index)
        { return Index >= static_cast<uint32>(VertexCount); });
    if (VertexCount == 0 || Data.Indices.IsEmpty() || !bInRange)
    {
        return MakeError("The mesh '{}' has no triangles.", Name);
    }
    TUniquePtr<MStaticMesh> Mesh(new MStaticMesh(*Device));

    // Each image once, as a texture its materials share
    TArray<uint32> TextureOfImage;
    for (const FImage& Image : Images)
    {
        TextureOfImage.Add(0);
        if (Image.Pixels.IsEmpty())
        {
            continue;
        }
        TResult<TUniquePtr<MTexture>> Texture =
            CreateTexture(Image, FString::Format("{} image {}", Name, TextureOfImage.Num() - 1));
        if (Texture.IsError())
        {
            FLog::Warning(LogRendering, "{}", Texture.GetError().Message);
            continue;
        }
        TextureOfImage.Last() = Texture.GetValue()->Image->TextureIndex;
        Mesh->Textures.Add(Texture.StealValue());
    }
    const auto TextureOf = [&TextureOfImage](int32 Image)
    {
        return TextureOfImage.IsValidIndex(Image) ? TextureOfImage[Image] : 0u;
    };

    // The levels of detail that have triangles are numbered again in order, so a level whose runs are all bad leaves no
    // gap
    TArray<int32> Levels = FMeshes::GetDrawnLevels(Data);
    if (Levels.Num() > MStaticMesh::MostLods)
    {
        FLog::Warning(LogRendering, "The mesh '{}' has {} levels of detail; only the first {} are drawn.", Name,
            Levels.Num(), MStaticMesh::MostLods);
        Levels.SetNum(MStaticMesh::MostLods);
    }

    // Culling picks a level by its error, so the levels end before the first with no measured error; each strays at
    // least as far as the one before
    for (int32 Level = 1; Level < Levels.Num(); ++Level)
    {
        if (!Data.LodErrors.IsValidIndex(Levels[Level]))
        {
            FLog::Warning(LogRendering,
                "The mesh '{}' draws only its first {} levels of detail: level {} has no measured error.", Name, Level,
                Levels[Level]);
            Levels.SetNum(Level);
            break;
        }
    }
    Mesh->LodErrors.Add(0.0f);
    for (int32 Level = 1; Level < Levels.Num(); ++Level)
    {
        Mesh->LodErrors.Add(FMath::Max(Data.LodErrors[Levels[Level]], Mesh->LodErrors.Last()));
    }

    // Image assets that materials name are shared with every mesh that names them, and kept while the mesh lives
    MStaticMesh& Made = *Mesh;
    const auto TextureOfAsset = [&FindAssetTexture, &Made](FAssetId Id, bool bSrgb)
    {
        const TSharedPtr<MTexture> Texture =
            Id.IsValid() && FindAssetTexture.IsSet() ? FindAssetTexture(Id, bSrgb) : TSharedPtr<MTexture>();
        if (!Texture.IsValid())
        {
            return 0u;
        }
        Made.AssetTextures.AddUnique(Texture);
        return Texture->Image->TextureIndex;
    };

    // One material slot per section, side by side, filled once; a layered material's layers take the slots after its
    // own
    TArray<FGpuMaterial> Materials;
    for (const FMeshSection& Section : Data.Sections)
    {
        const int32 Lod = FMeshes::HasTriangles(Data, Section) ? Levels.Find(FMath::Max(Section.Lod, 0)) : IndexNone;
        if (Lod == IndexNone)
        {
            continue;
        }
        const FMeshMaterial Material =
            Data.Materials.IsValidIndex(Section.Material) ? Data.Materials[Section.Material] : FMeshMaterial();
        Materials.Add(FGpuMaterial{
            .BaseColor = {Material.BaseColor.R, Material.BaseColor.G, Material.BaseColor.B, Material.BaseColor.A},
            .Emissive = {Material.Emissive.R, Material.Emissive.G, Material.Emissive.B},
            .AlphaCutoff = Material.AlphaCutoff,
            .Metallic = Material.Metallic,
            .Roughness = Material.Roughness,
            .NormalScale = Material.NormalScale,
            .OcclusionStrength = Material.OcclusionStrength,
            .BaseColorTexture = Material.ColorMap.IsValid() ? TextureOfAsset(Material.ColorMap, true)
                                                            : TextureOf(Material.BaseColorImage),
            .NormalTexture = TextureOf(Material.NormalImage),
            .MetalRoughTexture = TextureOf(Material.MetalRoughImage),
            .OcclusionTexture = TextureOf(Material.OcclusionImage),
            .EmissiveTexture = TextureOf(Material.EmissiveImage),
            .CellColumns = static_cast<uint32>(FMath::Max(Material.CellColumns, 1)),
            .CellRows = static_cast<uint32>(FMath::Max(Material.CellRows, 1)),
            .LayerCount = static_cast<uint32>(FMath::Min(Material.Layers.Num(), FMeshMaterial::MaxLayers)),
            .LayerWeightsTexture = TextureOfAsset(Material.LayerWeights, false),
        });
        const uint32 Slot = static_cast<uint32>(Materials.Num() - 1);
        for (int32 Index = 0; Index < FMath::Min(Material.Layers.Num(), FMeshMaterial::MaxLayers); ++Index)
        {
            // Without an ORM image a layer reads white, so it is fully rough and, by a metalness of 0, not metal
            const FMaterialLayer& Layer = Material.Layers[Index];
            Materials.Add(FGpuMaterial{
                .Metallic = Layer.Orm.IsValid() ? 1.0f : 0.0f,
                .Roughness = 1.0f,
                .BaseColorTexture = TextureOfAsset(Layer.BaseColor, true),
                .NormalTexture = TextureOfAsset(Layer.Normal, false),
                .MetalRoughTexture = TextureOfAsset(Layer.Orm, false),
                .Tiling = FMath::Max(Layer.Tiling, 0.001f),
            });
        }
        Mesh->Sections.Add(MStaticMesh::FSection{.FirstIndex = Section.FirstIndex,
            .IndexCount = Section.IndexCount,
            .Material = Slot,
            .Lod = Lod,
            .bMasked = Material.AlphaCutoff > 0.0f,
            .bTwoSided = Material.bDoubleSided,
            .Part = Data.Parts.IsValidIndex(Section.Part) ? Section.Part : -1});
        Mesh->TriangleCount += Lod == 0 ? static_cast<int32>(Section.IndexCount / 3) : 0;
        Mesh->LodCount = FMath::Max(Mesh->LodCount, Lod + 1);
    }

    const TArrayView<const FMeshTangent> Tangents = Data.Tangents.Num() == Data.Vertices.Num()
        ? TArrayView<const FMeshTangent>(Data.Tangents)
        : TArrayView<const FMeshTangent>();
    TResult<FMeshRange> Range = Device->AllocateMesh(Data.Vertices, Tangents, Data.Indices, Materials);
    if (Range.IsError())
    {
        return MakeError("Cannot place the mesh '{}' in GPU memory: {}", Name, Range.GetError().Message);
    }
    Mesh->Range = MakeUnique<FMeshRange>(Range.GetValue());
    for (MStaticMesh::FSection& Section : Mesh->Sections)
    {
        Section.Material += Mesh->Range->FirstMaterial;
    }
    Mesh->Lights = Data.Lights;
    Mesh->BoundsMin = Data.BoundsMin;
    Mesh->BoundsMax = Data.BoundsMax;
    for (const FMeshPart& Part : Data.Parts)
    {
        Mesh->Parts.Add(
            {.Key = Data.Nodes.IsValidIndex(Part.Node) ? FMeshes::GetPartKey(Data.Nodes[Part.Node].Name) : 0,
                .BoundsMin = Part.BoundsMin,
                .BoundsMax = Part.BoundsMax});
    }
    return Mesh;
}

void MRenderer::StartScene(const FSceneView& View, int32 InstanceScene)
{
    FVector2 Position;
    FVector2 Size;
    GetViewport(Position, Size);
    Size = {FMath::Max(Size.X, 1.0f), FMath::Max(Size.Y, 1.0f)};
    FDrawPass& Pass = DrawList->Passes.Last();
    Pass.Scene = FDrawScene{
        .View = View,
        .ViewProjection = GetViewProjection(View, Size),
        .ViewportPosition = Position,
        .ViewportSize = Size,
        .DeltaTime = FrameSeconds,
        .bShadowCache = bShadowCache,
        .bOcclusionCulling = bOcclusionCulling,
        .LodError = LodError,
        .Instances = nullptr,
        .Lights = {},
        .Shapes = {},
        .ProbePixel = {},
        .ProbeRequest = 0,
    };
    ENGINE_CHECKF(InstanceScenes.IsValidIndex(InstanceScene) && InstanceScenes[InstanceScene].IsValid(),
        "There is no instance scene {}.", InstanceScene);
    Pass.Scene.GetValue().Instances = InstanceScenes[InstanceScene].Get();
}

int32 MRenderer::CreateInstanceScene()
{
    for (int32 Index = 0; Index < InstanceScenes.Num(); ++Index)
    {
        if (!InstanceScenes[Index].IsValid())
        {
            InstanceScenes[Index] = MakeUnique<MInstanceScene>(NextSceneSerial++);
            return Index;
        }
    }
    InstanceScenes.Add(MakeUnique<MInstanceScene>(NextSceneSerial++));
    return InstanceScenes.Num() - 1;
}

void MRenderer::ReleaseInstanceScene(int32 Scene)
{
    ENGINE_CHECKF(
        InstanceScenes.IsValidIndex(Scene) && InstanceScenes[Scene].IsValid(), "There is no instance scene {}.", Scene);
    ReleasedScenes.Add(MoveTemp(InstanceScenes[Scene]));
}

void MRenderer::SetInstance(int32 Scene, const TSharedPtr<const MStaticMesh>& Mesh, const FRenderMesh& Instance)
{
    ENGINE_CHECKF(
        InstanceScenes.IsValidIndex(Scene) && InstanceScenes[Scene].IsValid(), "There is no instance scene {}.", Scene);
    ENGINE_CHECKF(Instance.Slot >= 0 && Mesh.IsValid(), "An instance needs a slot and a mesh.");

    // A part the mesh does not have draws nothing
    const int32 Part = Instance.PartKey != 0 ? Mesh->FindPart(Instance.PartKey) : IndexNone;
    if (Instance.PartKey != 0 && Part == IndexNone)
    {
        InstanceScenes[Scene]->Remove(Instance.Slot);
        return;
    }
    const TArray<MInstanceScene::FMeshSection> Sections = MInstanceScene::MakeSections(*Mesh, Part);
    InstanceScenes[Scene]->Set(Instance.Slot, Mesh, Sections,
        MInstanceScene::MakePrimitive(*Mesh, Part, Instance.Transform, Instance.Tint, Instance.bCastShadows,
            Instance.EmissiveScale, Instance.Cell, Instance.bMoved, Instance.Id));
}

void MRenderer::RemoveInstance(int32 Scene, int32 Slot)
{
    ENGINE_CHECKF(
        InstanceScenes.IsValidIndex(Scene) && InstanceScenes[Scene].IsValid(), "There is no instance scene {}.", Scene);
    InstanceScenes[Scene]->Remove(Slot);
}

void MRenderer::ResetInstances(int32 Scene)
{
    ENGINE_CHECKF(
        InstanceScenes.IsValidIndex(Scene) && InstanceScenes[Scene].IsValid(), "There is no instance scene {}.", Scene);
    InstanceScenes[Scene]->RemoveAll();
}

FMatrix44 MRenderer::GetViewProjection(const FSceneView& View, FVector2 ViewportSize)
{
    // Without perspective, depth reaches both ways around the eye
    static constexpr float OrthographicDepth = 1000000.0f;
    FMatrix44 Projection;
    if (View.Projection == ECameraProjection::Perspective)
    {
        const float Aspect = FMath::Max(ViewportSize.X, 1.0f) / FMath::Max(ViewportSize.Y, 1.0f);
        Projection =
            FMatrix44::Perspective(FMath::DegreesToRadians(View.FieldOfView), Aspect, FMath::Max(View.NearClip, 0.01f));
    }
    else
    {
        const FVector2 Shown = GetShownSize(View, ViewportSize, 0.0f);
        Projection = FMatrix44::Orthographic(Shown.X, Shown.Y, -OrthographicDepth, OrthographicDepth);
    }

    // Drawing is relative to the eye, so places far from the world's origin keep their precision
    return Projection * FMatrix44::View(FVector::Zero(), View.Rotation);
}

FVector2 MRenderer::GetShownSize(const FSceneView& View, FVector2 ViewportSize, float Depth)
{
    const float Aspect = FMath::Max(ViewportSize.X, 1.0f) / FMath::Max(ViewportSize.Y, 1.0f);
    if (View.Projection == ECameraProjection::Perspective)
    {
        const float Height = 2.0f * Depth * FMath::Tan(FMath::DegreesToRadians(View.FieldOfView) * 0.5f);
        return {Height * Aspect, Height};
    }

    // Without perspective, the view's shorter side shows ViewSize
    const float Shorter = FMath::Max(View.ViewSize, 1.0f);
    return Aspect >= 1.0f ? FVector2{Shorter * Aspect, Shorter} : FVector2{Shorter, Shorter / Aspect};
}

void MRenderer::DrawLight(const FRenderLight& Light)
{
    FDrawPass& Pass = DrawList->Passes.Last();
    const float Brightest = FMath::Max(Light.Intensity.R, FMath::Max(Light.Intensity.G, Light.Intensity.B));
    if (!Pass.Scene.IsSet() || Brightest <= 0.0f || Light.Range <= 0.0f)
    {
        return;
    }

    const FVector Relative = Light.Position - Pass.Scene.GetValue().View.Eye;
    Pass.Scene.GetValue().Lights.Add(FDrawLight{
        .Position = {Relative.X, Relative.Y, Relative.Z},
        .Range = Light.Range,
        .Direction = {Light.Direction.X, Light.Direction.Y, Light.Direction.Z},
        .CosOuter = Light.CosOuter,
        .Intensity = {Light.Intensity.R, Light.Intensity.G, Light.Intensity.B},
        .CosInner = Light.CosInner,
    });
}

uint32 MRenderer::RequestLightProbe(FVector2 Pixel)
{
    if (DrawList->Passes.IsEmpty() || !DrawList->Passes.Last().Scene.IsSet())
    {
        return 0;
    }
    FDrawScene& Scene = DrawList->Passes.Last().Scene.GetValue();
    Scene.ProbePixel = Pixel;
    Scene.ProbeRequest = ++ProbeRequests;
    return Scene.ProbeRequest;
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
    return FVector2{(Clip[0] / Clip[3] * 0.5f + 0.5f) * Scene.ViewportSize.X,
        (Clip[1] / Clip[3] * 0.5f + 0.5f) * Scene.ViewportSize.Y};
}

void MRenderer::DrawLine3D(const FVector& From, const FVector& To, FColor Color, float Thickness, EDepthTest DepthTest)
{
    AddShape(EShapeKind::Line, 0, From, To, Color, Thickness, DepthTest);
}

void MRenderer::DrawPoint3D(const FVector& At, FColor Color, float Size, EDepthTest DepthTest)
{
    AddShape(EShapeKind::Point, 0, At, At, Color, Size, DepthTest);
}

void MRenderer::DrawPoint3D(const MTexture& Texture, const FVector& At, float Size, FColor Tint, EDepthTest DepthTest)
{
    AddShape(EShapeKind::Point, Texture.Image->TextureIndex, At, At, Tint, Size, DepthTest);
}

bool MRenderer::HasScene() const
{
    return !DrawList->Passes.IsEmpty() && DrawList->Passes.Last().Scene.IsSet();
}

void MRenderer::DrawBillboard(
    const MTexture& Texture, const FVector& Center, float Size, FColor Tint, EDepthTest DepthTest)
{
    AddShape(EShapeKind::Billboard, Texture.Image->TextureIndex, Center, Center, Tint, Size, DepthTest);
}

void MRenderer::AddShape(EShapeKind Kind, uint32 Texture, const FVector& From, const FVector& To, FColor Color,
    float Size, EDepthTest DepthTest)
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
        .Color = Color.ToPacked(),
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
    TResult<TUniquePtr<FVulkanImage>> Created = Device->CreateImage(Width, Height, MVulkanFrames::ColorFormat,
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, "Render target");
    if (Created.IsError())
    {
        return Created.GetError();
    }
    TUniquePtr<FVulkanImage> GpuImage = Created.StealValue();

    // Readable from the start, so the UI can show it before anything is drawn into it
    FVulkanImage& Image = *GpuImage;
    if (const TResult<void> Prepared = Device->SubmitNow(
            [&Image](VkCommandBuffer Commands)
            {
                const FGpuAccess Read[] = {{.Image = &Image, .Use = EGpuUse::ShaderRead}};
                FVulkanBarriers::Use(Commands, 0, Read);
            });
        Prepared.IsError())
    {
        Device->ReleaseLater(MoveTemp(GpuImage));
        return Prepared.GetError();
    }
    Device->AddTexture(Image);
    return TUniquePtr<MTexture>(
        new MTexture(*Device, MoveTemp(GpuImage), {static_cast<float>(Width), static_cast<float>(Height)}));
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
    const FVector2 Corners[4] = {
        Position, {Position.X + Size.X, Position.Y}, Position + Size, {Position.X, Position.Y + Size.Y}};
    static constexpr FVector2 Coordinates[4] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
    AddQuad(Corners, Coordinates, Color, 0);
}

void MRenderer::DrawTexture(
    const MTexture& Texture, FVector2 Position, FVector2 Size, float RotationRadians, FColor Tint)
{
    DrawTexturePart(Texture, FVector2::Zero(), Texture.GetSize(), Position, Size, Tint, RotationRadians);
}

void MRenderer::DrawSprite(const MTexture& Texture, FVector2 Center, FVector2 WorldSize, float RotationRadians,
    FColor Tint, FVector2 RegionPosition, FVector2 RegionSize)
{
    const FVector2 ScreenCenter = Camera.PlaneToScreen(Center, GetOutputSize());
    const FVector2 ScreenSize = WorldSize * Camera.PixelsPerCentimeter;
    const bool bWhole = RegionSize.X <= 0.0f || RegionSize.Y <= 0.0f;
    DrawTexturePart(Texture, bWhole ? FVector2::Zero() : RegionPosition, bWhole ? Texture.GetSize() : RegionSize,
        ScreenCenter - ScreenSize * 0.5f, ScreenSize, Tint, RotationRadians);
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

void MRenderer::DrawTriangles(
    const MTexture* Texture, TArrayView<const FRenderVertex> Vertices, TArrayView<const int32> Indices)
{
    const uint32 TextureIndex = Texture != nullptr ? Texture->Image->TextureIndex : 0;
    FDrawBatch& Batch = GetBatch();
    const uint32 First = static_cast<uint32>(DrawList->Vertices.Num());
    for (const FRenderVertex& Vertex : Vertices)
    {
        DrawList->Vertices.Add(FDrawVertex{.Position = Vertex.Position,
            .TextureCoordinate = Vertex.TextureCoordinate,
            .Color = GetViewColor(Vertex.Color, Batch),
            .Texture = TextureIndex});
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

void MRenderer::BeginFrame(float DeltaTime)
{
    const FVector2 Pixels = Window.GetSizeInPixels();
    Frames->BeginFrame(
        {static_cast<uint32>(FMath::Max(Pixels.X, 1.0f)), static_cast<uint32>(FMath::Max(Pixels.Y, 1.0f))});
    ViewMode = ESceneViewMode::Lit;
    ReleasedScenes.Clear();
    FrameSeconds = DeltaTime;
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
    [[maybe_unused]] int64 TextureBytes = 0;
    for (const auto& [Serial, Texture] : Device->GetResidentTextures())
    {
        TextureBytes += Texture.Bytes;
    }
    ENGINE_TRACE_COUNTER("Render.TextureMemory", static_cast<double>(TextureBytes) / (1024.0 * 1024.0));
    ENGINE_TRACE_COUNTER("Render.Shapes", ShapeDraws);
    ENGINE_TRACE_COUNTER("Render.Scenes.Empty", EmptyScenes);
    ENGINE_TRACE_COUNTER("Render.MaskedDraws", MaskedDraws);
    ENGINE_TRACE_COUNTER("Render.Lights.Visible", VisibleLights);
    ENGINE_TRACE_COUNTER("Render.Lights.Dropped", DroppedLights);
    ENGINE_TRACE_COUNTER("Render.Materials", Device->GetMaterialBytes());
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

void MRenderer::DrawTexturePart(const MTexture& Texture, FVector2 SourcePosition, FVector2 SourceSize,
    FVector2 TargetPosition, FVector2 TargetSize, FColor Tint, float RotationRadians)
{
    // The corners around the rectangle's center; on the screen Y points down, so turning counterclockwise is a negative
    // angle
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
    const FVector2 Max{
        (SourcePosition.X + SourceSize.X) / TextureSize.X, (SourcePosition.Y + SourceSize.Y) / TextureSize.Y};
    const FVector2 Coordinates[4] = {Min, {Max.X, Min.Y}, Max, {Min.X, Max.Y}};
    AddQuad(Corners, Coordinates, Tint, Texture.Image->TextureIndex);
}

void MRenderer::AddQuad(const FVector2 (&Corners)[4], const FVector2 (&Coordinates)[4], FColor Color, uint32 Texture)
{
    FDrawBatch& Batch = GetBatch();
    const uint32 First = static_cast<uint32>(DrawList->Vertices.Num());
    for (int32 Corner = 0; Corner < 4; ++Corner)
    {
        DrawList->Vertices.Add(FDrawVertex{.Position = Corners[Corner],
            .TextureCoordinate = Coordinates[Corner],
            .Color = GetViewColor(Color, Batch),
            .Texture = Texture});
    }
    for (const uint32 Index : {0u, 1u, 2u, 0u, 2u, 3u})
    {
        DrawList->Indices.Add(First + Index);
    }
    Batch.IndexCount += 6;
}

void MRenderer::SetViewMode(ESceneViewMode Mode)
{
    ViewMode = Mode;
}

FColor MRenderer::GetViewColor(FColor Color, const FDrawBatch& Batch) const
{
    if (ViewMode == ESceneViewMode::Draws)
    {
        // A batch is one GPU draw; where its indices start tells it from the frame's other batches
        return FRenderViews::GetHashColor(Batch.FirstIndex).WithAlpha(Color.A);
    }
    if (ViewMode != ESceneViewMode::Complexity)
    {
        return Color;
    }
    // Only the step's color, kept as faint as the tint, so see-through sprites add less
    return FRenderViews::GetComplexityColor(1).WithAlpha(Color.A);
}

FDrawBatch& MRenderer::GetBatch()
{
    FVector2 Position;
    FVector2 Size;
    GetViewport(Position, Size);
    TArray<FDrawBatch>& Batches = DrawList->Passes.Last().Batches;
    const uint32 NextIndex = static_cast<uint32>(DrawList->Indices.Num());
    const bool bLayers = ViewMode == ESceneViewMode::Complexity;
    if (!Batches.IsEmpty())
    {
        FDrawBatch& Last = Batches.Last();
        if (Last.ViewportPosition == Position && Last.ViewportSize == Size
            && Last.FirstIndex + Last.IndexCount == NextIndex && Last.bLayers == bLayers)
        {
            return Last;
        }
    }
    Batches.Add(FDrawBatch{.ViewportPosition = Position,
        .ViewportSize = Size,
        .FirstIndex = NextIndex,
        .IndexCount = 0,
        .bLayers = bLayers});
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
    OutSize = Window.GetSizeInPixels();
}

void MRenderer::Submit(bool bReadBack)
{
    MeshDraws = 0;
    ShapeDraws = 0;
    EmptyScenes = 0;
    MaskedDraws = 0;
    VisibleLights = 0;
    DroppedLights = 0;
    for (FDrawPass& Pass : DrawList->Passes)
    {
        if (Pass.Scene.IsSet())
        {
            FDrawScene& Scene = Pass.Scene.GetValue();
            MeshDraws += Scene.Instances->GetSectionCount();
            ShapeDraws += Scene.Shapes.Num();
            EmptyScenes += MVulkanScene::IsEmpty(Scene) ? 1 : 0;
            for (const MInstanceScene::FBatch& Batch : Scene.Instances->GetBatches())
            {
                MaskedDraws += (Batch.State & MInstanceScene::StateMasked) != 0 ? Batch.Count : 0;
            }

            // Each view keeps the lights that reach into it, as many as its budget allows
            float Planes[6][4];
            Scene.ViewProjection.GetViewPlanes(Planes);
            int32 Dropped = 0;
            FLightCulling::Select(Scene.Lights, Planes, Dropped);
            VisibleLights += Scene.Lights.Num();
            DroppedLights += Dropped;
        }
    }
    Frames->Submit(*DrawList, UI, bReadBack);
    bSubmitted = true;
}
