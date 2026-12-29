#include "Rendering/Objects/MRenderer.h"

#include "Assets/Images/Types/FImage.h"
#include "Core/Profiling/Libraries/LTraceLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Platform/Objects/MWindow.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Libraries/LLightCullingLibrary.h"
#include "Rendering/Libraries/LLightGridsLibrary.h"
#include "Rendering/Objects/MInstanceScene.h"
#include "Rendering/Objects/MShaderReloader.h"
#include "Rendering/Registries/MDetailRulesRegistry.h"
#include "Rendering/Registries/MPostProcessRegistry.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Types/FRenderSettings.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Objects/MVulkanScene.h"
#include "Rendering/Vulkan/Objects/MVulkanSwapchain.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include <SDL3/SDL.h>
#include <imgui_impl_vulkan.h>

static constexpr FLogCategory LogRendering = FLogCategory("Rendering");

TResult<TUniquePtr<MRenderer>> MRenderer::Create(
    const MWindow& Window, MSettingRegistry& Settings, const MDetailRulesRegistry& Rules, bool bValidation)
{
    ENGINE_CHECKF(!Rules.GetAll().IsEmpty() && Rules.GetAll().Num() <= MDetailRulesRegistry::MaxRules,
        "There must be 1 to {} detail rules, and there are {}.", MDetailRulesRegistry::MaxRules, Rules.GetAll().Num());
    TUniquePtr<MRenderer> Renderer(new MRenderer(Window));
    Renderer->Settings = &Settings;
    Renderer->DetailRules = &Rules;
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
    TResult<TUniquePtr<ATextureAsset>> White = Renderer->CreateTexture(WhitePixel, "White");
    ENGINE_RETURN_IF_ERROR(White);
    Renderer->White = White.StealValue();

#if !ENGINE_BUILD_SHIPPING
    if (!MShaderReloader::GetEngineShaderDirectory().IsEmpty())
    {
        TResult<TUniquePtr<MShaderReloader>> Reloader =
            MShaderReloader::Create(MShaderReloader::GetEngineShaderDirectory(), MShaderReloader::GetEngineCompiler());
        if (Reloader.IsError())
        {
            LLogLibrary::Warning(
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
        if (&Struct == &LReflectionLibrary::GetStruct<FRenderSettings>())
        {
            Listener->ApplySettings();
        }
    });
    return Renderer;
}

MRenderer::MRenderer(const MWindow& InWindow) : Window(InWindow), DrawList(MakeUnique<FDrawList>())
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

TResult<void> MRenderer::AddPostProcesses(const MPostProcessRegistry& PostProcesses)
{
    for (const FPostProcessDesc& Desc : PostProcesses.GetAll())
    {
        ENGINE_RETURN_IF_ERROR(Frames->AddPostProcess(Desc));
    }
    return {};
}

bool MRenderer::IsVSync() const
{
    return Settings->GetSettings<FRenderSettings>().bVSync;
}

void MRenderer::ApplySettings()
{
    const FRenderSettings& Values = Settings->GetSettings<FRenderSettings>();
    bShadowCache = Values.bShadowCache;
    bFastClouds = Values.bFastClouds;
    bOcclusionCulling = Values.bOcclusionCulling;
    bVisibilityBuffer = Values.bVisibilityBuffer;
    bAntiAliasing = Values.bAntiAliasing;
    MostClusters = LMathLibrary::Max(Values.MostClusters, 0);
    DetailError = LMathLibrary::Max(Values.DetailError, 0.0f);
    if (Swapchain.IsValid())
    {
        Swapchain->SetVSync(Values.bVSync);
    }
}

void MRenderer::SetRenderTarget(ATextureAsset* InTarget)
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
        VkExtent2D(static_cast<uint32>(LMathLibrary::Max(Pixels.X, 1.0f)), static_cast<uint32>(LMathLibrary::Max(Pixels.Y, 1.0f))));
    ViewMode = ESceneViewMode::Lit;
    ReleasedScenes.Clear();
    FrameSeconds = DeltaTime;
    if (ShaderReloader.IsValid())
    {
        for (const MShaderReloader::FCompiled& Shader : ShaderReloader->Update())
        {
            if (const TResult<void> Reloaded = Frames->ReloadShader(Shader.Name, Shader.Spirv); Reloaded.IsError())
            {
                LLogLibrary::Error(LogRendering, "{}", Reloaded.GetError().Message);
            }
            else
            {
                LLogLibrary::Info(LogRendering, "Reloaded the shader {}.", Shader.Name);
            }
        }
    }
    DrawList->Vertices.Clear();
    DrawList->Indices.Clear();
    DrawList->Passes.Clear();
    DrawList->FlatLights.Clear();
    DrawList->FlatDistances.Clear();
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
    ENGINE_TRACE_COUNTER("Render.Lights.MostInCell", Stats.MostLightsInCell);
    ENGINE_TRACE_COUNTER("Render.Lights.FullCells", Stats.FullLightCells);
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
    Viewport = FViewportArea(Position, FVector2(LMathLibrary::Max(Size.X, 1.0f), LMathLibrary::Max(Size.Y, 1.0f)));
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
    FDrawPass& Pass = DrawList->Passes.Emplace();
    Pass.Target = Image;
    Pass.Clear = Clear;
}

MRenderer::FViewportArea MRenderer::GetViewport() const
{
    if (Target != nullptr)
    {
        return FViewportArea(FVector2::Zero(), Target->GetSize());
    }
    if (Viewport.IsSet())
    {
        return Viewport.GetValue();
    }
    if (const TOptional<VkExtent2D> Extent = Frames->GetFrameSize(); Extent.IsSet())
    {
        const FVector2 Size(static_cast<float>(Extent.GetValue().width), static_cast<float>(Extent.GetValue().height));
        return FViewportArea(FVector2::Zero(), Size);
    }
    return FViewportArea(FVector2::Zero(), Window.GetSizeInPixels());
}

void MRenderer::Submit(bool bReadBack)
{
    Stats = {};
    for (const TUniquePtr<MInstanceScene>& Instances : InstanceScenes)
    {
        if (Instances.IsValid() && !Instances->GetPosedSlots().IsEmpty())
        {
            FitPoses(*Instances);
        }
    }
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

            // Each view keeps the lights that reach into it, sorted into the cells of its grid
            int32 Dropped = 0;
            LLightCullingLibrary::Select(Scene.Lights, Scene.ViewProjection.GetViewPlanes(), Dropped);
            Stats.VisibleLights += Scene.Lights.Num();
            Stats.DroppedLights += Dropped;
            Scene.LightGrid = LLightGridsLibrary::Build(
                Scene.Lights, Scene.ViewProjection, Scene.View.GetForward(), Scene.View.IsPerspective());
            Stats.MostLightsInCell = LMathLibrary::Max(Stats.MostLightsInCell, Scene.LightGrid.MostInCell);
            Stats.FullLightCells += Scene.LightGrid.FullCells;
        }
    }
    Frames->Submit(*DrawList, UI, bReadBack);
    bSubmitted = true;
}
