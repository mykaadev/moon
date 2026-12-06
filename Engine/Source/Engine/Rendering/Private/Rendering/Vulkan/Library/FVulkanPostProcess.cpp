#include "Rendering/Vulkan/Library/FVulkanPostProcess.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"

// The most images in the bloom chain, and the smallest side an image of it may have, in pixels
static constexpr int32 MaxBloomLevels = 7;
static constexpr uint32 SmallestBloomSide = 8;

void FVulkanPostProcess::RecordExposure(const FVulkanScenePass& Pass)
{
    const VkCommandBuffer Commands = Pass.Commands;
    const FDrawScene& Scene = *Pass.Scene;
    const FSceneView& View = Scene.View;
    FVulkanViewState& State = *Pass.State;
    const FVulkanImage& Light = *Pass.Images->Light;
    Pass.Frames->BeginZone(Commands, "GPU.Exposure");
    const FGpuAccess Measured[] = {{.Image = Pass.Images->Light.Get(), .Use = EGpuUse::ShaderRead}, {.Buffer = State.Exposure.Get(), .Use = EGpuUse::ShaderWrite}};
    FVulkanBarriers::Use(Commands, Pass.Frame, Measured);

    // Views that show their colors as they are keep the last exposure
    const ETonemapMode Tonemap = GetTonemapMode(View.ViewMode);
    if (Tonemap == ETonemapMode::Lit || Tonemap == ETonemapMode::FalseColor)
    {
        const FExposureConstants Exposure{
            .Exposure = State.Exposure->Address,
            .Texture = Light.TextureIndex,
            .DeltaTime = Scene.DeltaTime,
            .ManualEv100 = View.Exposure.ExposureValue,
            .Compensation = View.Exposure.Compensation,
            .Automatic = View.Exposure.bAutomatic ? 1u : 0u,
            .MinimumEv100 = View.Exposure.MinimumExposureValue,
            .MaximumEv100 = View.Exposure.MaximumExposureValue,
            .Speed = View.Exposure.AdaptationSpeed,
        };
        Pass.Pipelines->Bind(Commands, EScenePipeline::Exposure);
        Pass.Pipelines->PushConstants(Commands, &Exposure, sizeof(Exposure));
        vkCmdDispatch(Commands, 1, 1, 1);
    }

    // The light at the probe's pixel, in nits, for the CPU to read once the frame is done
    if (Scene.ProbePixel.IsSet())
    {
        FVulkanBuffer& Result = *State.ProbeResults[Pass.Slot];
        const FGpuAccess Probed[] = {{.Buffer = State.Exposure.Get(), .Use = EGpuUse::ShaderRead}, {.Buffer = &Result, .Use = EGpuUse::ShaderWrite}};
        FVulkanBarriers::Use(Commands, Pass.Frame, Probed);
        const FVector2 Pixel = Scene.ProbePixel.GetValue();
        const FProbeConstants Probe{
            .Exposure = State.Exposure->Address,
            .Result = Result.Address,
            .Texture = Light.TextureIndex,
            .X = static_cast<uint32>(FMath::Clamp(static_cast<int32>(Pixel.X), 0, static_cast<int32>(Pass.Size.width) - 1)),
            .Y = static_cast<uint32>(FMath::Clamp(static_cast<int32>(Pixel.Y), 0, static_cast<int32>(Pass.Size.height) - 1)),
            .Unused = 0,
        };
        Pass.Pipelines->Bind(Commands, EScenePipeline::Probe);
        Pass.Pipelines->PushConstants(Commands, &Probe, sizeof(Probe));
        vkCmdDispatch(Commands, 1, 1, 1);
        const FGpuAccess Read[] = {{.Buffer = &Result, .Use = EGpuUse::HostRead}};
        FVulkanBarriers::Use(Commands, Pass.Frame, Read);
        State.ProbePixels[Pass.Slot] = FVector2{static_cast<float>(Probe.X), static_cast<float>(Probe.Y)};
        State.ProbeRequests[Pass.Slot] = Scene.ProbeRequest;
    }
    Pass.Frames->EndZone(Commands);
}

void FVulkanPostProcess::RecordBloom(const FVulkanScenePass& Pass)
{
    if (!HasBloom(*Pass.Scene))
    {
        return;
    }
    const VkCommandBuffer Commands = Pass.Commands;
    FVulkanSceneImages& Images = *Pass.Images;
    Pass.Frames->BeginZone(Commands, "GPU.Bloom");
    ReserveBloom(*Pass.Device, Images);

    // Down: each image a filtered average of the one before, the first of the scene's light. Up: each image adds the blurred one below it
    const int32 Levels = Images.Bloom.Num();
    for (int32 Step = 0; Step < 2 * Levels - 1; ++Step)
    {
        const bool bDown = Step < Levels;
        const int32 Level = bDown ? Step : 2 * Levels - 2 - Step;
        FVulkanImage& Source = bDown ? (Level == 0 ? *Images.Light : *Images.Bloom[Level - 1]) : *Images.Bloom[Level + 1];
        FVulkanImage& Target = *Images.Bloom[Level];
        const FGpuAccess Used[] = {{.Image = &Source, .Use = EGpuUse::ShaderRead}, {.Image = &Target, .Use = EGpuUse::ColorTarget}};
        FVulkanBarriers::Use(Commands, Pass.Frame, Used);
        const FBloomConstants Constants{
            .SourceTexel = {1.0f / static_cast<float>(Source.Extent.width), 1.0f / static_cast<float>(Source.Extent.height)},
            .Source = Source.TextureIndex,
            .First = bDown && Level == 0 ? 1u : 0u,
        };
        DrawOver(Pass, Target, bDown ? EScenePipeline::Downsample : EScenePipeline::Upsample, Constants, !bDown);
    }
    if (Levels > 0)
    {
        const FGpuAccess Spread[] = {{.Image = Images.Bloom[0].Get(), .Use = EGpuUse::ShaderRead}};
        FVulkanBarriers::Use(Commands, Pass.Frame, Spread);
    }
    Pass.Frames->EndZone(Commands);
}

void FVulkanPostProcess::DrawTonemap(const FVulkanScenePass& Pass)
{
    const FDrawScene& Scene = *Pass.Scene;
    const FVulkanSceneImages& Images = *Pass.Images;
    const FVector2 Size{FMath::Max(Scene.ViewportSize.X, 1.0f), FMath::Max(Scene.ViewportSize.Y, 1.0f)};
    const VkViewport Viewport{Scene.ViewportPosition.X, Scene.ViewportPosition.Y, Size.X, Size.Y, 0.0f, 1.0f};
    const VkRect2D Scissor{{static_cast<int32>(FMath::Max(Scene.ViewportPosition.X, 0.0f)), static_cast<int32>(FMath::Max(Scene.ViewportPosition.Y, 0.0f))}, Pass.Size};
    vkCmdSetViewport(Pass.Commands, 0, 1, &Viewport);
    vkCmdSetScissor(Pass.Commands, 0, 1, &Scissor);
    const bool bBloom = HasBloom(Scene) && !Images.Bloom.IsEmpty();
    const FTonemapConstants Constants{
        .Exposure = Pass.State->Exposure->Address,
        .Texture = Images.Light->TextureIndex,
        .Tonemapper = Scene.View.Exposure.Tonemapper == ETonemapper::AgX ? 0u : 1u,
        .Bloom = bBloom ? Images.Bloom[0]->TextureIndex : 0u,
        .BloomLevels = static_cast<uint32>(Images.Bloom.Num()),
        .BloomIntensity = FMath::Clamp(Scene.View.BloomIntensity, 0.0f, 1.0f),
        .ViewMode = GetTonemapMode(Scene.View.ViewMode),
    };
    Pass.Pipelines->Bind(Pass.Commands, EScenePipeline::Tonemap);
    Pass.Pipelines->PushConstants(Pass.Commands, &Constants, sizeof(Constants));
    vkCmdDraw(Pass.Commands, 3, 1, 0, 0);
    Pass.Frames->CountDraws(1);
}

void FVulkanPostProcess::ReadProbes(MVulkanDevice& Device, TMap<uint64, FVulkanViewState>& Views, int32 Slot)
{
    for (auto& [Key, State] : Views)
    {
        if (!State.ProbePixels[Slot].IsSet() || !State.ProbeResults[Slot].IsValid())
        {
            continue;
        }
        const FVulkanBuffer& Buffer = *State.ProbeResults[Slot];
        Device.InvalidateBuffer(Buffer);
        const FProbeResult Result = *static_cast<const FProbeResult*>(Buffer.Mapped);

        // A light meter's exposure value for a luminance L in nits is log2(L * 100 / 12.5)
        FLightProbe Probe;
        Probe.Pixel = State.ProbePixels[Slot].GetValue();
        Probe.Light = {Result.Light[0], Result.Light[1], Result.Light[2], Result.Light[3]};
        Probe.Luminance = 0.2126f * Result.Light[0] + 0.7152f * Result.Light[1] + 0.0722f * Result.Light[2];
        Probe.Ev100 = FMath::Log2(FMath::Max(Probe.Luminance, 1.0e-10f) * 8.0f);
        Probe.Stops = FMath::Log2(FMath::Max(Probe.Luminance * Result.Exposure, 1.0e-10f) / 0.18f);
        Probe.ViewEv100 = FMath::Log2(1.0f / (1.2f * FMath::Max(Result.Exposure, 1.0e-30f)));
        Probe.Request = State.ProbeRequests[Slot];
        State.Probe = Probe;
        State.ProbePixels[Slot].Reset();
    }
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
    case ESceneViewMode::ShadowCascades:
    case ESceneViewMode::ShadowRegions:
    case ESceneViewMode::Moved:
    case ESceneViewMode::Lod:
    case ESceneViewMode::Uploaded:
    case ESceneViewMode::Occlusion:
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
    for (int32 Level = 0; Level < MaxBloomLevels && (FMath::Min(Size.width, Size.height) >> (Level + 1)) >= SmallestBloomSide; ++Level)
    {
        const uint32 Width = FMath::Max(Size.width >> (Level + 1), 1u);
        const uint32 Height = FMath::Max(Size.height >> (Level + 1), 1u);
        TResult<TUniquePtr<FVulkanImage>> Image = Device.CreateImage(Width, Height, MVulkanScenePipelines::LightFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, "Bloom");
        ENGINE_CHECKF(Image.IsOk(), "{}", Image.GetError().Message);
        Images.Bloom.Add(Image.StealValue());
        Device.AddTexture(*Images.Bloom.Last());
    }
}

void FVulkanPostProcess::DrawOver(const FVulkanScenePass& Pass, FVulkanImage& Target, EScenePipeline Pipeline, const FBloomConstants& Constants, bool bLoad)
{
    const VkCommandBuffer Commands = Pass.Commands;
    const VkRenderingAttachmentInfo Attachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = Target.View,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = bLoad ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
    };
    const VkRenderingInfo Rendering{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {{0, 0}, Target.Extent},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &Attachment,
    };
    vkCmdBeginRendering(Commands, &Rendering);
    const VkViewport Viewport{0.0f, 0.0f, static_cast<float>(Target.Extent.width), static_cast<float>(Target.Extent.height), 0.0f, 1.0f};
    const VkRect2D Scissor{{0, 0}, Target.Extent};
    vkCmdSetViewport(Commands, 0, 1, &Viewport);
    vkCmdSetScissor(Commands, 0, 1, &Scissor);
    Pass.Pipelines->Bind(Commands, Pipeline);
    Pass.Pipelines->PushConstants(Commands, &Constants, sizeof(Constants));
    vkCmdDraw(Commands, 3, 1, 0, 0);
    Pass.Frames->CountDraws(1);
    vkCmdEndRendering(Commands);
}
