#include "Rendering/MRenderer.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/Library/FLightCulling.h"
#include "Images/Data/FImage.h"
#include "Images/Library/FImages.h"
#include "Meshes/Data/FMeshData.h"
#include "Rendering/MStaticMesh.h"
#include "Profiling/Library/FTrace.h"
#include "Rendering/MShaderReloader.h"
#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/MVulkanScene.h"
#include "Rendering/Vulkan/MVulkanSwapchain.h"
#include "Templates/TypeHash.h"

#include <SDL3/SDL.h>
#include <imgui_impl_vulkan.h>

#include <bit>
#include <cmath>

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
    if (Image.Width <= 0 || Image.Height <= 0 || Image.MipCount < 1 || Image.MipCount > FImages::GetMipCount(Image.Width, Image.Height)
        || Image.Pixels.Num() != FImages::GetByteCount(Image.Width, Image.Height, Image.MipCount))
    {
        return MakeError("The {} bytes of '{}' do not make a {}x{} image with {} sizes.", Image.Pixels.Num(), Name, Image.Width, Image.Height, Image.MipCount);
    }
    const uint32 Largest = Device->GetMaxImageSize();
    if (static_cast<uint32>(Image.Width) > Largest || static_cast<uint32>(Image.Height) > Largest)
    {
        return MakeError("The image '{}' is {}x{} pixels; this GPU takes at most {}x{}. Make it smaller.", Name, Image.Width, Image.Height, Largest, Largest);
    }
    const VkFormat Format = Image.bSrgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
    TResult<TUniquePtr<FVulkanImage>> Created = Device->CreateImage(static_cast<uint32>(Image.Width), static_cast<uint32>(Image.Height), Format, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, Name, static_cast<uint32>(Image.MipCount));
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

TResult<TUniquePtr<MStaticMesh>> MRenderer::CreateMesh(const FMeshData& Data, TArrayView<const FImage> Images, const TFunction<TSharedPtr<MTexture>(FAssetId, bool)>& FindAssetTexture, FStringView Name)
{
    // The full mesh's runs, and each simpler level that has the same materials and a known error,
    // up to the first that does not; their sections come in order of level, so the indices up to
    // the last level kept go to video memory
    TArray<const FMeshSection*> Full;
    for (const FMeshSection& Section : Data.Sections)
    {
        if (Section.Lod == 0)
        {
            Full.Add(&Section);
        }
    }
    // Each kept level's sections, level after level, in the order of the full mesh's runs
    TArray<const FMeshSection*> Levels = Full;
    int32 LodCount = 1;
    for (int32 Level = 1; Level < FDrawMesh::MaxLods; ++Level)
    {
        int32 LevelSections = 0;
        for (const FMeshSection& Section : Data.Sections)
        {
            LevelSections += Section.Lod == Level ? 1 : 0;
        }
        if (LevelSections == 0)
        {
            break;
        }
        if (!Data.LodErrors.IsValidIndex(Level))
        {
            FLog::Warning(LogRendering, "The mesh '{}' draws only its first {} levels of detail: level {} has no measured error.", Name, LodCount, Level);
            break;
        }
        const int32 Kept = Levels.Num();
        for (const FMeshSection* Run : Full)
        {
            const FMeshSection* Match = Data.Sections.FindByPredicate([Level, Run](const FMeshSection& Section) { return Section.Lod == Level && Section.Material == Run->Material; });
            if (Match == nullptr)
            {
                break;
            }
            Levels.Add(Match);
        }
        if (Levels.Num() - Kept != Full.Num() || LevelSections != Full.Num())
        {
            Levels.SetNum(Kept);
            FLog::Warning(LogRendering, "The mesh '{}' draws only its first {} levels of detail: level {} does not have the same materials as the full mesh.", Name, LodCount, Level);
            break;
        }
        LodCount = Level + 1;
    }
    int32 IndexCount = 0;
    for (const FMeshSection& Section : Data.Sections)
    {
        if (Section.Lod < LodCount)
        {
            IndexCount = FMath::Max(IndexCount, static_cast<int32>(Section.FirstIndex + Section.IndexCount));
        }
    }
    uint32 VertexCount = 0;
    for (int32 Index = 0; Index < IndexCount && Index < Data.Indices.Num(); ++Index)
    {
        VertexCount = FMath::Max(VertexCount, Data.Indices[Index] + 1);
    }
    if (VertexCount == 0 || IndexCount > Data.Indices.Num() || VertexCount > static_cast<uint32>(Data.Vertices.Num()))
    {
        return MakeError("The mesh '{}' has no triangles.", Name);
    }
    TUniquePtr<MStaticMesh> Mesh(new MStaticMesh(*Device));
    Mesh->LodCount = LodCount;

    // Each image once, as a texture its materials share
    TArray<uint32> TextureOfImage;
    for (const FImage& Image : Images)
    {
        TextureOfImage.Add(0);
        if (Image.Pixels.IsEmpty())
        {
            continue;
        }
        TResult<TUniquePtr<MTexture>> Texture = CreateTexture(Image, Name);
        if (Texture.IsError())
        {
            FLog::Warning(LogRendering, "{}", Texture.GetError().Message);
            continue;
        }
        TextureOfImage.Last() = Texture.GetValue()->Image->TextureIndex;
        Mesh->Textures.Add(Texture.StealValue());
    }
    const auto TextureOf = [&TextureOfImage](int32 Image) { return TextureOfImage.IsValidIndex(Image) ? TextureOfImage[Image] : 0u; };

    // Image assets that materials name are shared with every mesh that names them, and kept while the mesh lives
    MStaticMesh& Made = *Mesh;
    const auto TextureOfAsset = [&FindAssetTexture, &Made](FAssetId Id, bool bSrgb)
    {
        const TSharedPtr<MTexture> Texture = Id.IsValid() && FindAssetTexture.IsSet() ? FindAssetTexture(Id, bSrgb) : TSharedPtr<MTexture>();
        if (!Texture.IsValid())
        {
            return 0u;
        }
        Made.AssetTextures.AddUnique(Texture);
        return Texture->Image->TextureIndex;
    };

    // One material slot per section, side by side, filled once; a layered material's layers take the slots after its own
    TArray<FGpuMaterial> Materials;
    for (const FMeshSection& Section : Data.Sections)
    {
        if (Section.Lod != 0)
        {
            continue;
        }
        const FMeshMaterial Material = Data.Materials.IsValidIndex(Section.Material) ? Data.Materials[Section.Material] : FMeshMaterial();
        Materials.Add(FGpuMaterial{
            .BaseColor = {Material.BaseColor.R, Material.BaseColor.G, Material.BaseColor.B, Material.BaseColor.A},
            .Emissive = {Material.Emissive.R, Material.Emissive.G, Material.Emissive.B},
            .AlphaCutoff = Material.AlphaCutoff,
            .Metallic = Material.Metallic,
            .Roughness = Material.Roughness,
            .NormalScale = Material.NormalScale,
            .OcclusionStrength = Material.OcclusionStrength,
            .BaseColorTexture = Material.ColorMap.IsValid() ? TextureOfAsset(Material.ColorMap, true) : TextureOf(Material.BaseColorImage),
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
        Mesh->Sections.Add(MStaticMesh::FSection{.FirstIndex = Section.FirstIndex, .IndexCount = Section.IndexCount, .Material = Slot, .bMasked = Material.AlphaCutoff > 0.0f, .bTwoSided = Material.bDoubleSided});
        Mesh->TriangleCount += static_cast<int32>(Section.IndexCount / 3);
    }

    const TArrayView<const FMeshVertex> FullVertices(Data.Vertices.GetData(), static_cast<int32>(VertexCount));
    const TArrayView<const uint32> FullIndices(Data.Indices.GetData(), IndexCount);
    const TArrayView<const FMeshTangent> FullTangents = Data.Tangents.Num() == Data.Vertices.Num() ? TArrayView<const FMeshTangent>(Data.Tangents.GetData(), static_cast<int32>(VertexCount)) : TArrayView<const FMeshTangent>();
    TResult<FMeshRange> Range = Device->AllocateMesh(FullVertices, FullTangents, FullIndices, Materials);
    if (Range.IsError())
    {
        return MakeError("Cannot place the mesh '{}' in GPU memory: {}", Name, Range.GetError().Message);
    }
    Mesh->Range = MakeUnique<FMeshRange>(Range.GetValue());
    for (MStaticMesh::FSection& Section : Mesh->Sections)
    {
        Section.Material += Mesh->Range->FirstMaterial;
    }
    if (LodCount > 1)
    {
        for (int32 Run = 0; Run < Full.Num(); ++Run)
        {
            for (int32 Level = 0; Level < LodCount; ++Level)
            {
                const FMeshSection& Section = *Levels[Level * Full.Num() + Run];
                Mesh->Lods.Add({.FirstIndex = Mesh->Range->FirstIndex + Section.FirstIndex, .IndexCount = Section.IndexCount, .Error = Level == 0 ? 0.0f : Data.LodErrors[Level]});
            }
        }
    }
    Mesh->Lights = Data.Lights;
    Mesh->BoundsMin = Data.BoundsMin;
    Mesh->BoundsMax = Data.BoundsMax;
    return Mesh;
}

void MRenderer::StartScene(const FSceneView& View)
{
    FVector2 Position;
    FVector2 Size;
    GetViewport(Position, Size);
    Size = {FMath::Max(Size.X, 1.0f), FMath::Max(Size.Y, 1.0f)};
    FDrawPass& Pass = DrawList->Passes.Last();
    SceneLods.Clear();
    Pass.Scene = FDrawScene{
        .View = View,
        .ViewProjection = GetViewProjection(View, Size),
        .ViewportPosition = Position,
        .ViewportSize = Size,
        .DeltaTime = FrameSeconds,
        .bShadowCache = bShadowCache,
        .LodError = LodError,
        .Meshes = {},
        .Lods = {},
        .Lights = {},
        .Shapes = {},
        .ProbePixel = {},
        .ProbeRequest = 0,
    };
}

FMatrix44 MRenderer::GetViewProjection(const FSceneView& View, FVector2 ViewportSize)
{
    // Without perspective, depth reaches both ways around the eye
    static constexpr float OrthographicDepth = 1000000.0f;
    FMatrix44 Projection;
    if (View.Projection == ECameraProjection::Perspective)
    {
        const float Aspect = FMath::Max(ViewportSize.X, 1.0f) / FMath::Max(ViewportSize.Y, 1.0f);
        Projection = FMatrix44::Perspective(FMath::DegreesToRadians(View.FieldOfView), Aspect, FMath::Max(View.NearClip, 0.01f));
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
        const float Height = 2.0f * Depth * std::tan(FMath::DegreesToRadians(View.FieldOfView) * 0.5f);
        return {Height * Aspect, Height};
    }

    // Without perspective, the view's shorter side shows ViewSize
    const float Shorter = FMath::Max(View.ViewSize, 1.0f);
    return Aspect >= 1.0f ? FVector2{Shorter * Aspect, Shorter} : FVector2{Shorter, Shorter / Aspect};
}

void MRenderer::DrawMesh(const MStaticMesh& Mesh, const FTransform& Transform, FColor Tint, bool bCastShadows, float EmissiveScale, int32 Cell, bool bMoved, uint32 Id)
{
    FDrawPass& Pass = DrawList->Passes.Last();
    if (!Pass.Scene.IsSet())
    {
        return;
    }
    FTransform Relative = Transform;
    Relative.Location = Transform.Location - Pass.Scene.GetValue().View.Eye;
    const FMatrix44 World = FMatrix44::FromTransform(Relative);
    const FLinearColor Multiply = FLinearColor::FromColor(Tint);
    // A rotation never mirrors, so only an odd number of negative scales does
    const bool bMirrored = Transform.Scale.X * Transform.Scale.Y * Transform.Scale.Z < 0.0f;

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
    // The mesh's levels of detail go into the scene once, with the first placement drawn
    FDrawScene& Scene = Pass.Scene.GetValue();
    int32 FirstLod = 0;
    if (Mesh.LodCount > 1)
    {
        const int32* Found = SceneLods.Find(&Mesh);
        FirstLod = Found != nullptr ? *Found : Scene.Lods.Num();
        if (Found == nullptr)
        {
            SceneLods.Add(&Mesh, FirstLod);
            Scene.Lods.Append(Mesh.Lods);
        }
    }
    for (int32 Run = 0; Run < Mesh.Sections.Num(); ++Run)
    {
        const MStaticMesh::FSection& Section = Mesh.Sections[Run];
        Scene.Meshes.Add(FDrawMesh{
            .Page = Mesh.Range->Page,
            .VertexOffset = static_cast<int32>(Mesh.Range->FirstVertex),
            .FirstIndex = Mesh.Range->FirstIndex + Section.FirstIndex,
            .IndexCount = Section.IndexCount,
            .FirstLod = FirstLod + Run * Mesh.LodCount,
            .LodCount = Mesh.LodCount,
            .World = World,
            .BoundsCenter = (Mesh.BoundsMin + Mesh.BoundsMax) * 0.5f,
            .BoundsRadius = (Mesh.BoundsMax - Mesh.BoundsMin).Length() * 0.5f,
            .Material = Section.Material,
            .Cell = static_cast<uint32>(FMath::Max(Cell, 0)),
            .Tint = Multiply,
            .EmissiveScale = EmissiveScale,
            .ShadowHash = bHashed ? HashCombine(HashCombine(Placed, Section.FirstIndex), Section.IndexCount) : 0,
            .bCastShadows = bCastShadows,
            .bMoved = bMoved,
            .Id = Id,
            .State = static_cast<uint8>((Section.bMasked ? FDrawMesh::StateMasked : 0) | (Section.bTwoSided ? FDrawMesh::StateTwoSided : 0) | (bMirrored ? FDrawMesh::StateMirrored : 0)),
        });
    }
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

void MRenderer::DrawPoint3D(const MTexture& Texture, const FVector& At, float Size, FColor Tint, EDepthTest DepthTest)
{
    AddShape(EShapeKind::Point, Texture.Image->TextureIndex, At, At, Tint, Size, DepthTest);
}

bool MRenderer::HasScene() const
{
    return !DrawList->Passes.IsEmpty() && DrawList->Passes.Last().Scene.IsSet();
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
        DrawList->Vertices.Add(FDrawVertex{.Position = Vertex.Position, .TextureCoordinate = Vertex.TextureCoordinate, .Color = GetViewColor(Vertex.Color, Batch), .Texture = TextureIndex});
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
    ViewMode = ESceneViewMode::Lit;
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
        DrawList->Vertices.Add(FDrawVertex{.Position = Corners[Corner], .TextureCoordinate = Coordinates[Corner], .Color = GetViewColor(Color, Batch), .Texture = Texture});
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
        if (Last.ViewportPosition == Position && Last.ViewportSize == Size && Last.FirstIndex + Last.IndexCount == NextIndex && Last.bLayers == bLayers)
        {
            return Last;
        }
    }
    Batches.Add(FDrawBatch{.ViewportPosition = Position, .ViewportSize = Size, .FirstIndex = NextIndex, .IndexCount = 0, .bLayers = bLayers});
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
            MeshDraws += Scene.Meshes.Num();
            ShapeDraws += Scene.Shapes.Num();
            EmptyScenes += MVulkanScene::IsEmpty(Scene) ? 1 : 0;
            for (const FDrawMesh& Mesh : Scene.Meshes)
            {
                MaskedDraws += (Mesh.State & FDrawMesh::StateMasked) != 0 ? 1 : 0;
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
