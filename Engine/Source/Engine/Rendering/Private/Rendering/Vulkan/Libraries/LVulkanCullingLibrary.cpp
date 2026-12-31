#include "Rendering/Vulkan/Libraries/LVulkanCullingLibrary.h"

#include "Assets/Meshes/Types/FDetailView.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanClustersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneGroupsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"

#include <cstring>

void LVulkanCullingLibrary::ResetCounts(FVulkanScenePass& Pass)
{
    FVulkanBuffer* const Counter = Pass.State->VisibleCounter.Get();
    if (Counter != nullptr)
    {
        LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(*Counter, EGpuUse::TransferWrite));
        vkCmdFillBuffer(Pass.Commands, Counter->Buffer, 0, sizeof(FCullCounts), 0);
    }
}

FCullConstants LVulkanCullingLibrary::Record(
    FVulkanScenePass& Pass, const MInstanceScene& Instances, const FVulkanShadowFrame& Shadows)
{
    const bool bTwoPasses = Pass.bTwoPasses;
    const VkCommandBuffer Commands = Pass.Commands;
    FVulkanViewState& State = *Pass.State;
    const FVulkanGpuScene& Gpu = *Pass.Gpu;
    FVulkanViewSlot& InFlight = Pass.GetSlot();
    const MGpuZone Zone(*Pass.Frames, Commands, "GPU.Culling");
    WriteViews(Pass, Shadows);
    FVulkanBuffer* const Counter = State.VisibleCounter.Get();
    if (bTwoPasses)
    {
        PrepareOcclusion(Pass, Instances);
    }
    const VkDeviceAddress Clusters = LVulkanClustersLibrary::Prepare(Pass);
    LVulkanClustersLibrary::ResetTasks(Pass);
    FGpuAccess Culled[10] = {
        FGpuAccess(*Gpu.Primitives, EGpuUse::ShaderRead),
        FGpuAccess(*Gpu.Sections, EGpuUse::ShaderRead),
        FGpuAccess(*InFlight.DrawCommands, EGpuUse::ShaderWrite),
        FGpuAccess(*InFlight.Visible, EGpuUse::ShaderWrite),
    };
    int32 CulledCount = 4;
    if (Counter != nullptr)
    {
        Culled[CulledCount++] = FGpuAccess(*Counter, EGpuUse::ShaderWrite);
    }
    LVulkanShadowsLibrary::AddCullAccesses(Pass, Culled, CulledCount);
    if (bTwoPasses)
    {
        Culled[CulledCount++] = FGpuAccess(*State.Seen[State.LastSeen], EGpuUse::ShaderRead);
    }
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, TArrayView<const FGpuAccess>(Culled, CulledCount));
    FCullConstants Cull;
    Cull.Primitives = Gpu.Primitives->Address;
    Cull.Sections = Gpu.Sections->Address;
    Cull.Commands = InFlight.DrawCommands->Address;
    Cull.Visible = InFlight.Visible->Address;
    Cull.Views = InFlight.CullViews->Address;
    Cull.Draws = InFlight.BatchDraws->Address;
    Cull.Counts = Counter != nullptr ? Counter->Address : 0;
    Cull.BatchCount = static_cast<uint32>(Pass.Batches.Num());
    Cull.Eye = Pass.Scene->View.Eye;
    Cull.Pass = bTwoPasses ? 1u : 0u;
    Cull.Occlusion = bTwoPasses ? InFlight.Occlusion->Address : 0;
    Cull.Groups = LVulkanSceneGroupsLibrary::Prepare(Pass);
    Cull.Clusters = Clusters;
    Cull.Shadows = Shadows.Pages;
    Cull.Movements = Pass.Movements;
    if (bTwoPasses)
    {
        // The first pass reads only last frame's answers, which stay where the second pass reads them too
        FOcclusion& Occlusion = *static_cast<FOcclusion*>(InFlight.Occlusion->Mapped);
        Occlusion = FOcclusion();
        Occlusion.SecondView = static_cast<uint32>(Pass.SecondView);
        Occlusion.LastSeen = State.Seen[State.LastSeen]->Address;
        Occlusion.Seen = State.Seen[1 - State.LastSeen]->Address;
    }
    LVulkanSceneGroupsLibrary::Record(Pass, Cull);
    Pass.Bind(EScenePipeline::Cull);
    Pass.Pipelines->PushConstants(Commands, Cull);
    LVulkanSceneGroupsLibrary::DispatchCamera(Pass);
    if (Pass.ShadowLevels > 0)
    {
        // The casters go into other draws, so they do not wait for the camera's
        Pass.Bind(EScenePipeline::ShadowCull);
        Pass.Pipelines->PushConstants(Commands, Cull);
        LVulkanSceneGroupsLibrary::DispatchShadows(Pass);
    }
    LVulkanClustersLibrary::Record(Pass, Cull);
    return Cull;
}

void LVulkanCullingLibrary::RecordSecondPass(FVulkanScenePass& Pass, const FCullConstants& Cull)
{
    const VkCommandBuffer Commands = Pass.Commands;
    FVulkanViewState& State = *Pass.State;
    FVulkanViewSlot& InFlight = Pass.GetSlot();
    const MGpuZone Zone(*Pass.Frames, Commands, "GPU.Meshes.Occlusion");

    // Frozen culling keeps the pyramid it froze with, so what it hides stays as it was
    const bool bFrozen = Pass.Scene->View.CullViewProjection.IsSet();
    const bool bSameSize = State.PyramidSize.width == Pass.Size.width && State.PyramidSize.height == Pass.Size.height;
    if (!bFrozen || !State.Pyramid.IsValid() || !bSameSize)
    {
        RecordPyramid(Pass, *Pass.Images->Depth);
        State.PyramidViewProjection = Pass.ViewProjection;
        State.PyramidEye = Pass.Scene->View.Eye;
    }

    // What the first pass did not read yet: the pyramid and the view it was drawn from
    FOcclusion& Occlusion = *static_cast<FOcclusion*>(InFlight.Occlusion->Mapped);
    Occlusion.ViewProjection = State.PyramidViewProjection;
    Occlusion.Eye = State.PyramidEye;
    GetPyramidLevels(State.PyramidSize, Occlusion.LevelCount, Occlusion.LevelStarts);
    Occlusion.Size = State.PyramidSize;
    Occlusion.Pyramid = State.Pyramid->Address;
    Pass.Device->FlushBuffer(*InFlight.Occlusion);

    // The camera culled again into its second set of draws
    LVulkanClustersLibrary::ResetTasks(Pass);
    FGpuAccess Culled[8] = {
        FGpuAccess(*State.Pyramid, EGpuUse::ShaderRead),
        FGpuAccess(*State.Seen[State.LastSeen], EGpuUse::ShaderRead),
        FGpuAccess(*State.Seen[1 - State.LastSeen], EGpuUse::ShaderWrite),
        FGpuAccess(*Pass.Gpu->Primitives, EGpuUse::ShaderRead),
        FGpuAccess(*Pass.Gpu->Sections, EGpuUse::ShaderRead),
        FGpuAccess(*InFlight.DrawCommands, EGpuUse::ShaderWrite),
        FGpuAccess(*InFlight.Visible, EGpuUse::ShaderWrite),
    };
    int32 CulledCount = 7;
    if (State.VisibleCounter.IsValid())
    {
        Culled[CulledCount++] = FGpuAccess(*State.VisibleCounter, EGpuUse::ShaderWrite);
    }
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, TArrayView<const FGpuAccess>(Culled, CulledCount));
    FCullConstants Second = Cull;
    Second.Pass = 2;
    LVulkanSceneGroupsLibrary::Record(Pass, Second);
    Pass.Bind(EScenePipeline::Cull);
    Pass.Pipelines->PushConstants(Commands, Second);
    LVulkanSceneGroupsLibrary::DispatchCamera(Pass);
    LVulkanClustersLibrary::Record(Pass, Second);
}

void LVulkanCullingLibrary::Finish(FVulkanScenePass& Pass, const MInstanceScene& Instances, bool bDrew)
{
    const bool bTwoPasses = Pass.bTwoPasses;
    // What the camera saw is next frame's to read; a frame culled without occlusion leaves no answers
    FVulkanViewState& State = *Pass.State;
    if (bTwoPasses)
    {
        State.LastSeen = 1 - State.LastSeen;
        State.SeenScene = Instances.GetSerial();
    }
    State.bSeenValid = bTwoPasses;
    if (bDrew)
    {
        LVulkanClustersLibrary::CopyUsed(Pass);
    }

    // The counts copied out, for the CPU to read once the frame is done
    FVulkanBuffer* const Counter = State.VisibleCounter.Get();
    if (Counter == nullptr || !bDrew)
    {
        return;
    }
    FVulkanBuffer& Counted = *Pass.GetSlot().VisibleCounts;
    const FGpuAccess Copied[] = {
        FGpuAccess(*Counter, EGpuUse::TransferRead), FGpuAccess(Counted, EGpuUse::TransferWrite)};
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Copied);
    const VkBufferCopy Region = VkBufferCopy(0, 0, sizeof(FCullCounts));
    vkCmdCopyBuffer(Pass.Commands, Counter->Buffer, Counted.Buffer, 1, &Region);
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(Counted, EGpuUse::HostRead));
    Pass.GetSlot().bCounted = true;
}

void LVulkanCullingLibrary::ReadCounts(MVulkanDevice& Device, TArrayView<FVulkanViewSlot* const> Finished)
{
#if !ENGINE_BUILD_SHIPPING
    // The instances every camera saw in the finished frame, after culling
    bool bCounted = false;
    uint64 VisibleInstances = 0;
    uint64 Triangles = 0;
    uint64 ShadowTriangles = 0;
    uint64 ShadowDraws = 0;
    uint64 Occluded = 0;
    uint64 Clusters = 0;
    uint64 ShadowClusters = 0;
    uint64 ClustersOutside = 0;
    uint64 ClustersFacingAway = 0;
    uint64 ClustersHidden = 0;
    uint64 ClustersFull = 0;
    uint64 ClustersTested = 0;
    uint64 BlocksTested = 0;
    uint64 PagesDrawn = 0;
    uint64 PagesSeen = 0;
    uint64 PagesMissing = 0;
    uint64 ShadowTiles = 0;
    uint64 Groups = 0;
    uint64 ShadowGroups = 0;
    for (FVulkanViewSlot* const InFlight : Finished)
    {
        if (!InFlight->bCounted || !InFlight->VisibleCounts.IsValid())
        {
            continue;
        }
        const FVulkanBuffer& Buffer = *InFlight->VisibleCounts;
        Device.InvalidateBuffer(Buffer);
        FCullCounts Counts;
        std::memcpy(&Counts, Buffer.Mapped, sizeof(Counts));
        VisibleInstances += Counts.VisibleInstances;
        Triangles += Counts.Triangles;
        ShadowTriangles += Counts.ShadowTriangles;
        ShadowDraws += Counts.ShadowDraws;
        Occluded += Counts.Occluded;
        Clusters += Counts.Clusters;
        ShadowClusters += Counts.ShadowClusters;
        ClustersOutside += Counts.ClustersOutside;
        ClustersFacingAway += Counts.ClustersFacingAway;
        ClustersHidden += Counts.ClustersHidden;
        ClustersFull += Counts.ClustersFull;
        ClustersTested += Counts.ClustersTested;
        BlocksTested += Counts.BlocksTested;
        PagesDrawn += Counts.ShadowPagesDrawn;
        PagesSeen += Counts.ShadowPagesSeen;
        PagesMissing += Counts.ShadowPagesMissing;
        ShadowTiles += Counts.ShadowTiles;
        Groups += Counts.Groups;
        ShadowGroups += Counts.ShadowGroups;
        InFlight->bCounted = false;
        bCounted = true;
    }
    if (bCounted)
    {
        ENGINE_TRACE_COUNTER("Render.VisibleInstances", VisibleInstances);
        ENGINE_TRACE_COUNTER("Render.Triangles", Triangles);
        ENGINE_TRACE_COUNTER("Render.ShadowTriangles", ShadowTriangles);
        ENGINE_TRACE_COUNTER("Render.ShadowDraws", ShadowDraws);
        ENGINE_TRACE_COUNTER("Render.Occluded", Occluded);
        ENGINE_TRACE_COUNTER("Render.Clusters", Clusters);
        ENGINE_TRACE_COUNTER("Render.Clusters.Shadows", ShadowClusters);
        ENGINE_TRACE_COUNTER("Render.Clusters.Outside", ClustersOutside);
        ENGINE_TRACE_COUNTER("Render.Clusters.FacingAway", ClustersFacingAway);
        ENGINE_TRACE_COUNTER("Render.Clusters.Hidden", ClustersHidden);
        ENGINE_TRACE_COUNTER("Render.Clusters.DrawnWhole", ClustersFull);
        ENGINE_TRACE_COUNTER("Render.Clusters.Tested", ClustersTested);
        ENGINE_TRACE_COUNTER("Render.Clusters.BlocksTested", BlocksTested);
        ENGINE_TRACE_COUNTER("Render.ShadowPages.Drawn", PagesDrawn);
        ENGINE_TRACE_COUNTER("Render.ShadowPages.Seen", PagesSeen);
        ENGINE_TRACE_COUNTER("Render.ShadowPages.Missing", PagesMissing);
        ENGINE_TRACE_COUNTER("Render.ShadowPages.Tiles", ShadowTiles);
        ENGINE_TRACE_COUNTER("Render.Groups.Tested", Groups);
        ENGINE_TRACE_COUNTER("Render.Groups.TestedForShadows", ShadowGroups);
    }
#else
    (void)Device;
    (void)Finished;
#endif
}

VkExtent2D LVulkanCullingLibrary::GetPyramidLevelSize(VkExtent2D Size, uint32 Level)
{
    // Rounded up, so an odd edge keeps its last pixel
    return VkExtent2D((Size.width + (2u << Level) - 1) >> (Level + 1), (Size.height + (2u << Level) - 1) >> (Level + 1));
}

uint32 LVulkanCullingLibrary::GetPyramidLevels(VkExtent2D Size, uint32& OutLevelCount, uint32 (&OutStarts)[MaxPyramidLevels])
{
    uint32 Floats = 0;
    OutLevelCount = 0;
    for (uint32 Level = 0; Level < MaxPyramidLevels; ++Level)
    {
        const VkExtent2D Extent = GetPyramidLevelSize(Size, Level);
        OutStarts[Level] = Floats;
        Floats += Extent.width * Extent.height;
        ++OutLevelCount;
        if (Extent.width <= 1 && Extent.height <= 1)
        {
            break;
        }
    }
    for (uint32 Level = OutLevelCount; Level < MaxPyramidLevels; ++Level)
    {
        OutStarts[Level] = Floats;
    }
    return Floats;
}

void LVulkanCullingLibrary::WriteViews(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows)
{
    const FDrawScene& Scene = *Pass.Scene;
    const FDetailView Pixel = GetDetailView(Scene, 1.0f);
    FCullView Camera;
    Camera.PixelBase = Pixel.Base;
    Camera.PixelPerDistance = Pixel.PerDistance;
    Camera.LeastSize = Pass.CameraRules.LeastSize;
    Camera.Rules = Pass.CameraRules.Address;
    Camera.PlaneCount = 6;

    // Frozen culling keeps looking from where it froze
    Camera.Viewer = Scene.View.IsPerspective() ? -Scene.View.CullEyeOffset : Scene.View.GetForward();
    Camera.ViewerW = Scene.View.IsPerspective() ? 1.0f : 0.0f;
    const TStaticArray<FPlane, 6> CameraPlanes = LRenderViewsLibrary::GetCullPlanes(Scene.View, Scene.ViewProjection);
    for (int32 Plane = 0; Plane < CameraPlanes.Num(); ++Plane)
    {
        Camera.Planes[Plane] = CameraPlanes[Plane];
    }
    FVulkanBuffer& Buffer = *Pass.GetSlot().CullViews;
    FCullView* const Views = static_cast<FCullView*>(Buffer.Mapped);
    Views[0] = Camera;
    for (int32 Level = 0; Level < Shadows.LevelCount; ++Level)
    {
        Views[1 + Level] = MakeShadowView(Shadows, Level, Pass.ShadowRules);
    }
    Pass.Device->FlushBuffer(Buffer);
}

FDetailView LVulkanCullingLibrary::GetDetailView(const FDrawScene& Scene, float Pixels)
{
    // The camera is the origin of what it draws
    const float PixelSize =
        Scene.View.GetShownSize(Scene.ViewportSize, 1.0f).Y / LMathLibrary::Max(Scene.ViewportSize.Y, 1.0f);
    return Scene.View.IsPerspective() ? FDetailView::Perspective(FVector::Zero(), PixelSize, Pixels)
                                      : FDetailView::Orthographic(PixelSize, Pixels);
}

FCullView LVulkanCullingLibrary::MakeShadowView(const FVulkanShadowFrame& Shadows, int32 Level, const FVulkanDetailRules& Rules)
{
    // Pages outlive the camera's moves, so their casters allow the same error everywhere
    FCullView View;
    View.FlagMask = MInstanceScene::FlagCastsShadows;
    View.FlagMatch = MInstanceScene::FlagCastsShadows;
    View.LeastSize = Rules.LeastSize;
    View.PixelBase = LShadowPagesLibrary::GetTexelSize(Level);
    View.Rules = Rules.Address;
    View.Viewer = Shadows.Sun;
    View.ShadowLevel = static_cast<uint32>(1 + Level);
    return View;
}

void LVulkanCullingLibrary::PrepareOcclusion(FVulkanScenePass& Pass, const MInstanceScene& Instances)
{
    // Occlusion culling reads last frame's view; with none, everything counts as seen
    MVulkanDevice& Device = *Pass.Device;
    FVulkanViewState& State = *Pass.State;
    const uint64 SeenBytes = static_cast<uint64>(LMathLibrary::Max(Instances.GetPrimitives().Num(), 1)) * sizeof(uint32);
    const bool bRemadeLast =
        Device.ReserveBuffer(State.Seen[0], SeenBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Seen last frame");
    const bool bRemadeThis =
        Device.ReserveBuffer(State.Seen[1], SeenBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Seen this frame");
    FVulkanBuffer& Last = *State.Seen[State.LastSeen];
    FVulkanBuffer& This = *State.Seen[1 - State.LastSeen];
    const bool bLastCleared = bRemadeLast || bRemadeThis || !State.bSeenValid || State.SeenScene != Instances.GetSerial();
    FGpuAccess Cleared[2] = {FGpuAccess(This, EGpuUse::TransferWrite)};
    if (bLastCleared)
    {
        Cleared[1] = FGpuAccess(Last, EGpuUse::TransferWrite);
    }
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, TArrayView<const FGpuAccess>(Cleared, bLastCleared ? 2 : 1));
    if (bLastCleared)
    {
        vkCmdFillBuffer(Pass.Commands, Last.Buffer, 0, VK_WHOLE_SIZE, 1);
    }

    LVulkanClustersLibrary::PrepareSeen(Pass, Instances, bLastCleared);

    // This frame's answers start unseen; the second pass marks each primitive it finds
    vkCmdFillBuffer(Pass.Commands, This.Buffer, 0, VK_WHOLE_SIZE, 0);
    Device.ReserveBuffer(
        Pass.GetSlot().Occlusion, sizeof(FOcclusion), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Occlusion");
}

void LVulkanCullingLibrary::RecordPyramid(FVulkanScenePass& Pass, FVulkanImage& Depth)
{
    const VkCommandBuffer Commands = Pass.Commands;
    FVulkanViewState& State = *Pass.State;
    uint32 LevelCount = 0;
    uint32 Starts[MaxPyramidLevels];
    const uint32 Floats = GetPyramidLevels(Pass.Size, LevelCount, Starts);
    Pass.Device->ReserveBuffer(State.Pyramid, static_cast<uint64>(Floats) * sizeof(float),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Depth pyramid");
    State.PyramidSize = Pass.Size;
    Pass.Bind(EScenePipeline::Hzb);
    for (uint32 Level = 0; Level < LevelCount; ++Level)
    {
        // Each level waits for the one it reads
        const FGpuAccess Read[] = {
            FGpuAccess(*State.Pyramid, EGpuUse::ShaderWrite), FGpuAccess(Depth, EGpuUse::ShaderRead)};
        LVulkanBarriersLibrary::Use(Commands, Pass.Frame, TArrayView<const FGpuAccess>(Read, Level == 0 ? 2 : 1));
        const VkExtent2D Target = GetPyramidLevelSize(Pass.Size, Level);
        FHzbConstants Constants;
        Constants.Pyramid = State.Pyramid->Address;
        Constants.SourceSize = Level == 0 ? Pass.Size : GetPyramidLevelSize(Pass.Size, Level - 1);
        Constants.TargetSize = Target;
        Constants.SourceStart = Level == 0 ? 0 : Starts[Level - 1];
        Constants.TargetStart = Starts[Level];
        Constants.DepthTexture = Depth.TextureIndex;
        Constants.FromDepth = Level == 0 ? 1u : 0u;
        Pass.Pipelines->PushConstants(Commands, Constants);
        vkCmdDispatch(Commands, (Target.width + 7) / 8, (Target.height + 7) / 8, 1);
    }
}
