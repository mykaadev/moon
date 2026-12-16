#include "Rendering/Vulkan/MVulkanScene.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanCulling.h"
#include "Rendering/Vulkan/Library/FVulkanFog.h"
#include "Rendering/Vulkan/Library/FVulkanGrid.h"
#include "Rendering/Vulkan/Library/FVulkanMeshPass.h"
#include "Rendering/Vulkan/Library/FVulkanNight.h"
#include "Rendering/Vulkan/Library/FVulkanOutline.h"
#include "Rendering/Vulkan/Library/FVulkanPipelines.h"
#include "Rendering/Vulkan/Library/FVulkanPostProcess.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/Library/FVulkanShadows.h"
#include "Rendering/Vulkan/Library/FVulkanShapes.h"
#include "Rendering/Vulkan/Library/FVulkanSky.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

#include <cstring>
#include <meta>
#include <type_traits>

TResult<TUniquePtr<MVulkanScene>> MVulkanScene::Create(MVulkanDevice& InDevice, const MVulkanAssetStore& InMeshes)
{
    TResult<TUniquePtr<MVulkanScenePipelines>> Pipelines = MVulkanScenePipelines::Create(InDevice);
    ENGINE_RETURN_IF_ERROR(Pipelines);
    return TUniquePtr<MVulkanScene>(new MVulkanScene(InDevice, InMeshes, Pipelines.StealValue()));
}

MVulkanScene::MVulkanScene(
    MVulkanDevice& InDevice, const MVulkanAssetStore& InMeshes, TUniquePtr<MVulkanScenePipelines> InPipelines)
    : Device(InDevice), Meshes(InMeshes), Pipelines(MoveTemp(InPipelines))
{
}

MVulkanScene::~MVulkanScene()
{
    // Every frame number is past every entry's last use, so all are released
    vkDeviceWaitIdle(Device.GetDevice());
    ReleaseUnused(Views, 0, ~0ull);
    ReleaseUnused(Images, 0, ~0ull);
    ReleaseUnused(GpuScenes, 0, ~0ull);
    ReleaseMembers(NightSky);
    Device.ReleaseLater(MoveTemp(ShadowMap));
}

void MVulkanScene::Record(VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawScene& Scene, uint64 ViewKey,
    uint64 TargetSerial, uint64 Frame)
{
    FVulkanViewState& State = FindView(ViewKey, TargetSerial);
    State.LastFrame = Frame;
    FVulkanScenePass Pass = MakePass(Commands, Frames, Scene, State, FindImages(GetSize(Scene), Frame));

    // The placed meshes' changes, sent once a frame however many views draw them
    MInstanceScene& Instances = *Scene.Instances;
    Pass.Gpu = &FindGpuScene(Commands, Instances, Frame);

    // A scene with nothing to light skips shadows, light, exposure and bloom: it only clears its depth for its grid
    // and shapes, and its exposure holds still
    Pass.GetSlot().ProbePixel.Reset();
    if (IsEmpty(Scene))
    {
        State.Kept = {};
        State.bSeenValid = false;
        FVulkanShapes::Upload(Device, Pass.GetSlot(), Scene.Shapes);
        RecordEmpty(Pass);
        return;
    }
    RecordLit(Pass, Instances);
}

void MVulkanScene::Composite(VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawScene& Scene, uint64 ViewKey)
{
    TOptional<FVulkanScenePass> Found = FindPass(Commands, Frames, Scene, ViewKey);
    if (!Found.IsSet())
    {
        return;
    }

    // An empty scene leaves the target's own background as it is
    FVulkanScenePass& Pass = Found.GetValue();
    if (!IsEmpty(Scene))
    {
        FVulkanPostProcess::DrawTonemap(Pass);
    }
    FVulkanGrid::Draw(Pass);
    FVulkanShapes::Draw(Pass, 0, Pass.GetSlot().TestedShapes);

    // The outline goes over the grid and the shapes that test depth
    if (!IsEmpty(Scene))
    {
        FVulkanOutline::Draw(Pass);
    }
}

void MVulkanScene::DrawForeground(
    VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawScene& Scene, uint64 ViewKey)
{
    TOptional<FVulkanScenePass> Found = FindPass(Commands, Frames, Scene, ViewKey);
    if (!Found.IsSet())
    {
        return;
    }
    FVulkanScenePass& Pass = Found.GetValue();
    const uint32 Tested = Pass.GetSlot().TestedShapes;
    FVulkanShapes::Draw(Pass, Tested, static_cast<uint32>(Pass.GetSlot().ShapeCount) - Tested);
}

bool MVulkanScene::IsEmpty(const FDrawScene& Scene)
{
    return (Scene.Instances == nullptr || Scene.Instances->GetSectionCount() == 0) && !FVulkanSky::IsDrawn(Scene)
        && !FVulkanFog::IsDrawn(Scene);
}

void MVulkanScene::ReleaseUnused(uint64 Frame)
{
    // The placed meshes of a scene no view drew for a while, as when it was let go of, are sent whole when drawn again;
    // a size no view drew in the last frame, as when a pane is being resized, gives its images back at once
    ReleaseUnused(Views, UnusedSceneFrames, Frame);
    ReleaseUnused(GpuScenes, UnusedSceneFrames, Frame);
    ReleaseUnused(Images, 1, Frame);
}

void MVulkanScene::ReadFinished(int32 Slot)
{
    TArray<FVulkanViewSlot*> Finished;
    for (auto& [Key, State] : Views)
    {
        FVulkanPostProcess::ReadProbe(Device, State.Slots[Slot], State.Probe);
        Finished.Add(&State.Slots[Slot]);
    }
    FVulkanCulling::ReadCounts(Device, Finished);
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
    ENGINE_RETURN_IF_ERROR(Pipelines->Reload(Name, Spirv));

    // A new shadow or culling shader may draw other casters, so every kept map is drawn again whole
    if (Name == "Shadow" || Name == "Cull")
    {
        for (auto& [Key, State] : Views)
        {
            State.Kept = {};
        }
    }
    if (Name == "SkyTables")
    {
        for (auto& [Key, State] : Views)
        {
            State.SkyAir.Reset();
        }
    }
    if (Name == "MilkyWay")
    {
        NightSky.bDrawn = false;
    }
    return {};
}

TOptional<FVulkanScenePass> MVulkanScene::FindPass(
    VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawScene& Scene, uint64 ViewKey)
{
    FVulkanViewState* const State = Views.Find(ViewKey);
    FVulkanSceneImages* const Set = Images.Find(GetImagesKey(GetSize(Scene)));
    if (State == nullptr || Set == nullptr)
    {
        return {};
    }
    return MakePass(Commands, Frames, Scene, *State, *Set);
}

FVulkanScenePass MVulkanScene::MakePass(VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawScene& Scene,
    FVulkanViewState& State, FVulkanSceneImages& Set)
{
    return FVulkanScenePass{
        .Commands = Commands,
        .Frames = &Frames,
        .Device = &Device,
        .Meshes = &Meshes,
        .Pipelines = Pipelines.Get(),
        .Scene = &Scene,
        .State = &State,
        .Images = &Set,
        .NightSky = &NightSky,
        .Size = GetSize(Scene),
        .Slot = static_cast<int32>(State.LastFrame % FramesInFlight),
        .Frame = State.LastFrame,
    };
}

void MVulkanScene::RecordEmpty(FVulkanScenePass& Pass)
{
    if (Pass.GetSlot().ShapeCount == 0 && !Pass.Scene->Grid.IsSet())
    {
        return;
    }
    const VkCommandBuffer Commands = Pass.Commands;
    FVulkanImage& Depth = *Pass.Images->Depth;
    Pass.Frames->BeginZone(Commands, "GPU.Scene");
    const FGpuAccess Cleared[] = {{.Image = &Depth, .Use = EGpuUse::DepthTarget}};
    FVulkanBarriers::Use(Commands, Pass.Frame, Cleared);
    FVulkanPipelines::BeginRendering(
        Commands, {{0, 0}, Pass.Size}, VK_NULL_HANDLE, Depth.View, VK_ATTACHMENT_LOAD_OP_CLEAR);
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
    Pass.SecondView = 1 + Shadows.ViewCount;
    const TArray<MInstanceScene::FBatch> Batches =
        FVulkanSceneDraws::WriteDraws(Pass, Instances, Pass.SecondView + (bOcclusion ? 1 : 0), bOcclusion);
    Pass.Batches = Batches;
    const bool bDraws = !Batches.IsEmpty();
    Pass.bTwoPasses = bOcclusion && bDraws;

    // Then culled on the GPU, for the camera and each cascade drawn: each view's draws show only the instances it sees
    Pass.Frames->BeginZone(Pass.Commands, "GPU.Scene");
    FVulkanSky::RecordTables(Pass);
    FVulkanSky::RecordLight(Pass);
    FVulkanNight::RecordMilkyWay(Pass);
    FCullConstants Cull{};
    if (bDraws)
    {
        Cull = FVulkanCulling::Record(Pass, Instances, Shadows);
        FVulkanShadows::Record(Pass, Instances, Shadows);
    }
    FVulkanMeshPass::Record(Pass, Shadows, Cull);
    FVulkanCulling::Finish(Pass, Instances, bDraws);
    FVulkanFog::Record(Pass, Shadows);
    FVulkanPostProcess::RecordExposure(Pass);
    FVulkanPostProcess::RecordBloom(Pass);
    FVulkanOutline::RecordMask(Pass, Instances);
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

void MVulkanScene::UploadShapes(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows)
{
    const FDrawScene& Scene = *Pass.Scene;
    TArray<FDrawShape> Volumes;
    if (Scene.View.bCascadeVolumes && Scene.View.Projection == ECameraProjection::Perspective)
    {
        FVulkanShadows::AddCascadeVolumes(Pass, Shadows, Volumes);
    }
    if (Volumes.IsEmpty())
    {
        FVulkanShapes::Upload(*Pass.Device, Pass.GetSlot(), Scene.Shapes);
        return;
    }
    TArray<FDrawShape> Shapes = Scene.Shapes;
    Shapes.Append(Volumes);
    FVulkanShapes::Upload(*Pass.Device, Pass.GetSlot(), Shapes);
}

FVulkanGpuScene& MVulkanScene::FindGpuScene(VkCommandBuffer Commands, MInstanceScene& Instances, uint64 Frame)
{
    FVulkanGpuScene& Gpu = GpuScenes.FindOrAdd(Instances.GetSerial());
    Gpu.LastFrame = Frame;
    if (Gpu.UploadFrame != Frame)
    {
        Gpu.UploadFrame = Frame;
        UploadGpuScene(Commands, Instances, Gpu, Frame);
    }
    return Gpu;
}

void MVulkanScene::UploadGpuScene(
    VkCommandBuffer Commands, MInstanceScene& Instances, FVulkanGpuScene& Gpu, uint64 Frame)
{
    ENGINE_TRACE_SCOPE("Render.Upload");
    using FPrimitive = MInstanceScene::FPrimitive;
    using FSection = MInstanceScene::FSection;

    // A copy that is new or too small is made twice the size needed, and sent whole
    const TArrayView<const FPrimitive> Primitives = Instances.GetPrimitives();
    const TArrayView<const FSection> Sections = Instances.GetSections();
    static constexpr VkBufferUsageFlags CopyUsage =
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    const bool bNewPrimitives = Device.ReserveBuffer(Gpu.Primitives,
        static_cast<uint64>(Primitives.Num()) * sizeof(FPrimitive), CopyUsage, false, "Primitives", 2.0f);
    const bool bNewSections = Device.ReserveBuffer(
        Gpu.Sections, static_cast<uint64>(Sections.Num()) * sizeof(FSection), CopyUsage, false, "Sections", 2.0f);
    const bool bWhole = bNewPrimitives || bNewSections;

    // The changed records in order, so neighbors go in one copy
    TArray<int32> ChangedPrimitives;
    TArray<int32> ChangedSections;
    if (!bWhole)
    {
        ChangedPrimitives = GetSorted(Instances.GetChangedPrimitives());
        ChangedSections = GetSorted(Instances.GetChangedSections());
    }
    Instances.FinishChanges();
    const int32 PrimitiveCount = bWhole ? Primitives.Num() : ChangedPrimitives.Num();
    const int32 SectionCount = bWhole ? Sections.Num() : ChangedSections.Num();
    const uint64 PrimitiveBytes = static_cast<uint64>(PrimitiveCount) * sizeof(FPrimitive);
    const uint64 Bytes = PrimitiveBytes + static_cast<uint64>(SectionCount) * sizeof(FSection);
    if (Bytes == 0)
    {
        return;
    }

    // Each record written into this frame's staging buffer, the primitives first, and copied from there to its place
    const int32 Slot = static_cast<int32>(Frame % FramesInFlight);
    Device.ReserveBuffer(Gpu.Staging[Slot], Bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, "Scene changes");
    FVulkanBuffer& Staging = *Gpu.Staging[Slot];
    const TArray<VkBufferCopy> PrimitiveCopies = Stage(Primitives, ChangedPrimitives, bWhole, Staging, 0);
    const TArray<VkBufferCopy> SectionCopies = Stage(Sections, ChangedSections, bWhole, Staging, PrimitiveBytes);
    FPrimitive* const StagedPrimitives = static_cast<FPrimitive*>(Staging.Mapped);
    for (int32 Staged = 0; Staged < PrimitiveCount; ++Staged)
    {
        StagedPrimitives[Staged].UploadFrame = static_cast<uint32>(Frame);
    }
    Device.FlushBuffer(Staging);
    const FGpuAccess Written[] = {{.Buffer = Gpu.Primitives.Get(), .Use = EGpuUse::TransferWrite},
        {.Buffer = Gpu.Sections.Get(), .Use = EGpuUse::TransferWrite}};
    FVulkanBarriers::Use(Commands, Frame, Written);
    if (!PrimitiveCopies.IsEmpty())
    {
        vkCmdCopyBuffer(Commands, Staging.Buffer, Gpu.Primitives->Buffer, static_cast<uint32>(PrimitiveCopies.Num()),
            PrimitiveCopies.GetData());
    }
    if (!SectionCopies.IsEmpty())
    {
        vkCmdCopyBuffer(Commands, Staging.Buffer, Gpu.Sections->Buffer, static_cast<uint32>(SectionCopies.Num()),
            SectionCopies.GetData());
    }
}

template <typename Type>
TArray<VkBufferCopy> MVulkanScene::Stage(TArrayView<const Type> Records, TArrayView<const int32> Changed, bool bWhole,
    FVulkanBuffer& Staging, uint64 Start)
{
    TArray<VkBufferCopy> Copies;
    uint8* const Staged = static_cast<uint8*>(Staging.Mapped) + Start;
    if (bWhole)
    {
        // Every record, in one copy
        const uint64 Bytes = static_cast<uint64>(Records.Num()) * sizeof(Type);
        if (Bytes > 0)
        {
            std::memcpy(Staged, Records.GetData(), Bytes);
            Copies.Add({.srcOffset = Start, .dstOffset = 0, .size = Bytes});
        }
        return Copies;
    }
    for (int32 Index = 0; Index < Changed.Num(); ++Index)
    {
        const uint64 Source = Start + static_cast<uint64>(Index) * sizeof(Type);
        const uint64 Target = static_cast<uint64>(Changed[Index]) * sizeof(Type);
        std::memcpy(Staged + static_cast<uint64>(Index) * sizeof(Type), &Records[Changed[Index]], sizeof(Type));
        VkBufferCopy* const Last = Copies.IsEmpty() ? nullptr : &Copies.Last();
        if (Last != nullptr && Last->srcOffset + Last->size == Source && Last->dstOffset + Last->size == Target)
        {
            Last->size += sizeof(Type);
            continue;
        }
        Copies.Add({.srcOffset = Source, .dstOffset = Target, .size = sizeof(Type)});
    }
    return Copies;
}

TArray<int32> MVulkanScene::GetSorted(TArrayView<const int32> Indices)
{
    TArray<int32> Sorted;
    Sorted.Reserve(Indices.Num());
    for (const int32 Index : Indices)
    {
        Sorted.Add(Index);
    }
    Sorted.Sort();
    return Sorted;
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
    State.Exposure =
        Made(Device.CreateBuffer(sizeof(FExposureState), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Exposure"));
    static constexpr float SunnyEv100 = 15.0f;
    const FExposureState Initial{
        .Ev100 = SunnyEv100, .Exposure = FExposureState::FromEv100(SunnyEv100), .Scale = 1.0f, .Measured = 0.0f};
    const TResult<void> Uploaded = Device.Upload(
        *State.Exposure, TArrayView<const uint8>(reinterpret_cast<const uint8*>(&Initial), sizeof(Initial)));
    ENGINE_CHECKF(Uploaded.IsOk(), "{}", Uploaded.GetError().Message);
    for (FVulkanViewSlot& InFlight : State.Slots)
    {
        InFlight.Constants = Made(
            Device.CreateBuffer(sizeof(FSceneConstants), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Scene constants"));
        InFlight.CullViews = Made(Device.CreateBuffer(
            sizeof(FCullView) * MaxCullViews, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Culling views"));
        InFlight.ProbeResult = Made(Device.CreateReadBackBuffer(sizeof(FProbeResult), "Light probe"));
#if !ENGINE_BUILD_SHIPPING
        InFlight.VisibleCounts = Made(Device.CreateReadBackBuffer(sizeof(FCullCounts), "Culling counts"));
#endif
    }
#if !ENGINE_BUILD_SHIPPING
    // The count of what the camera sees, for Insights; Shipping counts nothing
    State.VisibleCounter = Made(Device.CreateBuffer(sizeof(FCullCounts),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, "Culling counter"));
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
    Set.Light = Made(Device.CreateImage(Size.width, Size.height, MVulkanScenePipelines::LightFormat,
        Usage | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, "Scene light"));
    Set.Depth = Made(Device.CreateImage(Size.width, Size.height, MVulkanScenePipelines::DepthFormat,
        Usage | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, "Scene depth"));
    Device.AddTexture(*Set.Light);
    Device.AddTexture(*Set.Depth);
    return Set;
}

template <typename Type>
void MVulkanScene::ReleaseUnused(TMap<uint64, Type>& Held, uint64 KeptFrames, uint64 Frame)
{
    for (const uint64 Key : Held.GetKeys())
    {
        Type& Value = Held.FindChecked(Key);
        if (Value.LastFrame + KeptFrames < Frame)
        {
            ReleaseMembers(Value);
            Held.Remove(Key);
        }
    }
}

template <typename Type>
void MVulkanScene::ReleaseMembers(Type& Held)
{
    template for (constexpr std::meta::info Member : std::define_static_array(
                      std::meta::nonstatic_data_members_of(^^Type, std::meta::access_context::unchecked())))
    {
        Release(Held.[:Member:]);
    }
}

template <typename Type>
void MVulkanScene::Release(Type& Member)
{
    if constexpr (std::is_same_v<Type, TUniquePtr<FVulkanBuffer>> || std::is_same_v<Type, TUniquePtr<FVulkanImage>>)
    {
        Device.ReleaseLater(MoveTemp(Member));
    }
    else if constexpr (std::is_array_v<Type>)
    {
        for (std::remove_extent_t<Type>& Element : Member)
        {
            Release(Element);
        }
    }
    else if constexpr (std::is_same_v<Type, TArray<TUniquePtr<FVulkanImage>>>)
    {
        for (TUniquePtr<FVulkanImage>& Element : Member)
        {
            Release(Element);
        }
        Member.Clear();
    }
    else if constexpr (std::is_same_v<Type, FVulkanViewSlot>)
    {
        ReleaseMembers(Member);
    }
}

template <typename Type>
TUniquePtr<Type> MVulkanScene::Made(TResult<TUniquePtr<Type>> Result)
{
    ENGINE_CHECKF(Result.IsOk(), "Cannot create a GPU resource of a 3D view: {}", Result.GetError().Message);
    return Result.StealValue();
}

VkExtent2D MVulkanScene::GetSize(const FDrawScene& Scene)
{
    return {static_cast<uint32>(FMath::Max(Scene.ViewportSize.X, 1.0f)),
        static_cast<uint32>(FMath::Max(Scene.ViewportSize.Y, 1.0f))};
}
