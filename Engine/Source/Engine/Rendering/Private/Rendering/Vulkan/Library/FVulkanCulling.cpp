#include "Rendering/Vulkan/Library/FVulkanCulling.h"

#include "Meshes/Data/FDetailView.h"
#include "Rendering/Data/FDrawList.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/Library/FShadowCascades.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanClusters.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/MGpuZone.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"

#include <cstring>

FCullConstants FVulkanCulling::Record(
    FVulkanScenePass& Pass, const MInstanceScene& Instances, const FVulkanShadowFrame& Shadows)
{
    const bool bTwoPasses = Pass.bTwoPasses;
    const VkCommandBuffer Commands = Pass.Commands;
    FVulkanViewState& State = *Pass.State;
    const FVulkanGpuScene& Gpu = *Pass.Gpu;
    FVulkanViewSlot& InFlight = Pass.GetSlot();
    const MGpuZone Zone(*Pass.Frames, Commands, "GPU.Culling");
    WriteViews(Pass, Shadows);

    // The camera's count starts at zero in GPU memory
    FVulkanBuffer* const Counter = State.VisibleCounter.Get();
    if (Counter != nullptr)
    {
        FVulkanBarriers::Use(Commands, Pass.Frame, FGpuAccess(*Counter, EGpuUse::TransferWrite));
        vkCmdFillBuffer(Commands, Counter->Buffer, 0, sizeof(FCullCounts), 0);
    }
    if (bTwoPasses)
    {
        PrepareOcclusion(Pass, Instances);
    }
    const VkDeviceAddress Clusters = FVulkanClusters::Prepare(Pass);
    FVulkanClusters::ResetTasks(Pass);
    FGpuAccess Culled[6] = {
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
    if (bTwoPasses)
    {
        Culled[CulledCount++] = FGpuAccess(*State.Seen[State.LastSeen], EGpuUse::ShaderRead);
    }
    FVulkanBarriers::Use(Commands, Pass.Frame, TArrayView<const FGpuAccess>(Culled, CulledCount));
    FCullConstants Cull;
    Cull.Primitives = Gpu.Primitives->Address;
    Cull.Sections = Gpu.Sections->Address;
    Cull.Commands = InFlight.DrawCommands->Address;
    Cull.Visible = InFlight.Visible->Address;
    Cull.Views = InFlight.CullViews->Address;
    Cull.Draws = InFlight.BatchDraws->Address;
    Cull.Counts = Counter != nullptr ? Counter->Address : 0;
    Cull.Count = static_cast<uint32>(Instances.GetSections().Num());
    Cull.BatchCount = static_cast<uint32>(Pass.Batches.Num());
    Cull.Eye = Pass.Scene->View.Eye;
    Cull.Pass = bTwoPasses ? 1u : 0u;
    Cull.Occlusion = bTwoPasses ? InFlight.Occlusion->Address : 0;
    Cull.Clusters = Clusters;
    if (bTwoPasses)
    {
        // The first pass reads only last frame's answers, which stay where the second pass reads them too
        FOcclusion& Occlusion = *static_cast<FOcclusion*>(InFlight.Occlusion->Mapped);
        Occlusion = FOcclusion();
        Occlusion.SecondView = static_cast<uint32>(Pass.SecondView);
        Occlusion.LastSeen = State.Seen[State.LastSeen]->Address;
        Occlusion.Seen = State.Seen[1 - State.LastSeen]->Address;
    }
    FVulkanSceneDraws::Dispatch(Pass, EScenePipeline::Cull, Cull,
        VkExtent2D((Cull.Count + 63) / 64, static_cast<uint32>(1 + Shadows.ViewCount)));
    FVulkanClusters::Record(Pass, Cull);
    return Cull;
}

void FVulkanCulling::RecordSecondPass(FVulkanScenePass& Pass, const FCullConstants& Cull)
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
        State.PyramidViewProjection = Pass.Scene->ViewProjection;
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
    FVulkanClusters::ResetTasks(Pass);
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
    FVulkanBarriers::Use(Commands, Pass.Frame, TArrayView<const FGpuAccess>(Culled, CulledCount));
    FCullConstants Second = Cull;
    Second.Pass = 2;
    FVulkanSceneDraws::Dispatch(Pass, EScenePipeline::Cull, Second, VkExtent2D((Second.Count + 63) / 64, 1));
    FVulkanClusters::Record(Pass, Second);
}

void FVulkanCulling::Finish(FVulkanScenePass& Pass, const MInstanceScene& Instances, bool bDrew)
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

    // The counts copied out, for the CPU to read once the frame is done
    FVulkanBuffer* const Counter = State.VisibleCounter.Get();
    if (Counter == nullptr || !bDrew)
    {
        return;
    }
    FVulkanBuffer& Counted = *Pass.GetSlot().VisibleCounts;
    const FGpuAccess Copied[] = {
        FGpuAccess(*Counter, EGpuUse::TransferRead), FGpuAccess(Counted, EGpuUse::TransferWrite)};
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, Copied);
    const VkBufferCopy Region = VkBufferCopy(0, 0, sizeof(FCullCounts));
    vkCmdCopyBuffer(Pass.Commands, Counter->Buffer, Counted.Buffer, 1, &Region);
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, FGpuAccess(Counted, EGpuUse::HostRead));
    Pass.GetSlot().bCounted = true;
}

void FVulkanCulling::ReadCounts(MVulkanDevice& Device, TArrayView<FVulkanViewSlot* const> Finished)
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
    }
#else
    (void)Device;
    (void)Finished;
#endif
}

VkExtent2D FVulkanCulling::GetPyramidLevelSize(VkExtent2D Size, uint32 Level)
{
    // Rounded up, so an odd edge keeps its last pixel
    return VkExtent2D((Size.width + (2u << Level) - 1) >> (Level + 1), (Size.height + (2u << Level) - 1) >> (Level + 1));
}

uint32 FVulkanCulling::GetPyramidLevels(VkExtent2D Size, uint32& OutLevelCount, uint32 (&OutStarts)[MaxPyramidLevels])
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

void FVulkanCulling::WriteViews(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows)
{
    const FDrawScene& Scene = *Pass.Scene;
    const FDetailView Detail = GetDetailView(Scene, Scene.LodError);
    FCullView Camera;
    Camera.LodBase = Detail.Base;
    Camera.LodPerDistance = Detail.PerDistance;
    Camera.PlaneCount = 6;

    // Frozen culling keeps looking from where it froze
    Camera.Viewer = Scene.View.IsPerspective() ? -Scene.View.CullEyeOffset : Scene.View.GetForward();
    Camera.ViewerW = Scene.View.IsPerspective() ? 1.0f : 0.0f;
    const TStaticArray<FPlane, 6> CameraPlanes = FRenderViews::GetCullPlanes(Scene.View, Scene.ViewProjection);
    for (int32 Plane = 0; Plane < CameraPlanes.Num(); ++Plane)
    {
        Camera.Planes[Plane] = CameraPlanes[Plane];
    }
    FVulkanBuffer& Buffer = *Pass.GetSlot().CullViews;
    FCullView* const Views = static_cast<FCullView*>(Buffer.Mapped);
    Views[0] = Camera;
    for (int32 ShadowView = 0; ShadowView < Shadows.ViewCount; ++ShadowView)
    {
        Views[1 + ShadowView] = MakeShadowView(Pass, Shadows, Camera, ShadowView);
    }
    Pass.Device->FlushBuffer(Buffer);
}

FDetailView FVulkanCulling::GetDetailView(const FDrawScene& Scene, float Pixels)
{
    // The camera is the origin of what it draws
    const float PixelSize =
        Scene.View.GetShownSize(Scene.ViewportSize, 1.0f).Y / FMath::Max(Scene.ViewportSize.Y, 1.0f);
    return Scene.View.IsPerspective() ? FDetailView::Perspective(FVector::Zero(), PixelSize, Pixels)
                                      : FDetailView::Orthographic(PixelSize, Pixels);
}

FCullView FVulkanCulling::MakeShadowView(
    FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, const FCullView& Camera, int32 ShadowView)
{
    // The views past the shared cascades are the kept one's
    const FSceneView& View = Pass.Scene->View;
    const int32 Index = FMath::Min(ShadowView, Shadows.SharedCount);
    const FShadowCascade& Cascade = Shadows.Cascades[Index];
    const bool bKept = Index == Shadows.SharedCount;
    const bool bMovingView = Shadows.bDrawMoving && ShadowView == Shadows.ViewCount - 1;
    FCullView Culled = Camera;
    Culled.FlagMask = MInstanceScene::FlagCastsShadows | (bKept ? MInstanceScene::FlagMovingLately : 0u);
    Culled.FlagMatch = MInstanceScene::FlagCastsShadows | (bMovingView ? MInstanceScene::FlagMovingLately : 0u);
    Culled.MinRadius = FShadowCascades::GetMinCasterRadius(Cascade);
    Culled.Viewer = Shadows.Sun;
    Culled.ViewerW = 0.0f;
    if ((!bKept || bMovingView) && View.IsPerspective())
    {
        // A cascade drawn each frame shades only its part of the view and the part before it
        const TStaticArray<FVector, 8> Corners =
            FShadowCascades::GetCasterSlice(View, Shadows.Aspect, Shadows.Cascades, Index);
        const float Margin =
            (static_cast<float>(FShadowCascades::EdgeTexels) + FMath::Max(View.Shadows.NormalBias, 0.0f))
            * Cascade.TexelSize;
        Culled.PlaneCount =
            static_cast<uint32>(FShadowCascades::GetCasterPlanes(Corners, -Shadows.Sun, Margin, Culled.Planes));
    }
    else
    {
        // The sun-side plane is left open, as casters between the sun and the box still cast
        const bool bPart = bKept && !bMovingView && !Shadows.bWholeCached;
        const FMatrix44 ViewProjection = bPart
            ? FShadowCascades::GetAreaViewProjection(Cascade, Shadows.CachedArea, Shadows.Resolution)
            : Cascade.ViewProjection;
        const TStaticArray<FPlane, 6> Box = ViewProjection.GetViewPlanes();
        for (int32 Plane = 0; Plane < Box.Num(); ++Plane)
        {
            Culled.Planes[Plane] = Plane == 4 ? FPlane(FVector::Zero(), 1.0f) : Box[Plane];
        }
    }

    // The kept map outlives camera moves, so its still casters allow the same error everywhere
    if (bKept && !bMovingView)
    {
        Culled.LodBase = Shadows.KeptLodTexels * Cascade.TexelSize;
        Culled.LodPerDistance = 0.0f;
    }
    return Culled;
}

void FVulkanCulling::PrepareOcclusion(FVulkanScenePass& Pass, const MInstanceScene& Instances)
{
    // Occlusion culling reads last frame's view; with none, everything counts as seen
    MVulkanDevice& Device = *Pass.Device;
    FVulkanViewState& State = *Pass.State;
    const uint64 SeenBytes = static_cast<uint64>(FMath::Max(Instances.GetPrimitives().Num(), 1)) * sizeof(uint32);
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
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, TArrayView<const FGpuAccess>(Cleared, bLastCleared ? 2 : 1));
    if (bLastCleared)
    {
        vkCmdFillBuffer(Pass.Commands, Last.Buffer, 0, VK_WHOLE_SIZE, 1);
    }

    FVulkanClusters::PrepareSeen(Pass, Instances, bLastCleared);

    // This frame's answers start unseen; the second pass marks each primitive it finds
    vkCmdFillBuffer(Pass.Commands, This.Buffer, 0, VK_WHOLE_SIZE, 0);
    Device.ReserveBuffer(
        Pass.GetSlot().Occlusion, sizeof(FOcclusion), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Occlusion");
}

void FVulkanCulling::RecordPyramid(FVulkanScenePass& Pass, FVulkanImage& Depth)
{
    const VkCommandBuffer Commands = Pass.Commands;
    FVulkanViewState& State = *Pass.State;
    uint32 LevelCount = 0;
    uint32 Starts[MaxPyramidLevels];
    const uint32 Floats = GetPyramidLevels(Pass.Size, LevelCount, Starts);
    Pass.Device->ReserveBuffer(State.Pyramid, static_cast<uint64>(Floats) * sizeof(float),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Depth pyramid");
    State.PyramidSize = Pass.Size;
    Pass.Pipelines->Bind(Commands, EScenePipeline::Hzb);
    for (uint32 Level = 0; Level < LevelCount; ++Level)
    {
        // Each level waits for the one it reads
        const FGpuAccess Read[] = {
            FGpuAccess(*State.Pyramid, EGpuUse::ShaderWrite), FGpuAccess(Depth, EGpuUse::ShaderRead)};
        FVulkanBarriers::Use(Commands, Pass.Frame, TArrayView<const FGpuAccess>(Read, Level == 0 ? 2 : 1));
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
