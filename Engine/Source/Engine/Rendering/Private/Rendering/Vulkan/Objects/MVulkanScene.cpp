#include "Rendering/Vulkan/Objects/MVulkanScene.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanAntiAliasingLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanCloudsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanCullingLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanDetailRulesLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanFogLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanGridLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanMeshPassLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanNightLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanOutlineLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanParticlesLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanPosingLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanPostProcessLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSeeThroughLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanShapesLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSkyLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanVisibilityLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanWindLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanWindViewLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include <cstring>
#include <meta>
#include <type_traits>

static constexpr FLogCategory LogScene = FLogCategory("Rendering");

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
    ReleaseMembers(CloudNoise);
}

void MVulkanScene::Record(VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawScene& Scene, uint64 ViewKey,
    uint64 TargetSerial, uint64 Frame)
{
    if (!MakePipelines())
    {
        return;
    }
    FVulkanViewState& State = FindView(Commands, ViewKey, TargetSerial, Frame);
    FVulkanScenePass Pass = MakePass(Commands, Frames, Scene, State, FindImages(GetSize(Scene), Frame));

    // The placed meshes' changes, sent once a frame however many views draw them
    MInstanceScene& Instances = *Scene.Instances;
    Pass.Gpu = &FindGpuScene(Commands, Frames, Instances, Scene, Frame);

    // A scene with nothing to light only clears its depth for its grid and shapes
    Pass.GetSlot().ProbePixel.Reset();
    Pass.GetSlot().bShaderShapes = false;
    if (IsEmpty(Scene))
    {
        State.ShadowKey.Reset();
        State.bSeenValid = false;
        State.bSmoothed = false;
        State.Shift = FVector2();
        State.HistoryFrames = 0;
        LVulkanShapesLibrary::Upload(Device, Pass.GetSlot(), Scene.Shapes);
        RecordEmpty(Pass);
        return;
    }
    RecordLit(Pass, Instances);
}

bool MVulkanScene::MakePipelines()
{
    if (Pipelines->IsMade())
    {
        return true;
    }
    if (bRefused)
    {
        return false;
    }
    const TResult<void> Made = Device.DrawsScenes() ? Pipelines->Make() : TResult<void>(MakeError("it lacks features that 3D scenes need"));
    if (Made.IsError())
    {
        bRefused = true;
        LLogLibrary::Error(LogScene, "This graphics card cannot draw 3D: {}. 2D scenes still draw.", Made.GetError().Message);
    }
    return !bRefused;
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
        LVulkanPostProcessLibrary::DrawTonemap(Pass);
        LVulkanWindViewLibrary::DrawColors(Pass);
    }
    LVulkanGridLibrary::Draw(Pass);
    LVulkanShapesLibrary::Draw(Pass, 0, Pass.GetSlot().TestedShapes);
    LVulkanShapesLibrary::DrawShaderShapes(Pass);

    // The outline goes over the grid and the shapes that test depth
    if (!IsEmpty(Scene))
    {
        LVulkanOutlineLibrary::Draw(Pass);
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
    LVulkanShapesLibrary::Draw(Pass, Tested, static_cast<uint32>(Pass.GetSlot().ShapeCount) - Tested);
}

bool MVulkanScene::IsEmpty(const FDrawScene& Scene)
{
    return (Scene.Instances == nullptr || Scene.Instances->GetSectionCount() == 0) && !LVulkanSkyLibrary::IsDrawn(Scene)
        && !LVulkanFogLibrary::IsDrawn(Scene) && !LVulkanParticlesLibrary::IsDrawn(Scene);
}

void MVulkanScene::ReleaseUnused(uint64 Frame)
{
    // Scenes no view drew for a while are sent whole again; unused sizes release images at once
    ReleaseUnused(Views, UnusedSceneFrames, Frame);
    ReleaseUnused(GpuScenes, UnusedSceneFrames, Frame);
    ReleaseUnused(Images, 1, Frame);
}

void MVulkanScene::ReadFinished(int32 Slot)
{
    TArray<FVulkanViewSlot*> Finished;
    for (auto& [Key, State] : Views)
    {
        LVulkanPostProcessLibrary::ReadProbe(Device, State.Slots[Slot], State.Probe);
        Finished.Add(&State.Slots[Slot]);
    }
    LVulkanCullingLibrary::ReadCounts(Device, Finished);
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

void MVulkanScene::ReloadShader(FStringView Name, TArray<uint32> Spirv)
{
    Pipelines->Reload(Name, MoveTemp(Spirv));
}

void MVulkanScene::UseReloaded()
{
    const TOptional<FString> Reloaded = Pipelines->TakeReloaded();
    if (!Reloaded.IsSet())
    {
        return;
    }
    const FStringView Name = Reloaded.GetValue();

    // A new shadow or culling shader may draw other casters, so every shadow page is drawn again
    if (Name == "Shadow" || Name == "ShadowUpdate" || Name == "ShadowMark" || Name == "GroupCull" || Name == "Cull" || Name == "BlockCull" || Name == "ClusterCull")
    {
        for (auto& [Key, State] : Views)
        {
            State.ShadowKey.Reset();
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
    if (Name == "CloudNoise" || Name == "CloudMarch")
    {
        CloudNoise.bDrawn = false;
        for (auto& [Key, State] : Views)
        {
            State.CloudShadowKey.Reset();
        }
    }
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
    FVulkanScenePass Pass;
    Pass.Commands = Commands;
    Pass.Frames = &Frames;
    Pass.Device = &Device;
    Pass.Meshes = &Meshes;
    Pass.Pipelines = Pipelines.Get();
    Pass.Scene = &Scene;
    Pass.State = &State;
    Pass.Images = &Set;
    Pass.NightSky = &NightSky;
    Pass.CloudNoise = &CloudNoise;
    Pass.Size = GetSize(Scene);
    Pass.ViewProjection = Scene.ViewProjection;
    Pass.Forward = Scene.View.GetForward();
    Pass.Slot = static_cast<int32>(State.LastFrame % FramesInFlight);
    Pass.Frame = State.LastFrame;
    return Pass;
}

void MVulkanScene::RecordEmpty(FVulkanScenePass& Pass)
{
    if (Pass.GetSlot().ShapeCount == 0 && !Pass.Scene->Grid.IsSet())
    {
        return;
    }
    const VkCommandBuffer Commands = Pass.Commands;
    FVulkanImage& Depth = *Pass.Images->Depth;
    const MGpuZone Zone(*Pass.Frames, Commands, "GPU.Scene");
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, FGpuAccess(Depth, EGpuUse::DepthTarget));
    LVulkanPipelinesLibrary::BeginRendering(Commands, VkRect2D(VkOffset2D(0, 0), Pass.Size), VK_NULL_HANDLE, Depth.View,
        VK_ATTACHMENT_LOAD_OP_CLEAR);
    vkCmdEndRendering(Commands);
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, FGpuAccess(Depth, EGpuUse::ShaderRead));
}

void MVulkanScene::RecordLit(FVulkanScenePass& Pass, MInstanceScene& Instances)
{
    const FDrawScene& Scene = *Pass.Scene;
    Pass.State->bStartsOver = false;
    ++Pass.State->Turn;
    if (Pass.State->Start != Scene.ViewStart)
    {
        Pass.State->StartOver();
        Pass.State->Start = Scene.ViewStart;
    }
    LVulkanAntiAliasingLibrary::Plan(Pass, Instances);
    LVulkanVisibilityLibrary::Reserve(Pass);
    Pass.GroupCount = Instances.GetGroups().GetGroups().Num();
    Pass.PrimitiveCount = Instances.GetPrimitives().Num();
    LVulkanWindLibrary::Plan(Pass, Instances);
    LVulkanDetailRulesLibrary::Plan(Pass);
    if (!Scene.Values.IsEmpty())
    {
        Pass.Values = Pass.Device->WriteBuffer<FDrawSceneValue>(Pass.GetSlot().Values, Scene.Values, "Scene values");
    }
    const FVulkanShadowFrame Shadows = LVulkanShadowsLibrary::Plan(Pass, Instances);
    Pass.ShadowLevels = Shadows.LevelCount;
    LVulkanSeeThroughLibrary::Plan(Pass, Instances);
    LVulkanMeshPassLibrary::WriteConstants(Pass, Shadows);

    // The draws: a set for the camera and one for the shadow pages, with the second pass's set last
    const bool bOcclusion = Scene.Settings.bOcclusionCulling && Scene.View.IsPerspective();
    Pass.SecondView = Shadows.bDrawn ? 2 : 1;
    const TArray<MInstanceScene::FBatch> Batches =
        LVulkanSceneDrawsLibrary::WriteDraws(Pass, Instances, Pass.SecondView + (bOcclusion ? 1 : 0), bOcclusion);
    Pass.Batches = Batches;
    const bool bDraws = !Batches.IsEmpty();
    Pass.bTwoPasses = bOcclusion && bDraws;

    // Then culled on the GPU, for the camera and the shadow pages drawn
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Scene");
    LVulkanSkyLibrary::RecordTables(Pass);
    LVulkanSkyLibrary::RecordLight(Pass);
    LVulkanNightLibrary::RecordMilkyWay(Pass);
    LVulkanCloudsLibrary::RecordShadow(Pass);
    FCullConstants Cull;
    if (bDraws)
    {
        LVulkanCullingLibrary::ResetCounts(Pass);
        LVulkanShadowsLibrary::RecordPages(Pass, Shadows);
        Cull = LVulkanCullingLibrary::Record(Pass, Instances, Shadows);
        LVulkanShadowsLibrary::Record(Pass, Shadows);
    }
    LVulkanMeshPassLibrary::Record(Pass, Cull);
    LVulkanShadowsLibrary::Mark(Pass, Shadows, false);
    LVulkanCullingLibrary::Finish(Pass, Instances, bDraws);
    LVulkanSeeThroughLibrary::RecordWater(Pass, Cull);
    if (Pass.bWater)
    {
        // The shadows on the water, beside those on the ground below it
        LVulkanShadowsLibrary::Mark(Pass, Shadows, true);
    }
    LVulkanCloudsLibrary::Record(Pass);
    LVulkanFogLibrary::Record(Pass, Shadows);
    LVulkanSeeThroughLibrary::RecordGlass(Pass, Cull);
    LVulkanAntiAliasingLibrary::Record(Pass);
    LVulkanParticlesLibrary::Record(Pass);
    LVulkanPostProcessLibrary::RecordExposure(Pass);
    LVulkanPostProcessLibrary::RecordBloom(Pass);
    LVulkanOutlineLibrary::RecordMask(Pass, Instances);
    LVulkanShapesLibrary::Upload(Device, Pass.GetSlot(), Scene.Shapes);

    // What the tonemap and the shapes read, ready before the target's drawing starts
    const FGpuAccess Composited[] = {
        FGpuAccess(Pass.GetLight(), EGpuUse::ShaderRead),
        FGpuAccess(*Pass.Images->Depth, EGpuUse::ShaderRead),
        FGpuAccess(*Pass.State->Exposure, EGpuUse::ShaderRead),
    };
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Composited);
    LVulkanWindViewLibrary::AddArrows(Pass);
    LVulkanShapesLibrary::CloseShaderShapes(Pass);

    // The post processes read the tonemapped light and may read the depth, so they come once both are ready
    LVulkanPostProcessLibrary::RecordPostProcesses(Pass);
}

FVulkanGpuScene& MVulkanScene::FindGpuScene(
    VkCommandBuffer Commands, MVulkanFrames& Frames, MInstanceScene& Instances, const FDrawScene& Scene, uint64 Frame)
{
    FVulkanGpuScene& Gpu = GpuScenes.FindOrAdd(Instances.GetSerial());
    Gpu.LastFrame = Frame;
    if (Gpu.UploadFrame != Frame)
    {
        Gpu.UploadFrame = Frame;
        Instances.MarkMovingHoles(Scene.View.Time, Scene.View.Eye);
        Instances.MarkValuedHoles(Scene.Values);
        LVulkanPosingLibrary::Record(Commands, Frames, Device, Meshes, *Pipelines, Instances, Gpu, Frame);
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
    using FGroup = MSceneGroups::FGroup;

    // A copy that is new or too small is made twice the size needed, and sent whole
    const TArrayView<const FPrimitive> Primitives = Instances.GetPrimitives();
    const TArrayView<const FSection> Sections = Instances.GetSections();
    MSceneGroups& SceneGroups = Instances.GetGroups();
    SceneGroups.Update();
    const TArrayView<const FGroup> Groups = SceneGroups.GetGroups();
    static constexpr VkBufferUsageFlags CopyUsage =
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    const bool bNewPrimitives = Device.ReserveBuffer(Gpu.Primitives,
        static_cast<uint64>(Primitives.Num()) * sizeof(FPrimitive), CopyUsage | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false,
        "Primitives", 2.0f);
    Device.ReserveBuffer(Gpu.LastPrimitives, Gpu.Primitives->Size, CopyUsage, false, "Last primitives");
    const bool bNewSections = Device.ReserveBuffer(
        Gpu.Sections, static_cast<uint64>(Sections.Num()) * sizeof(FSection), CopyUsage, false, "Sections", 2.0f);
    const bool bNewGroups = Device.ReserveBuffer(
        Gpu.Groups, static_cast<uint64>(Groups.Num()) * sizeof(FGroup), CopyUsage, false, "Scene groups", 2.0f);
    const bool bWhole = bNewPrimitives || bNewSections || bNewGroups;

    // The changed records in order, so neighbors go in one copy
    TArray<int32> ChangedPrimitives;
    TArray<int32> ChangedSections;
    TArray<int32> ChangedGroups;
    if (!bWhole)
    {
        ChangedPrimitives = GetSorted(Instances.GetChangedPrimitives());
        ChangedSections = GetSorted(Instances.GetChangedSections());
        ChangedGroups = GetSorted(SceneGroups.GetChangedGroups());
    }
    Instances.FinishChanges();
    const int32 PrimitiveCount = bWhole ? Primitives.Num() : ChangedPrimitives.Num();
    const int32 SectionCount = bWhole ? Sections.Num() : ChangedSections.Num();
    const int32 GroupCount = bWhole ? Groups.Num() : ChangedGroups.Num();
    const uint64 PrimitiveBytes = static_cast<uint64>(PrimitiveCount) * sizeof(FPrimitive);
    const uint64 GroupStart = PrimitiveBytes + static_cast<uint64>(SectionCount) * sizeof(FSection);
    const uint64 Bytes = GroupStart + static_cast<uint64>(GroupCount) * sizeof(FGroup);
    if (Bytes == 0)
    {
        return;
    }

    // Each record is written into this frame's staging buffer, then copied to its place
    const int32 Slot = static_cast<int32>(Frame % FramesInFlight);
    Device.ReserveBuffer(Gpu.Staging[Slot], Bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, "Scene changes");
    FVulkanBuffer& Staging = *Gpu.Staging[Slot];
    const TArray<VkBufferCopy> PrimitiveCopies = Stage(Primitives, ChangedPrimitives, bWhole, Staging, 0);
    const TArray<VkBufferCopy> SectionCopies = Stage(Sections, ChangedSections, bWhole, Staging, PrimitiveBytes);
    const TArray<VkBufferCopy> GroupCopies = Stage(Groups, ChangedGroups, bWhole, Staging, GroupStart);
    FPrimitive* const StagedPrimitives = static_cast<FPrimitive*>(Staging.Mapped);
    for (int32 Staged = 0; Staged < PrimitiveCount; ++Staged)
    {
        StagedPrimitives[Staged].UploadFrame = static_cast<uint32>(Frame);
    }
    Device.FlushBuffer(Staging);
    CopyLastPrimitives(Commands, Gpu, Staging, PrimitiveCopies, bWhole, Frame);
    const FGpuAccess Written[] = {FGpuAccess(*Gpu.Primitives, EGpuUse::TransferWrite),
        FGpuAccess(*Gpu.Sections, EGpuUse::TransferWrite), FGpuAccess(*Gpu.Groups, EGpuUse::TransferWrite)};
    LVulkanBarriersLibrary::Use(Commands, Frame, Written);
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
    if (!GroupCopies.IsEmpty())
    {
        vkCmdCopyBuffer(Commands, Staging.Buffer, Gpu.Groups->Buffer, static_cast<uint32>(GroupCopies.Num()),
            GroupCopies.GetData());
    }
}

void MVulkanScene::CopyLastPrimitives(VkCommandBuffer Commands, FVulkanGpuScene& Gpu, const FVulkanBuffer& Staging,
    TArrayView<const VkBufferCopy> Copies, bool bWhole, uint64 Frame)
{
    if (Copies.IsEmpty())
    {
        return;
    }
    if (bWhole)
    {
        // The records of a new copy have no past, so for this frame nothing moved
        LVulkanBarriersLibrary::Use(Commands, Frame, FGpuAccess(*Gpu.LastPrimitives, EGpuUse::TransferWrite));
        vkCmdCopyBuffer(Commands, Staging.Buffer, Gpu.LastPrimitives->Buffer, static_cast<uint32>(Copies.Num()),
            Copies.GetData());
        return;
    }
    TArray<VkBufferCopy> Kept;
    Kept.Reserve(Copies.Num());
    for (const VkBufferCopy& Copy : Copies)
    {
        Kept.Add(VkBufferCopy(Copy.dstOffset, Copy.dstOffset, Copy.size));
    }
    const FGpuAccess Used[] = {
        FGpuAccess(*Gpu.Primitives, EGpuUse::TransferRead), FGpuAccess(*Gpu.LastPrimitives, EGpuUse::TransferWrite)};
    LVulkanBarriersLibrary::Use(Commands, Frame, Used);
    vkCmdCopyBuffer(Commands, Gpu.Primitives->Buffer, Gpu.LastPrimitives->Buffer, static_cast<uint32>(Kept.Num()),
        Kept.GetData());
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
            Copies.Add(VkBufferCopy(Start, 0, Bytes));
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
        Copies.Add(VkBufferCopy(Source, Target, sizeof(Type)));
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

FVulkanViewState& MVulkanScene::FindView(VkCommandBuffer Commands, uint64 Key, uint64 TargetSerial, uint64 Frame)
{
    FVulkanViewState& State = Views.FindOrAdd(Key);
    State.TargetSerial = TargetSerial;
    State.LastFrame = Frame;
    if (State.Exposure.IsValid())
    {
        return State;
    }

    // The first exposure, until the first measure: a sunny day's
    State.Exposure =
        Made(Device.CreateBuffer(sizeof(FExposureState), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Exposure"));
    static constexpr float SunnyEv100 = 15.0f;
    FExposureState Initial;
    Initial.Ev100 = SunnyEv100;
    Initial.Exposure = FExposureState::FromEv100(SunnyEv100);
    Initial.Scale = 1.0f;
    LVulkanBarriersLibrary::Use(Commands, Frame, FGpuAccess(*State.Exposure, EGpuUse::TransferWrite));
    vkCmdUpdateBuffer(Commands, State.Exposure->Buffer, 0, sizeof(Initial), &Initial);
    LVulkanBarriersLibrary::Use(Commands, Frame, FGpuAccess(*State.Exposure, EGpuUse::ShaderRead));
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
    static constexpr VkImageUsageFlags Copied = VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    Set.Light = Device.MakeTarget(Size, MVulkanScenePipelines::LightFormat, "Scene light", Copied | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
    Set.Depth = Device.MakeTarget(Size, MVulkanScenePipelines::DepthFormat, "Scene depth", Copied);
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
    auto& [... Members] = Held;
    (Release(Members), ...);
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
    else if constexpr (std::is_same_v<Type, FVulkanViewSlot> || std::is_same_v<Type, FVulkanPushMap> || std::is_same_v<Type, FVulkanWindGrids>)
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
    return VkExtent2D(static_cast<uint32>(LMathLibrary::Max(Scene.ViewportSize.X, 1.0f)),
        static_cast<uint32>(LMathLibrary::Max(Scene.ViewportSize.Y, 1.0f)));
}
