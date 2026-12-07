#include "Rendering/Vulkan/MVulkanScene.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanCulling.h"
#include "Rendering/Vulkan/Library/FVulkanMeshPass.h"
#include "Rendering/Vulkan/Library/FVulkanPostProcess.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/Library/FVulkanShadows.h"
#include "Rendering/Vulkan/Library/FVulkanShapes.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

TResult<TUniquePtr<MVulkanScene>> MVulkanScene::Create(MVulkanDevice& InDevice)
{
    TResult<TUniquePtr<MVulkanScenePipelines>> Pipelines = MVulkanScenePipelines::Create(InDevice);
    if (Pipelines.IsError())
    {
        return Pipelines.GetError();
    }
    return TUniquePtr<MVulkanScene>(new MVulkanScene(InDevice, Pipelines.StealValue()));
}

MVulkanScene::MVulkanScene(MVulkanDevice& InDevice, TUniquePtr<MVulkanScenePipelines> InPipelines)
    : Device(InDevice), Pipelines(MoveTemp(InPipelines))
{
}

MVulkanScene::~MVulkanScene()
{
    vkDeviceWaitIdle(Device.GetDevice());
    for (auto& [Key, State] : Views)
    {
        ReleaseView(State);
    }
    for (auto& [Key, Set] : Images)
    {
        ReleaseImages(Set);
    }
    for (auto& [Key, Gpu] : GpuScenes)
    {
        ReleaseGpuScene(Gpu);
    }
    Device.ReleaseLater(MoveTemp(ShadowMap));
}

void MVulkanScene::Record(VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawScene& Scene, uint64 ViewKey,
    uint64 TargetSerial, uint64 Frame)
{
    const VkExtent2D Size = GetSize(Scene);
    FVulkanViewState& State = FindView(ViewKey, TargetSerial);
    State.LastFrame = Frame;
    FVulkanScenePass Pass{
        .Commands = Commands,
        .Frames = &Frames,
        .Device = &Device,
        .Pipelines = Pipelines.Get(),
        .Scene = &Scene,
        .State = &State,
        .Images = &FindImages(Size, Frame),
        .Size = Size,
        .Slot = static_cast<int32>(Frame % 2),
        .Frame = Frame,
    };

    // The placed meshes' changes, sent once a frame however many views draw them
    MInstanceScene& Instances = *Scene.Instances;
    Pass.Gpu = &FindGpuScene(Commands, Instances, Frame);

    // A scene with nothing to light skips shadows, light, exposure and bloom: it only clears its depth for its shapes,
    // and its exposure holds still
    State.ProbePixels[Pass.Slot].Reset();
    if (IsEmpty(Scene))
    {
        State.Kept = {};
        State.bSeenValid = false;
        FVulkanShapes::Upload(Device, State, Pass.Slot, Scene.Shapes);
        RecordEmpty(Pass);
        return;
    }
    RecordLit(Pass, Instances);
}

void MVulkanScene::Composite(VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawScene& Scene, uint64 ViewKey)
{
    const TOptional<FVulkanScenePass> Pass = FindPass(Commands, Frames, Scene, ViewKey);
    if (!Pass.IsSet())
    {
        return;
    }

    // An empty scene leaves the target's own background as it is
    if (!IsEmpty(Scene))
    {
        FVulkanPostProcess::DrawTonemap(Pass.GetValue());
    }
    FVulkanShapes::Draw(Pass.GetValue(), 0, Pass.GetValue().State->TestedShapes[Pass.GetValue().Slot]);
}

void MVulkanScene::DrawForeground(
    VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawScene& Scene, uint64 ViewKey)
{
    const TOptional<FVulkanScenePass> Pass = FindPass(Commands, Frames, Scene, ViewKey);
    if (!Pass.IsSet())
    {
        return;
    }
    const FVulkanViewState& State = *Pass.GetValue().State;
    const int32 Slot = Pass.GetValue().Slot;
    const uint32 Tested = State.TestedShapes[Slot];
    FVulkanShapes::Draw(Pass.GetValue(), Tested, static_cast<uint32>(State.ShapeCount[Slot]) - Tested);
}

bool MVulkanScene::IsEmpty(const FDrawScene& Scene)
{
    return Scene.Instances == nullptr || Scene.Instances->GetSectionCount() == 0;
}

void MVulkanScene::ReleaseUnused(uint64 Frame)
{
    for (const uint64 Key : Views.GetKeys())
    {
        FVulkanViewState& State = Views.FindChecked(Key);
        if (State.LastFrame + UnusedSceneFrames < Frame)
        {
            ReleaseView(State);
            Views.Remove(Key);
        }
    }

    // The placed meshes of a scene no view drew for a while, as when it was let go of; drawn again, they are sent whole
    for (const uint64 Key : GpuScenes.GetKeys())
    {
        FVulkanGpuScene& Gpu = GpuScenes.FindChecked(Key);
        if (Gpu.LastFrame + UnusedSceneFrames < Frame)
        {
            ReleaseGpuScene(Gpu);
            GpuScenes.Remove(Key);
        }
    }

    // A size no view drew in the last frame, as when a pane is being resized, gives its images back at once
    for (const uint64 Key : Images.GetKeys())
    {
        FVulkanSceneImages& Set = Images.FindChecked(Key);
        if (Set.LastFrame + 1 < Frame)
        {
            ReleaseImages(Set);
            Images.Remove(Key);
        }
    }
}

void MVulkanScene::ReadFinished(int32 Slot)
{
    FVulkanCulling::ReadCounts(Device, Views, Slot);
    FVulkanPostProcess::ReadProbes(Device, Views, Slot);
}

TOptional<FLightProbe> MVulkanScene::GetLightProbe(uint64 TargetSerial) const
{
    // The latest of the views drawn into the target that has a reading
    const FVulkanViewState* Latest = nullptr;
    for (const auto& [Key, State] : Views)
    {
        if (State.TargetSerial == TargetSerial && State.Probe.IsSet()
            && (Latest == nullptr || State.LastFrame > Latest->LastFrame))
        {
            Latest = &State;
        }
    }
    if (Latest == nullptr)
    {
        return {};
    }
    return Latest->Probe;
}

TResult<void> MVulkanScene::ReloadShader(FStringView Name, TArrayView<const uint32> Spirv)
{
    if (const TResult<void> Result = Pipelines->Reload(Name, Spirv); Result.IsError())
    {
        return Result;
    }

    // A new shadow or culling shader may draw other casters, so every kept map is drawn again whole
    if (Name == "Shadow" || Name == "Cull")
    {
        for (auto& [Key, State] : Views)
        {
            State.Kept = {};
        }
    }
    return {};
}

TOptional<FVulkanScenePass> MVulkanScene::FindPass(
    VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawScene& Scene, uint64 ViewKey)
{
    const VkExtent2D Size = GetSize(Scene);
    FVulkanViewState* const State = Views.Find(ViewKey);
    FVulkanSceneImages* const Set = Images.Find(GetImagesKey(Size));
    if (State == nullptr || Set == nullptr)
    {
        return {};
    }
    return FVulkanScenePass{
        .Commands = Commands,
        .Frames = &Frames,
        .Device = &Device,
        .Pipelines = Pipelines.Get(),
        .Scene = &Scene,
        .State = State,
        .Images = Set,
        .Size = Size,
        .Slot = static_cast<int32>(State->LastFrame % 2),
        .Frame = State->LastFrame,
    };
}

void MVulkanScene::RecordEmpty(const FVulkanScenePass& Pass)
{
    if (Pass.State->ShapeCount[Pass.Slot] == 0)
    {
        return;
    }
    const VkCommandBuffer Commands = Pass.Commands;
    FVulkanImage& Depth = *Pass.Images->Depth;
    Pass.Frames->BeginZone(Commands, "GPU.Scene");
    const FGpuAccess Cleared[] = {{.Image = &Depth, .Use = EGpuUse::DepthTarget}};
    FVulkanBarriers::Use(Commands, Pass.Frame, Cleared);
    const VkRenderingAttachmentInfo ClearedDepth{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = Depth.View,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.depthStencil = {0.0f, 0}},
    };
    const VkRenderingInfo DepthOnly{.sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {{0, 0}, Pass.Size},
        .layerCount = 1,
        .pDepthAttachment = &ClearedDepth};
    vkCmdBeginRendering(Commands, &DepthOnly);
    vkCmdEndRendering(Commands);
    const FGpuAccess Read[] = {{.Image = &Depth, .Use = EGpuUse::ShaderRead}};
    FVulkanBarriers::Use(Commands, Pass.Frame, Read);
    Pass.Frames->EndZone(Commands);
}

void MVulkanScene::RecordLit(FVulkanScenePass& Pass, MInstanceScene& Instances)
{
    const FDrawScene& Scene = *Pass.Scene;
    const FVulkanShadowFrame Shadows = FVulkanShadows::Plan(Pass, Instances, ShadowMap);
    FVulkanMeshPass::WriteConstants(Pass, Shadows);

    // The draws, with a set for the camera and each shadow view; with occlusion culling, last a set for the camera's
    // second pass. Views without perspective cull without it
    const bool bOcclusion = Scene.bOcclusionCulling && Scene.View.Projection == ECameraProjection::Perspective;
    const int32 SecondView = 1 + Shadows.ViewCount;
    const TArray<MInstanceScene::FBatch> Batches =
        FVulkanSceneDraws::WriteDraws(Pass, Instances, SecondView + (bOcclusion ? 1 : 0), bOcclusion);
    Pass.Batches = Batches;
    const bool bDraws = !Batches.IsEmpty();
    const bool bTwoPasses = bOcclusion && bDraws;

    // Then culled on the GPU, for the camera and each cascade drawn: each view's draws show only the instances it sees
    Pass.Frames->BeginZone(Pass.Commands, "GPU.Scene");
    FCullConstants Cull{};
    if (bDraws)
    {
        Cull = FVulkanCulling::Record(Pass, Instances, Shadows, bTwoPasses, SecondView);
        FVulkanShadows::Record(Pass, Instances, Shadows);
    }
    FVulkanMeshPass::Record(Pass, Shadows, Cull, bTwoPasses, SecondView);
    FVulkanCulling::Finish(Pass, Instances, bTwoPasses, bDraws);
    FVulkanPostProcess::RecordExposure(Pass);
    FVulkanPostProcess::RecordBloom(Pass);
    UploadShapes(Pass, Shadows);

    // What the tonemap and the shapes read, ready before the target's drawing starts
    const FGpuAccess Composited[] = {
        {.Image = Pass.Images->Light.Get(), .Use = EGpuUse::ShaderRead},
        {.Image = Pass.Images->Depth.Get(), .Use = EGpuUse::ShaderRead},
        {.Buffer = Pass.State->Exposure.Get(), .Use = EGpuUse::ShaderRead},
    };
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, Composited);
    Pass.Frames->EndZone(Pass.Commands);
}

void MVulkanScene::UploadShapes(const FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows)
{
    const FDrawScene& Scene = *Pass.Scene;
    TArray<FDrawShape> Volumes;
    if (Scene.View.bCascadeVolumes && Scene.View.Projection == ECameraProjection::Perspective)
    {
        FVulkanShadows::AddCascadeVolumes(Pass, Shadows, Volumes);
    }
    if (Volumes.IsEmpty())
    {
        FVulkanShapes::Upload(*Pass.Device, *Pass.State, Pass.Slot, Scene.Shapes);
        return;
    }
    TArray<FDrawShape> Shapes = Scene.Shapes;
    Shapes.Append(Volumes);
    FVulkanShapes::Upload(*Pass.Device, *Pass.State, Pass.Slot, Shapes);
}

FVulkanGpuScene& MVulkanScene::FindGpuScene(VkCommandBuffer Commands, MInstanceScene& Instances, uint64 Frame)
{
    FVulkanGpuScene& Gpu = GpuScenes.FindOrAdd(Instances.GetSerial());
    Gpu.LastFrame = Frame;
    if (Gpu.UploadFrame != Frame)
    {
        Gpu.UploadFrame = Frame;
        FVulkanSceneDraws::Upload(Commands, Device, Instances, Gpu, Frame);
    }
    return Gpu;
}

FVulkanViewState& MVulkanScene::FindView(uint64 Key, uint64 TargetSerial)
{
    FVulkanViewState& State = Views.FindOrAdd(Key);
    State.TargetSerial = TargetSerial;
    if (State.Exposure.IsValid())
    {
        return State;
    }

    // The first exposure, until the first measure: a sunny day's
    TResult<TUniquePtr<FVulkanBuffer>> Exposure =
        Device.CreateBuffer(sizeof(FExposureState), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Exposure");
    ENGINE_CHECKF(Exposure.IsOk(), "{}", Exposure.GetError().Message);
    State.Exposure = Exposure.StealValue();
    static constexpr float SunnyEv100 = 15.0f;
    const FExposureState Initial{
        .Ev100 = SunnyEv100, .Exposure = FExposureState::FromEv100(SunnyEv100), .Scale = 1.0f, .Measured = 0.0f};
    const TResult<void> Uploaded = Device.Upload(
        *State.Exposure, TArrayView<const uint8>(reinterpret_cast<const uint8*>(&Initial), sizeof(Initial)));
    ENGINE_CHECKF(Uploaded.IsOk(), "{}", Uploaded.GetError().Message);
    for (int32 Slot = 0; Slot < 2; ++Slot)
    {
        TResult<TUniquePtr<FVulkanBuffer>> Constants =
            Device.CreateBuffer(sizeof(FSceneConstants), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Scene constants");
        TResult<TUniquePtr<FVulkanBuffer>> CullViews = Device.CreateBuffer(
            sizeof(FCullView) * MaxCullViews, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Culling views");
        TResult<TUniquePtr<FVulkanBuffer>> Probe = Device.CreateReadBackBuffer(sizeof(FProbeResult), "Light probe");
        ENGINE_CHECKF(Constants.IsOk() && CullViews.IsOk() && Probe.IsOk(), "Cannot create the buffers of a 3D view.");
        State.Constants[Slot] = Constants.StealValue();
        State.CullViews[Slot] = CullViews.StealValue();
        State.ProbeResults[Slot] = Probe.StealValue();
    }
#if !ENGINE_BUILD_SHIPPING
    // The count of what the camera sees, for Insights; Shipping counts nothing
    TResult<TUniquePtr<FVulkanBuffer>> Counter = Device.CreateBuffer(sizeof(FCullCounts),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, "Culling counter");
    ENGINE_CHECKF(Counter.IsOk(), "{}", Counter.GetError().Message);
    State.VisibleCounter = Counter.StealValue();
    for (int32 Slot = 0; Slot < 2; ++Slot)
    {
        TResult<TUniquePtr<FVulkanBuffer>> Counted = Device.CreateReadBackBuffer(sizeof(FCullCounts), "Culling counts");
        ENGINE_CHECKF(Counted.IsOk(), "{}", Counted.GetError().Message);
        State.VisibleCounts[Slot] = Counted.StealValue();
    }
#endif
    return State;
}

FVulkanSceneImages& MVulkanScene::FindImages(VkExtent2D Size, uint64 Frame)
{
    FVulkanSceneImages& Set = Images.FindOrAdd(GetImagesKey(Size));
    Set.LastFrame = Frame;
    if (Set.Light.IsValid())
    {
        return Set;
    }

    // Depth is also read by later drawing, so it is kept and sampled
    static constexpr VkImageUsageFlags Usage = VK_IMAGE_USAGE_SAMPLED_BIT;
    TResult<TUniquePtr<FVulkanImage>> Light = Device.CreateImage(Size.width, Size.height,
        MVulkanScenePipelines::LightFormat, Usage | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, "Scene light");
    TResult<TUniquePtr<FVulkanImage>> Depth = Device.CreateImage(Size.width, Size.height,
        MVulkanScenePipelines::DepthFormat, Usage | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, "Scene depth");
    ENGINE_CHECKF(Light.IsOk() && Depth.IsOk(), "Cannot create the images of a 3D scene.");
    Set.Light = Light.StealValue();
    Set.Depth = Depth.StealValue();
    Device.AddTexture(*Set.Light);
    Device.AddTexture(*Set.Depth);
    return Set;
}

void MVulkanScene::ReleaseView(FVulkanViewState& State)
{
    Device.ReleaseLater(MoveTemp(State.Exposure));
    for (int32 Slot = 0; Slot < 2; ++Slot)
    {
        TUniquePtr<FVulkanBuffer>* const Buffers[] = {
            &State.Constants[Slot],
            &State.BatchDraws[Slot],
            &State.DrawCommands[Slot],
            &State.Visible[Slot],
            &State.CullViews[Slot],
            &State.ProbeResults[Slot],
            &State.VisibleCounts[Slot],
            &State.Shapes[Slot],
            &State.Seen[Slot],
            &State.Occlusion[Slot],
        };
        for (TUniquePtr<FVulkanBuffer>* const Buffer : Buffers)
        {
            Device.ReleaseLater(MoveTemp(*Buffer));
        }
    }
    Device.ReleaseLater(MoveTemp(State.Pyramid));
    Device.ReleaseLater(MoveTemp(State.VisibleCounter));
    Device.ReleaseLater(MoveTemp(State.CachedMap));
}

void MVulkanScene::ReleaseGpuScene(FVulkanGpuScene& Gpu)
{
    Device.ReleaseLater(MoveTemp(Gpu.Primitives));
    Device.ReleaseLater(MoveTemp(Gpu.Sections));
    for (TUniquePtr<FVulkanBuffer>& Staging : Gpu.Staging)
    {
        Device.ReleaseLater(MoveTemp(Staging));
    }
}

void MVulkanScene::ReleaseImages(FVulkanSceneImages& Set)
{
    Device.ReleaseLater(MoveTemp(Set.Light));
    Device.ReleaseLater(MoveTemp(Set.Depth));
    for (TUniquePtr<FVulkanImage>& Level : Set.Bloom)
    {
        Device.ReleaseLater(MoveTemp(Level));
    }
    Set.Bloom.Clear();
}

VkExtent2D MVulkanScene::GetSize(const FDrawScene& Scene)
{
    return {static_cast<uint32>(FMath::Max(Scene.ViewportSize.X, 1.0f)),
        static_cast<uint32>(FMath::Max(Scene.ViewportSize.Y, 1.0f))};
}
