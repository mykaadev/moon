#include "Rendering/Vulkan/Library/FVulkanPostProcess.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Library/FPostProcessScenes.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/MGpuZone.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"

#include <cstring>

// The most images in the bloom chain, and the smallest side an image of it may have, in pixels
static constexpr int32 MaxBloomLevels = 7;
static constexpr uint32 SmallestBloomSide = 8;

void FVulkanPostProcess::RecordExposure(FVulkanScenePass& Pass)
{
    const VkCommandBuffer Commands = Pass.Commands;
    const FDrawScene& Scene = *Pass.Scene;
    const FSceneView& View = Scene.View;
    FVulkanViewState& State = *Pass.State;
    FVulkanImage& Light = Pass.GetLight();
    const MGpuZone Zone(*Pass.Frames, Commands, "GPU.Exposure");
    const FGpuAccess Measured[] = {
        FGpuAccess(Light, EGpuUse::ShaderRead), FGpuAccess(*State.Exposure, EGpuUse::ShaderWrite)};
    FVulkanBarriers::Use(Commands, Pass.Frame, Measured);

    // Views that show their colors as they are keep the last exposure
    const ETonemapMode Tonemap = GetTonemapMode(View.ViewMode);
    if (Tonemap == ETonemapMode::Lit || Tonemap == ETonemapMode::FalseColor)
    {
        FExposureConstants Exposure;
        Exposure.Exposure = State.Exposure->Address;
        Exposure.Texture = Light.TextureIndex;
        Exposure.DeltaTime = Scene.DeltaTime;
        Exposure.ManualEv100 = View.Exposure.ExposureValue;
        Exposure.Compensation = View.Exposure.Compensation;
        Exposure.Automatic = View.Exposure.bAutomatic ? 1u : 0u;
        Exposure.MinimumEv100 = View.Exposure.MinimumExposureValue;
        Exposure.MaximumEv100 = View.Exposure.MaximumExposureValue;
        Exposure.Speed = View.Exposure.AdaptationSpeed;
        FVulkanSceneDraws::Dispatch(Pass, EScenePipeline::Exposure, Exposure);
    }

    // The light at the probe's pixel, in nits, for the CPU to read once the frame is done
    if (Scene.ProbePixel.IsSet())
    {
        FVulkanBuffer& Result = *Pass.GetSlot().ProbeResult;
        const FGpuAccess Probed[] = {
            FGpuAccess(*State.Exposure, EGpuUse::ShaderRead), FGpuAccess(Result, EGpuUse::ShaderWrite)};
        FVulkanBarriers::Use(Commands, Pass.Frame, Probed);
        const FVector2 Pixel = Scene.ProbePixel.GetValue();
        FProbeConstants Probe;
        Probe.Exposure = State.Exposure->Address;
        Probe.Result = Result.Address;
        Probe.Texture = Light.TextureIndex;
        Probe.X = static_cast<uint32>(
            FMath::Clamp(static_cast<int32>(Pixel.X), 0, static_cast<int32>(Pass.Size.width) - 1));
        Probe.Y = static_cast<uint32>(
            FMath::Clamp(static_cast<int32>(Pixel.Y), 0, static_cast<int32>(Pass.Size.height) - 1));
        FVulkanSceneDraws::Dispatch(Pass, EScenePipeline::Probe, Probe);
        FVulkanBarriers::Use(Commands, Pass.Frame, FGpuAccess(Result, EGpuUse::HostRead));
        Pass.GetSlot().ProbePixel = FVector2(static_cast<float>(Probe.X), static_cast<float>(Probe.Y));
        Pass.GetSlot().ProbeRequest = Scene.ProbeRequest;
    }
}

void FVulkanPostProcess::RecordBloom(FVulkanScenePass& Pass)
{
    if (!HasBloom(*Pass.Scene))
    {
        return;
    }
    const VkCommandBuffer Commands = Pass.Commands;
    FVulkanSceneImages& Images = *Pass.Images;
    const MGpuZone Zone(*Pass.Frames, Commands, "GPU.Bloom");
    ReserveBloom(*Pass.Device, Images);

    // Down: each image averages the one before it. Up: each image adds the blurred one below
    const int32 Levels = Images.Bloom.Num();
    for (int32 Step = 0; Step < 2 * Levels - 1; ++Step)
    {
        const bool bDown = Step < Levels;
        const int32 Level = bDown ? Step : 2 * Levels - 2 - Step;
        FVulkanImage& Source =
            bDown ? (Level == 0 ? Pass.GetLight() : *Images.Bloom[Level - 1]) : *Images.Bloom[Level + 1];
        FVulkanImage& Target = *Images.Bloom[Level];
        const FGpuAccess Used[] = {
            FGpuAccess(Source, EGpuUse::ShaderRead), FGpuAccess(Target, EGpuUse::ColorTarget)};
        FVulkanBarriers::Use(Commands, Pass.Frame, Used);
        FBloomConstants Constants;
        Constants.SourceTexel = FVector2(
            1.0f / static_cast<float>(Source.Extent.width), 1.0f / static_cast<float>(Source.Extent.height));
        Constants.Source = Source.TextureIndex;
        Constants.First = bDown && Level == 0 ? 1u : 0u;
        const EScenePipeline Pipeline = bDown ? EScenePipeline::Downsample : EScenePipeline::Upsample;
        FVulkanSceneDraws::DrawOver(Pass, Target, Pipeline, Constants, !bDown);
    }
    if (Levels > 0)
    {
        FVulkanBarriers::Use(Commands, Pass.Frame, FGpuAccess(*Images.Bloom[0], EGpuUse::ShaderRead));
    }
}

void FVulkanPostProcess::RecordPostProcesses(FVulkanScenePass& Pass)
{
    const int32 Count = CountPostProcesses(Pass);
    if (Count == 0)
    {
        return;
    }
    const VkCommandBuffer Commands = Pass.Commands;
    FVulkanSceneImages& Images = *Pass.Images;
    const MGpuZone Zone(*Pass.Frames, Commands, "GPU.PostProcess");
    ReservePost(*Pass.Device, Images);

    // The tonemapped picture first; then each pass reads the last picture and writes the other image
    FVulkanBarriers::Use(Commands, Pass.Frame, FGpuAccess(*Images.Post[0], EGpuUse::ColorTarget));
    FVulkanSceneDraws::DrawOver(Pass, *Images.Post[0], EScenePipeline::TonemapImage, GetTonemapConstants(Pass), false);
    int32 Done = 0;
    VkDeviceAddress Scene = 0;
    for (const FPostProcessRun& Run : Pass.Scene->View.PostProcesses)
    {
        if (!HasPipeline(Pass, Run))
        {
            continue;
        }
        FVulkanImage& Source = *Images.Post[Done % 2];
        FVulkanImage& Target = *Images.Post[(Done + 1) % 2];
        const FGpuAccess Used[] = {FGpuAccess(Source, EGpuUse::ShaderRead), FGpuAccess(Target, EGpuUse::ColorTarget)};
        FVulkanBarriers::Use(Commands, Pass.Frame, Used);

        // Written once for the first pass that reads depth; the others keep address 0
        const bool bReadsDepth = Pass.Pipelines->ReadsDepth(Run.Pass);
        if (bReadsDepth && Scene == 0)
        {
            Scene = WriteScene(Pass);
        }
        FPostProcessConstants Constants;
        Constants.Input.Texture = Source.TextureIndex;
        Constants.Input.Frame = static_cast<uint32>(Pass.Frame);
        Constants.Input.Size =
            FVector2(static_cast<float>(Source.Extent.width), static_cast<float>(Source.Extent.height));
        Constants.Input.Scene = bReadsDepth ? Scene : 0;
        Constants.Parameters = Run.Parameters;
        FVulkanSceneDraws::DrawPostProcess(Pass, Target, Run.Pass, Constants);
        ++Done;
    }
    FVulkanBarriers::Use(Commands, Pass.Frame, FGpuAccess(*Images.Post[Done % 2], EGpuUse::ShaderRead));
}

void FVulkanPostProcess::DrawTonemap(FVulkanScenePass& Pass)
{
    const FVulkanSceneImages& Images = *Pass.Images;
    FVulkanSceneDraws::SetSceneViewport(Pass);

    // With post processes, their last picture is already tonemapped
    if (const int32 Count = CountPostProcesses(Pass); Count > 0 && Images.Post[Count % 2].IsValid())
    {
        const FVulkanImage& Last = *Images.Post[Count % 2];
        FPostProcessInput Input;
        Input.Texture = Last.TextureIndex;
        Input.Frame = static_cast<uint32>(Pass.Frame);
        Input.Size = FVector2(static_cast<float>(Last.Extent.width), static_cast<float>(Last.Extent.height));
        FVulkanSceneDraws::Draw(Pass, EScenePipeline::PostComposite, Input);
        return;
    }
    FVulkanSceneDraws::Draw(Pass, EScenePipeline::Tonemap, GetTonemapConstants(Pass));
}

FTonemapConstants FVulkanPostProcess::GetTonemapConstants(const FVulkanScenePass& Pass)
{
    const FDrawScene& Scene = *Pass.Scene;
    const FVulkanSceneImages& Images = *Pass.Images;
    const bool bBloom = HasBloom(Scene) && !Images.Bloom.IsEmpty();
    FTonemapConstants Constants;
    Constants.Exposure = Pass.State->Exposure->Address;
    const bool bHistory = Scene.View.ViewMode == ESceneViewMode::History && Pass.State->bSmoothed;
    Constants.Texture = bHistory ? Images.HistoryView->TextureIndex : Pass.GetLight().TextureIndex;
    Constants.Tonemapper = Scene.View.Exposure.Tonemapper == ETonemapper::AgX ? 0u : 1u;
    Constants.Bloom = bBloom ? Images.Bloom[0]->TextureIndex : 0u;
    Constants.BloomLevels = static_cast<uint32>(Images.Bloom.Num());
    Constants.BloomIntensity = FMath::Clamp(Scene.View.BloomIntensity, 0.0f, 1.0f);
    Constants.ViewMode = GetTonemapMode(Scene.View.ViewMode);
    return Constants;
}

int32 FVulkanPostProcess::CountPostProcesses(const FVulkanScenePass& Pass)
{
    const FSceneView& View = Pass.Scene->View;
    if (View.ViewMode != ESceneViewMode::Lit)
    {
        return 0;
    }
    int32 Count = 0;
    for (const FPostProcessRun& Run : View.PostProcesses)
    {
        Count += HasPipeline(Pass, Run) ? 1 : 0;
    }
    return Count;
}

bool FVulkanPostProcess::HasPipeline(const FVulkanScenePass& Pass, const FPostProcessRun& Run)
{
    return Run.Pass >= 0 && Run.Pass < Pass.Pipelines->GetPostProcessCount();
}

VkDeviceAddress FVulkanPostProcess::WriteScene(FVulkanScenePass& Pass)
{
    const FPostProcessScene Scene = FPostProcessScenes::Make(
        Pass.Scene->View, Pass.Images->Depth->TextureIndex, Pass.GetViewSize(), Pass.GetShift());
    TUniquePtr<FVulkanBuffer>& Buffer = Pass.GetSlot().PostProcessScene;
    Pass.Device->ReserveBuffer(Buffer, sizeof(Scene), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Post process scene");
    std::memcpy(Buffer->Mapped, &Scene, sizeof(Scene));
    Pass.Device->FlushBuffer(*Buffer);
    return Buffer->Address;
}

void FVulkanPostProcess::ReservePost(MVulkanDevice& Device, FVulkanSceneImages& Images)
{
    for (TUniquePtr<FVulkanImage>& Picture : Images.Post)
    {
        if (!Picture.IsValid())
        {
            Picture = Device.MakeTarget(Images.Light->Extent, MVulkanFrames::ColorFormat, "Post process");
        }
    }
}

void FVulkanPostProcess::ReadProbe(MVulkanDevice& Device, FVulkanViewSlot& InFlight, TOptional<FLightProbe>& OutProbe)
{
    if (!InFlight.ProbePixel.IsSet() || !InFlight.ProbeResult.IsValid())
    {
        return;
    }
    const FVulkanBuffer& Buffer = *InFlight.ProbeResult;
    Device.InvalidateBuffer(Buffer);
    FProbeResult Result;
    std::memcpy(&Result, Buffer.Mapped, sizeof(Result));

    // A light meter's exposure value for a luminance L in nits is log2(L * 100 / 12.5)
    FLightProbe Probe;
    Probe.Pixel = InFlight.ProbePixel.GetValue();
    Probe.Light = Result.Light;
    Probe.Luminance = 0.2126f * Result.Light.R + 0.7152f * Result.Light.G + 0.0722f * Result.Light.B;
    Probe.Ev100 = FMath::Log2(FMath::Max(Probe.Luminance, 1.0e-10f) * 8.0f);
    Probe.Stops = FMath::Log2(FMath::Max(Probe.Luminance * Result.Exposure, 1.0e-10f) / 0.18f);
    Probe.ViewEv100 = FExposureState::ToEv100(FMath::Max(Result.Exposure, 1.0e-30f));
    Probe.Request = InFlight.ProbeRequest;
    OutProbe = Probe;
    InFlight.ProbePixel.Reset();
}

ETonemapMode FVulkanPostProcess::GetTonemapMode(ESceneViewMode Mode)
{
    switch (Mode)
    {
    case ESceneViewMode::Lit:
    case ESceneViewMode::Lighting:
        return ETonemapMode::Lit;
    case ESceneViewMode::ExposureFalseColor:
        return ETonemapMode::FalseColor;
    case ESceneViewMode::Unlit:
    case ESceneViewMode::Wireframe:
        return ETonemapMode::Raw;
    case ESceneViewMode::Complexity:
    case ESceneViewMode::Draws:
    case ESceneViewMode::Instances:
    case ESceneViewMode::MipLevels:
    case ESceneViewMode::ShadowLevels:
    case ESceneViewMode::ShadowUpdates:
    case ESceneViewMode::ShadowPages:
    case ESceneViewMode::Moved:
    case ESceneViewMode::ClusterLevels:
    case ESceneViewMode::Uploaded:
    case ESceneViewMode::Occlusion:
    case ESceneViewMode::LightCells:
    case ESceneViewMode::Clusters:
    case ESceneViewMode::ClusterCull:
    case ESceneViewMode::DetailError:
    case ESceneViewMode::ClusterBlocks:
    case ESceneViewMode::Velocity:
    case ESceneViewMode::History:
    case ESceneViewMode::Overdraw:
    case ESceneViewMode::Triangles:
        return ETonemapMode::Display;
    }
    return ETonemapMode::Lit;
}

bool FVulkanPostProcess::HasBloom(const FDrawScene& Scene)
{
    return Scene.View.BloomIntensity > 0.0f && Scene.View.ViewMode == ESceneViewMode::Lit;
}

void FVulkanPostProcess::ReserveBloom(MVulkanDevice& Device, FVulkanSceneImages& Images)
{
    if (!Images.Bloom.IsEmpty())
    {
        return;
    }

    // Halving until the smaller side would fall below the smallest the chain keeps
    const VkExtent2D Size = Images.Light->Extent;
    for (int32 Level = 0;
        Level < MaxBloomLevels && (FMath::Min(Size.width, Size.height) >> (Level + 1)) >= SmallestBloomSide; ++Level)
    {
        const VkExtent2D Half =
            VkExtent2D(FMath::Max(Size.width >> (Level + 1), 1u), FMath::Max(Size.height >> (Level + 1), 1u));
        Images.Bloom.Add(Device.MakeTarget(Half, MVulkanScenePipelines::LightFormat, "Bloom"));
    }
}
