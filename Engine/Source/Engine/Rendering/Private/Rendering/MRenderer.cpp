#include "Rendering/MRenderer.h"

#include "Images/Data/FImage.h"
#include "Platform/MWindow.h"
#include "Profiling/Library/FTrace.h"
#include "Rendering/Data/FDrawList.h"
#include "Rendering/Data/FRenderSettings.h"
#include "Rendering/Library/FLightCulling.h"
#include "Rendering/MInstanceScene.h"
#include "Rendering/MShaderReloader.h"
#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanAssetStore.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/MVulkanScene.h"
#include "Rendering/Vulkan/MVulkanSwapchain.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"
#include "Settings/MSettings.h"

#include <SDL3/SDL.h>
#include <imgui_impl_vulkan.h>

static constexpr FLogCategory LogRendering{"Rendering"};

TResult<TUniquePtr<MRenderer>> MRenderer::Create(
    const MWindow& Window, const MRenderViews& Views, MSettings& Settings, bool bValidation)
{
    TUniquePtr<MRenderer> Renderer(new MRenderer(Window, Views));
    Renderer->Settings = &Settings;
    const bool bShows = (SDL_GetWindowFlags(Window.GetPlatformHandle()) & SDL_WINDOW_VULKAN) != 0;
    TResult<TUniquePtr<MVulkanDevice>> Device =
        MVulkanDevice::Create(bShows ? Window.GetPlatformHandle() : nullptr, bValidation);
    ENGINE_RETURN_IF_ERROR(Device);
    Renderer->Device = Device.StealValue();
    TResult<TUniquePtr<MVulkanAssetStore>> Store = MVulkanAssetStore::Create(*Renderer->Device);
    ENGINE_RETURN_IF_ERROR(Store);
    Renderer->Store = Store.StealValue();
    if (bShows)
    {
        Renderer->Swapchain = MakeUnique<MVulkanSwapchain>(*Renderer->Device);
    }
    Renderer->ApplySettings();
    TResult<TUniquePtr<MVulkanFrames>> Frames = MVulkanFrames::Create(
        *Renderer->Device, *Renderer->Store, Renderer->Swapchain.Get());
    ENGINE_RETURN_IF_ERROR(Frames);
    Renderer->Frames = Frames.StealValue();

    // The first texture is plain white: the texture of shapes
    FImage WhitePixel;
    WhitePixel.Width = 1;
    WhitePixel.Height = 1;
    WhitePixel.Pixels = {255, 255, 255, 255};
    TResult<TUniquePtr<MTexture>> White = Renderer->CreateTexture(WhitePixel, "White");
    ENGINE_RETURN_IF_ERROR(White);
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
    MRenderer* const Listener = Renderer.Get();
    Settings.AddOnStructChanged(Listener, [Listener](const FStructInfo& Struct)
    {
        if (&Struct == &FReflection::GetStruct<FRenderSettings>())
        {
            Listener->ApplySettings();
        }
    });
    return Renderer;
}

MRenderer::MRenderer(const MWindow& InWindow, const MRenderViews& InViews) : Window(InWindow), Views(InViews), DrawList(MakeUnique<FDrawList>())
{
}

MRenderer::~MRenderer()
{
    Settings->RemoveOnStructChanged(this);
    InstanceScenes.Clear();
    ReleasedScenes.Clear();
    ShaderReloader.Reset();
    Frames.Reset();
    Swapchain.Reset();
    White.Reset();
    Store.Reset();
    Device.Reset();
}

bool MRenderer::IsVSync() const
{
    return Settings->Get<FRenderSettings>().bVSync;
}

void MRenderer::ApplySettings()
{
    const FRenderSettings& Values = Settings->Get<FRenderSettings>();
    bShadowCache = Values.bShadowCache;
    bOcclusionCulling = Values.bOcclusionCulling;
    LodError = FMath::Max(Values.LodError, 0.0f);
    if (Swapchain.IsValid())
    {
        Swapchain->SetVSync(Values.bVSync);
    }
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

FVector2 MRenderer::GetOutputSize() const
{
    return GetViewport().Size;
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
    Viewport.Reset();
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
    ENGINE_TRACE_COUNTER("Render.Meshes", Stats.MeshDraws);
    [[maybe_unused]] int64 TextureBytes = 0;
    for (const auto& [Serial, Texture] : Store->GetResidentTextures())
    {
        TextureBytes += Texture.Bytes;
    }
    ENGINE_TRACE_COUNTER("Render.TextureMemory", static_cast<double>(TextureBytes) / (1024.0 * 1024.0));
    ENGINE_TRACE_COUNTER("Render.Shapes", Stats.ShapeDraws);
    ENGINE_TRACE_COUNTER("Render.Scenes.Empty", Stats.EmptyScenes);
    ENGINE_TRACE_COUNTER("Render.MaskedDraws", Stats.MaskedDraws);
    ENGINE_TRACE_COUNTER("Render.Lights.Visible", Stats.VisibleLights);
    ENGINE_TRACE_COUNTER("Render.Lights.Dropped", Stats.DroppedLights);
    ENGINE_TRACE_COUNTER("Render.Materials", Store->GetMaterialBytes());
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
    Viewport = FViewportArea{.Position = Position, .Size = {FMath::Max(Size.X, 1.0f), FMath::Max(Size.Y, 1.0f)}};
}

void MRenderer::ResetViewport()
{
    Viewport.Reset();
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

MRenderer::FViewportArea MRenderer::GetViewport() const
{
    if (Target != nullptr)
    {
        return {.Position = FVector2::Zero(), .Size = Target->GetSize()};
    }
    if (Viewport.IsSet())
    {
        return Viewport.GetValue();
    }
    if (const TOptional<VkExtent2D> Extent = Frames->GetFrameSize(); Extent.IsSet())
    {
        return {.Position = FVector2::Zero(),
            .Size = {static_cast<float>(Extent.GetValue().width), static_cast<float>(Extent.GetValue().height)}};
    }
    return {.Position = FVector2::Zero(), .Size = Window.GetSizeInPixels()};
}

void MRenderer::Submit(bool bReadBack)
{
    Stats = {};
    for (FDrawPass& Pass : DrawList->Passes)
    {
        if (Pass.Scene.IsSet())
        {
            FDrawScene& Scene = Pass.Scene.GetValue();
            Stats.MeshDraws += Scene.Instances->GetSectionCount();
            Stats.ShapeDraws += Scene.Shapes.Num();
            Stats.EmptyScenes += MVulkanScene::IsEmpty(Scene) ? 1 : 0;
            for (const MInstanceScene::FBatch& Batch : Scene.Instances->GetBatches())
            {
                Stats.MaskedDraws += (Batch.Run.State & MInstanceScene::StateMasked) != 0 ? Batch.Count : 0;
            }

            // Each view keeps the lights that reach into it, as many as its budget allows
            int32 Dropped = 0;
            FLightCulling::Select(Scene.Lights, Scene.ViewProjection.GetViewPlanes(), Dropped);
            Stats.VisibleLights += Scene.Lights.Num();
            Stats.DroppedLights += Dropped;
        }
    }
    Frames->Submit(*DrawList, UI, bReadBack);
    bSubmitted = true;
}
